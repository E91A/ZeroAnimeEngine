#include "za_audio.h"
#include "za_soundbank.h"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>

#define ZA_AUDIO_BUF_COUNT 3u
#define ZA_AUDIO_BUF_FRAMES 512u
#define EVENT_CAP 32u
#define VARIANTS 4u

typedef enum surface { STONE, WOOD, TILE, MARBLE, GRASS, METAL, SURFACES } surface;
typedef enum layer {
    BRIDGE, MARKET, QUAY, SUNSET, NIGHT, HOME, SHOP, PALACE,
    STREET, CROWD, WATER, CRICKETS, RAIL, HEARTH, CUPS, HALL, ROOM, MOTOR, LAYERS
} layer;
static const char *const tracks[LAYERS] = {
    "bridge","market","quay","sunset","night","home","shop","palace",
    "street","crowd","water","crickets","rail","hearth","teacups","hall","room","motor"
};
static const char *const effects[ZA_SFX_COUNT] = {
    "cursor","confirm","back","mood","talk","photo","lift","shopbell",
    "open","close","jump","land"
};

typedef struct cue {
    const za_clip *clip;
    f32 gain, pan;
} cue;

typedef struct playback {
    cue sound;
    u32 cursor;
    f32 gain;
} playback;

struct za_audio {
    bool enabled;
    volatile LONG running;
    HWAVEOUT hwo;
    HANDLE evt, thread;
    WAVEHDR headers[ZA_AUDIO_BUF_COUNT];
    i16 pcm[ZA_AUDIO_BUF_COUNT][ZA_AUDIO_BUF_FRAMES * ZA_AUDIO_CH];

    za_bank beds, events;
    const za_clip *fx[ZA_SFX_COUNT], *steps[SURFACES][VARIANTS];

    /* Only the game thread sees scene pointers. */
    za_audio_levels levels;
    u32 rng, last_step, last_room, door, previous_line, serial;
    bool left, initialized;
    u32 stride[ZA_MAX_CHARS];
    za_vec3 right;

    /* Game -> mixer. Bounded SPSC queue for impulses, latest value wins
       for continuous parameters and dialogue (even when skipping fast). */
    cue queue[EVENT_CAP];
    volatile LONG write, read, request, target[LAYERS], meter, speech_volume;
    volatile LONG train_pan, reflections;

    /* Owned solely by the mixer, including the decoder scratch space. */
    za_stream streams[LAYERS];
    playback shots[12], speech[2];
    u32 line;
    f32 duck, limiter;
    f32 delay[4096], reverb;
    u32 delay_head;
};

static u32 load_control(volatile LONG *p) {
    return (u32)InterlockedCompareExchange(p,0,0);
}

static void enqueue(za_audio *a, cue event) {
    u32 w = (u32)a->write;
    event.gain*=a->levels.effects;
    if (!event.gain) return;
    if (w-load_control(&a->read) >= EVENT_CAP) return;
    a->queue[w%EVENT_CAP] = event;
    InterlockedExchange(&a->write,(LONG)(w+1));
}

void za_audio_set_levels(za_audio *a, za_audio_levels levels) {
    if (!a) return;
    a->levels=levels;
    InterlockedExchange(&a->speech_volume,(LONG)(levels.speech*1000.f+.5f));
}

#ifdef ZA_VALIDATE_GPU
f32 za_audio_offline_gain(const za_audio *a, const char *name) {
    if (a && !a->hwo)
        for (u32 i=0; i<LAYERS; ++i)
            if (!strcmp(name,tracks[i])) return a->streams[i].gain;
    return -1.f;
}
#endif

void za_audio_play_ui(za_audio *a, u32 kind) {
    static const f32 gains[ZA_SFX_COUNT] = {
        .13f,.18f,.18f,.22f,.13f,.20f,.22f,.24f,.21f,.23f,.16f,.31f
    };
    if (a && a->enabled && kind<ZA_SFX_COUNT)
        enqueue(a,(cue){a->fx[kind],gains[kind],0});
}

static const za_clip *dialogue(const za_audio *a, u32 id, const char *name, const char *line) {
    /* Match both the actor slot and the exact localized text. Stale content
       must fall back to subtitles, never to a different character's line. */
    u32 h = 2166136261u;
    const char *parts[] = {name,"|",line};
    for (u32 i=0; i<ZA_ARRAY_LEN(parts); ++i)
        for (const char *p=parts[i]; *p; ++p) h = (h^(u8)*p)*16777619u;
    char key[32];
    snprintf(key,sizeof(key),"npc%u_%08x",id,h);
    return za_bank_find(&a->events,key);
}

bool za_audio_dialogue(za_audio *a, u32 id, const char *name, const char *line) {
    if (!a || !a->enabled || (!line && !a->previous_line)) return false;
    const za_clip *clip = name && line && a->levels.speech>0 ? dialogue(a,id,name,line) : NULL;
    u32 entry = clip ? (u32)(clip-a->events.index)+1u : 0;
    if (entry!=a->previous_line) {
        a->previous_line = entry;
        /* Even a close and reopen between mixer callbacks must restart. */
        ++a->serial;
        InterlockedExchange(&a->request,(LONG)((a->serial<<16)|entry));
    }
    return clip!=NULL;
}

f32 za_audio_mouth(za_audio *a) {
    return a && a->enabled ? load_control(&a->meter)*.001f : 0;
}

static void start_events(za_audio *a) {
    u32 w = load_control(&a->write);
    for (u32 r=(u32)a->read; r!=w; ++r) {
        cue sound = a->queue[r%EVENT_CAP];
        InterlockedExchange(&a->read,(LONG)(r+1));
        for (u32 i=0; i<ZA_ARRAY_LEN(a->shots); ++i) {
            if (a->shots[i].sound.clip) continue;
            a->shots[i] = (playback){sound,0,sound.gain};
            break;
        }
    }
    u32 next = load_control(&a->request);
    if (a->line==next) return;
    a->line = next;
    next &= 0xffffu;
    if (a->speech[0].sound.clip) {
        a->speech[1] = a->speech[0];
        a->speech[1].sound.gain=0;
    }
    const za_clip *clip = next ? &a->events.index[next-1] : NULL;
    f32 gain=load_control(&a->speech_volume)*.00075f;
    a->speech[0] = (playback){{clip,gain,0},0,0};
}

static f32 mix_event(za_audio *a, playback *voice, f32 (*mix)[2], u32 count) {
    const za_clip *clip=voice->sound.clip;
    if (!clip) return 0;
    const i16 *data=(const i16 *)(a->events.view+clip->offset)+voice->cursor;
    f32 pan=voice->sound.pan;
    f32 energy=0;
    u32 n=ZA_MIN(count,clip->frames-voice->cursor);
    for (u32 i=0; i<n; ++i) {
        voice->gain += .015f*(voice->sound.gain-voice->gain);
        f32 y=data[i]*voice->gain;
        mix[i][0] += y*(1-pan);
        mix[i][1] += y*(1+pan);
        energy += fabsf(y);
    }
    voice->cursor+=n;
    if (voice->cursor==clip->frames || (!voice->sound.gain && voice->gain<.0005f))
        voice->sound.clip=NULL;
    return energy;
}

static void mix_block(za_audio *a, i16 *out, u32 n) {
    f32 mix[ZA_AUDIO_BUF_FRAMES][2] = {0};
    start_events(a);
    bool speaking=a->speech[0].sound.clip!=NULL;
    f32 amplitude = mix_event(a,a->speech,mix,n);
    InterlockedExchange(&a->meter,(LONG)za_clampf(amplitude/(4.8f*n),0,1000));
    mix_event(a,a->speech+1,mix,n);
    for (u32 i=0; i<ZA_ARRAY_LEN(a->shots); ++i) mix_event(a,a->shots+i,mix,n);

    /* Early reflections of game events only. Stereo beds and the score
       already contain their own room tone. */
    f32 send=load_control(&a->reflections)*.001f;
    for (u32 i=0; i<n; ++i) {
        u32 pos=a->delay_head++;
        f32 l=a->delay[(pos-1561)&4095u], r=a->delay[(pos-2267)&4095u];
        a->reverb+=(send-a->reverb)*.00025f;
        a->delay[pos&4095u]=.5f*(mix[i][0]+mix[i][1])+.21f*(l+r);
        mix[i][0]+=a->reverb*l;
        mix[i][1]+=a->reverb*r;
    }
    a->duck=za_damp(a->duck,speaking ? 1.f : 0.f,speaking ? 28.f : 2.4f,(f32)n/ZA_AUDIO_SR);
    for (u32 i=0; i<LAYERS; ++i) {
        za_stream *s=a->streams+i;
        f32 gain=load_control(&a->target[i])*.0001f;
        bool music=i<STREET;
        gain *= 1.f-a->duck*(music ? .72f : .52f);
        /* Fade between cues slowly. Duck the active track much faster than
           a zone change, without accelerating the departing track. */
        f32 response = music ? .000033f : .00017f;
        if (speaking && gain>0 && gain<s->gain) response=.00052f;
        f32 pan=i==RAIL ? (i32)load_control(&a->train_pan)*.001f : 0;
        za_stream_mix(&a->beds,s,mix,n,gain,response,pan);
    }
    for (u32 i=0; i<n; ++i) {
        f32 peak=ZA_MAX(fabsf(mix[i][0]),fabsf(mix[i][1]));
        a->limiter += (1-a->limiter)*.00014f;
        if (peak*a->limiter>32000.f) a->limiter=32000.f/peak;
        out[2*i]=(i16)(mix[i][0]*a->limiter);
        out[2*i+1]=(i16)(mix[i][1]*a->limiter);
    }
}

static za_result allocate_mixer(za_audio **out, za_arena *arena) {
    if (!out || !arena) return ZA_ERR_INVALID;
    *out=NULL;
    za_audio *a=ZA_PUSH_STRUCT(arena,za_audio);
    if (!a) return ZA_ERR_MEMORY;
    za_result rc=za_bank_open(&a->beds,"assets/audio/shiomi.zabank",2);
    if (rc!=ZA_OK) return rc;
    rc=za_bank_open(&a->events,"assets/audio/events.zabank",1);
    if (rc!=ZA_OK) goto fail;
    rc=ZA_ERR_FORMAT;
    if (a->events.count>UINT16_MAX) goto fail;
    for (u32 i=0; i<LAYERS; ++i) {
        a->streams[i].clip=za_bank_find(&a->beds,tracks[i]);
        if (!a->streams[i].clip) goto fail;
    }
    for (u32 i=0; i<ZA_SFX_COUNT; ++i) {
        a->fx[i]=za_bank_find(&a->events,effects[i]);
        if (!a->fx[i]) goto fail;
    }
    for (u32 i=0; i<SURFACES; ++i) for (u32 j=0; j<VARIANTS; ++j) {
        char key[32];
        snprintf(key,sizeof(key),"step%u_%u",i,j);
        a->steps[i][j]=za_bank_find(&a->events,key);
        if (!a->steps[i][j]) goto fail;
    }
    a->right=za_v3(1,0,0);
    a->rng=0x51A7BEEFu;
    a->limiter=1.f;
    za_audio_set_levels(a,(za_audio_levels){1,1,1,1});
    *out=a;
    return ZA_OK;
fail:
    za_bank_close(&a->beds);
    za_bank_close(&a->events);
    return rc;
}

za_result za_audio_create_offline(za_audio **out, za_arena *arena) {
    za_result rc=allocate_mixer(out,arena);
    if (rc==ZA_OK) (*out)->enabled=true;
    return rc;
}

bool za_audio_offline_speaking(const za_audio *a) {
    return a && !a->hwo && a->speech[0].sound.clip;
}

bool za_audio_render(za_audio *a, i16 *stereo, u32 frames) {
    if (!a || !a->enabled || a->hwo || !stereo) return false;
    while (frames) {
        u32 n=ZA_MIN(frames,ZA_AUDIO_BUF_FRAMES);
        mix_block(a,stereo,n);
        stereo+=n*2;
        frames-=n;
    }
    return true;
}

static DWORD WINAPI audio_thread_proc(LPVOID param) {
    za_audio *a = (za_audio *)param;
    while (InterlockedCompareExchange(&a->running, 0, 0) != 0) {
        for (u32 b = 0; b < ZA_AUDIO_BUF_COUNT; ++b) {
            if ((a->headers[b].dwFlags & WHDR_DONE) != 0u) {
                mix_block(a, a->pcm[b], ZA_AUDIO_BUF_FRAMES);
                a->headers[b].dwFlags &= ~WHDR_DONE;
                waveOutWrite(a->hwo, &a->headers[b], sizeof(WAVEHDR));
            }
        }
        WaitForSingleObject(a->evt, 30u);
    }
    return 0;
}

za_result za_audio_create(za_audio **out, za_arena *arena, bool disabled) {
    if (!out || !arena) return ZA_ERR_INVALID;
    *out = NULL;
    if (disabled) return ZA_OK;
    za_result rc = allocate_mixer(out,arena);
    if (rc != ZA_OK) return rc;
    za_audio *a = *out;
    HANDLE evt = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!evt) goto failed;

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = (WORD)ZA_AUDIO_CH;
    wfx.nSamplesPerSec = ZA_AUDIO_SR;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (WORD)(wfx.nChannels * (wfx.wBitsPerSample / 8));
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    HWAVEOUT hwo = NULL;
    MMRESULT mr = waveOutOpen(&hwo, WAVE_MAPPER, &wfx, (DWORD_PTR)evt, 0, CALLBACK_EVENT);
    if (mr != MMSYSERR_NOERROR || !hwo) {
        CloseHandle(evt);
        goto failed;
    }

    a->evt = evt;
    a->hwo = hwo;
    a->enabled = true;
    InterlockedExchange(&a->running, 1);

    for (u32 b = 0; b < ZA_AUDIO_BUF_COUNT; ++b) {
        memset(&a->headers[b], 0, sizeof(WAVEHDR));
        a->headers[b].lpData = (LPSTR)a->pcm[b];
        a->headers[b].dwBufferLength = sizeof(a->pcm[b]);
        if (waveOutPrepareHeader(a->hwo, &a->headers[b], sizeof(WAVEHDR))!=MMSYSERR_NOERROR) goto failed;
        mix_block(a, a->pcm[b], ZA_AUDIO_BUF_FRAMES);
        if (waveOutWrite(a->hwo, &a->headers[b], sizeof(WAVEHDR))!=MMSYSERR_NOERROR) goto failed;
    }

    a->thread = CreateThread(NULL, 0, audio_thread_proc, a, 0, NULL);
    if (!a->thread) goto failed;
    return ZA_OK;
failed:
    za_audio_destroy(a);
    *out=NULL;
    return ZA_ERR_AUDIO;
}

void za_audio_destroy(za_audio *audio) {
    if (!audio) return;
    InterlockedExchange(&audio->running, 0);
    if (audio->evt) SetEvent(audio->evt);
    if (audio->thread) {
        WaitForSingleObject(audio->thread, INFINITE);
        CloseHandle(audio->thread);
        audio->thread = NULL;
    }
    if (audio->hwo) {
        waveOutReset(audio->hwo);
        for (u32 b = 0; b < ZA_AUDIO_BUF_COUNT; ++b) {
            waveOutUnprepareHeader(audio->hwo, &audio->headers[b], sizeof(WAVEHDR));
        }
        waveOutClose(audio->hwo);
        audio->hwo = NULL;
    }
    if (audio->evt) {
        CloseHandle(audio->evt);
        audio->evt = NULL;
    }
    za_bank_close(&audio->beds);
    za_bank_close(&audio->events);
    audio->enabled = false;
}


static f32 proximity(f32 x, f32 inner, f32 outer) {
    return 1.f-za_smoothstep(inner,outer,fabsf(x));
}

static surface floor_at(const za_scene *s, za_vec3 p) {
    const za_scene_room *room=s->player_room;
    if (room) {
        if (za_room_in_cabin(s,room,p)) return METAL;
        if (room->flags & ZA_ROOM_TIMBER) return WOOD;
        if (room->district==2 || (room->flags & ZA_ROOM_LOOKOUT)) return MARBLE;
        return TILE;
    }
    if (za_is_asterfall(s) && p.x < -52 && p.z<8 && p.y<.1f) return GRASS;
    return STONE;
}

static void footfall(za_audio *a, surface ground, f32 speed) {
    /* Rotate the four recordings per material without immediate repeats. */
    a->rng ^= a->rng<<13;
    a->rng ^= a->rng>>17;
    a->rng ^= a->rng<<5;
    a->last_step=(a->last_step+1+a->rng%(VARIANTS-1))%VARIANTS;
    a->left=!a->left;
    enqueue(a,(cue){a->steps[ground][a->last_step],.17f+.16f*za_clampf(speed,0,1),
                    a->left ? -.12f : .12f});
}

static void passersby(za_audio *a, const za_scene *s, za_vec3 ear, f32 outside) {
    for (u32 i=0; i<s->street_count; ++i) {
        u32 id=s->active_chars[i];
        const za_char_runtime *c=s->chars+id;
        if (!(c->role_flags & ZA_CHAR_RESIDENT) || c->speed<=0) continue;
        u32 stride=(u32)(c->route_time*c->speed/.9f+.31f*id);
        if (stride==a->stride[id]) continue;
        a->stride[id]=stride;
        za_vec3 delta=za_v3_sub(c->pos,ear);
        f32 d=za_v3_len(delta);
        if (d>=8 || !a->initialized) continue;
        f32 pan=.58f*za_v3_dot(delta,a->right)/ZA_MAX(1.f,d);
        enqueue(a,(cue){a->steps[STONE][(stride+id)%VARIANTS],
                        .11f*outside*proximity(d,1,8),pan});
    }
}

static void entrances(za_audio *a, const za_scene *s) {
    const za_scene_room *r=s->player_room;
    u32 room=r ? (u32)(r-s->asset.rooms)+1 : 0;
    const za_scene_room *nearby=r ? r : s->near_door;
    u32 door=nearby ? (u32)(nearby-s->asset.rooms)+1 : 0;
    if (door && s->door_open[door-1]<(door==a->door ? 30 : 170)) door=0;
    if (a->initialized) {
        if (a->door && a->door!=door) za_audio_play_ui(a,ZA_SFX_CLOSE);
        if (door && door!=a->door) za_audio_play_ui(a,ZA_SFX_OPEN);
        if (room && room!=a->last_room && s->hosts && s->hosts[room-1] && r->district!=2)
            za_audio_play_ui(a,ZA_SFX_SHOP);
    }
    a->door=door;
    a->last_room=room;
    a->initialized=true;
}

static layer interior(const za_scene *s, const za_scene_room *r, za_vec3 ear, f32 *g, f32 amount) {
    const char *name=r->name;
    u32 level=za_room_level_at(s,r,ear.y);
    if (level && (r->flags & ZA_ROOM_LIFT) && !s->lift.moving)
        name=za_room_level_name(s,r,level);
    bool cafe=strstr(name,"Coffee") || strstr(name,"Kettle") || strstr(name,"Bakery") ||
              strstr(name,"Cafe") || strstr(name,"Banquet") || strstr(name,"Diner");
    bool hall=r->district==2 || (r->flags & ZA_ROOM_LOOKOUT) || strstr(name,"Station") ||
              strstr(name,"Gallery") || strstr(name,"Recital");
    bool home=strstr(name,"House") || strstr(name,"Suite") || strstr(name,"Inn") ||
              strstr(name,"Hotel") || strstr(name,"Reading") || strstr(name,"Library") ||
              strstr(name,"Apartment") || strstr(name,"Office") || strstr(name,"Clinic");
    if (strstr(name,"Garden")) g[STREET]+=.08f*amount;
    if (strstr(name,"Tickets") || strstr(name,"Station")) g[CROWD]+=.09f*amount;
    g[ROOM] = amount*(hall ? .025f : .12f);
    if (hall) g[HALL]=amount*.14f;
    if (cafe) g[CUPS]=amount*.16f;
    if (home && (r->flags & ZA_ROOM_TIMBER)) g[HEARTH]=amount*.21f;
    if (s->lift.moving) g[MOTOR]=amount*.18f*s->lift.closed;
    if (hall) return PALACE;
    if (home) return HOME;
    if (strstr(name,"Club") || strstr(name,"Records") || strstr(name,"Studio") ||
        strstr(name,"Arcade") || strstr(name,"Lounge")) return QUAY;
    return SHOP;
}

void za_audio_update(za_audio *a, const za_scene *s, za_vec3 ear, f32 step_speed) {
    if (!a || !a->enabled || !s) return;
    bool city=za_is_asterfall(s);
    bool dusk=s->mood==ZA_MOOD_DUSK;
    f32 g[LAYERS]={0};
    layer music=dusk ? NIGHT : s->mood==ZA_MOOD_GOLDEN ? SUNSET : BRIDGE;
    f32 inside=0;
    const za_scene_room *r=s->eye_room;
    if (r) {
        za_vec3 sill=za_v3(r->door[0],r->door[1]+1.5f,r->door[2]);
        f32 open=s->door_open[r-s->asset.rooms]/255.f;
        inside=1.f-open*proximity(za_v3_len(za_v3_sub(ear,sill)),.32f,4.5f);
    }
    f32 outside=1.f-.93f*inside;
    g[STREET]=outside*(dusk ? .055f : .20f);
    g[CRICKETS]=outside*(dusk ? .21f : s->mood==ZA_MOOD_GOLDEN ? .07f : 0);
    if (city) {
        /* Starwater spans z=10..26. The express uses the same local time
           and transform as the rendered carriage, even outside the frustum. */
        f32 altitude=proximity(ear.y,6,40);
        g[WATER]=outside*altitude*.24f*proximity(ear.z-18,8,24);
        f32 market=proximity(ear.z+3,10,26)*proximity(ear.x,23,54);
        f32 quay=proximity(ear.z-67,28,53)*proximity(ear.x,48,90);
        g[CROWD]=outside*altitude*(dusk ? .09f : .17f)*ZA_MAX(market,quay);
        za_vec3 rail=za_v3(za_express_offset(s->time_sec),8.2f,66.f);
        za_vec3 delta=za_v3_sub(rail,ear);
        f32 distance=za_v3_len(delta);
        g[RAIL]=outside*.21f*proximity(distance,12,48);
        if (g[RAIL]>0)
            InterlockedExchange(&a->train_pan,(LONG)(560*za_v3_dot(delta,a->right)/ZA_MAX(distance,6.f)));
        passersby(a,s,ear,outside);
        if (music==BRIDGE) {
            if (market>.74f && ear.z<8) music=MARKET;
            else if (ear.z>31) music=QUAY;
            else if (ear.z<-35 && fabsf(ear.x)<54) music=PALACE;
        }
    }
    g[music]=.36f;
    if (r && inside>0) {
        layer local=interior(s,r,ear,g,inside);
        f32 blend=za_smoothstep(.15f,.85f,inside);
        g[music]*=1.f-blend;
        g[local]+=.29f*blend;
    }
    for (u32 i=0; i<LAYERS; ++i) {
        f32 bus=i<STREET ? a->levels.music : a->levels.ambience;
        LONG target=(LONG)(g[i]*bus*10000.f+.5f);
        if (a->target[i]!=target) InterlockedExchange(&a->target[i],target);
    }
    LONG reflections=(LONG)(inside*(r && (r->district==2 || r->flags & ZA_ROOM_LOOKOUT) ? 210 : 58));
    if (reflections!=a->reflections) InterlockedExchange(&a->reflections,reflections);
    entrances(a,s);
    if (step_speed>0 && s->char_count)
        footfall(a,floor_at(s,s->chars[s->player_idx].pos),step_speed);
}

void za_audio_listen(za_audio *a, const za_scene *s, const za_camera_state *camera, f32 step_speed) {
    if (!a || !a->enabled) return;
    za_vec3 d=za_v3_sub(camera->aim,camera->eye);
    if (d.x*d.x+d.z*d.z>.0001f) a->right=za_v3_norm(za_v3(-d.z,0,d.x));
    za_audio_update(a,s,camera->eye,step_speed);
}
