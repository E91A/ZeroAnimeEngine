#include "za_audio.h"

#include <windows.h>
#include <mmsystem.h>

#define ZA_AUDIO_BUF_COUNT 4u
#define ZA_AUDIO_BUF_FRAMES 1024u
#define ZA_AUDIO_MAX_VOICES 8u
#define ZA_AUDIO_UI_Q_MASK 15u

typedef struct za_voice {
    bool active;
    bool noise_mode;
    f32  freq;
    f32  phase;
    f32  env;
    f32  attack;
    f32  decay;
    f32  gain;
    f32  pan;
    f32  harm2;
    f32  harm3;
    f32  lp;
} za_voice;

typedef enum za_footing {
    ZA_STEP_STREET, ZA_STEP_WOOD, ZA_STEP_TILE, ZA_STEP_HALL
} za_footing;

struct za_audio {
    bool enabled;
    volatile LONG running;
    volatile LONG mood;
    volatile LONG step_write;
    LONG step_read;
    volatile LONG step;
    volatile LONG enclosure_q;
    u32 last_room; /* Game thread only. */
    f32 enclosure; /* Mixer thread only. */
    volatile LONG ui_write;
    LONG ui_read;
    u32 ui_queue[ZA_AUDIO_UI_Q_MASK + 1u];

    HWAVEOUT hwo;
    HANDLE evt;
    HANDLE thread;
    WAVEHDR headers[ZA_AUDIO_BUF_COUNT];
    i16 pcm[ZA_AUDIO_BUF_COUNT][ZA_AUDIO_BUF_FRAMES * ZA_AUDIO_CH];

    u32 rng;
    f64 t_sec;
    f32 g_day;
    f32 g_golden;
    f32 g_dusk;
    f32 pink_l;
    f32 pink_r;
    f32 breeze_l;
    f32 breeze_r;
    f32 cic_lp;
    f32 cic_phase;
    f32 cic_fm;
    f32 crk_phase;
    f32 furin_timer;
    f32 step_pan_sign;
    za_voice voices[ZA_AUDIO_MAX_VOICES];
};

static f32 audio_rand_sym(u32 *s) {
    u32 x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x6D2B79F5u;
    return ((f32)(x & 0x00FFFFFFu) / (f32)0x00800000u) - 1.0f;
}

static f32 audio_rand_01(u32 *s) {
    return audio_rand_sym(s) * 0.5f + 0.5f;
}

static void spawn_voice(za_audio *a, f32 freq, f32 gain, f32 decay, f32 pan,
                        f32 harm2, f32 harm3, bool noise_mode) {
    int slot = 0;
    f32 lowest = 1e9f;
    for (int i = 0; i < (int)ZA_AUDIO_MAX_VOICES; ++i) {
        if (!a->voices[i].active) {
            slot = i;
            break;
        }
        if (a->voices[i].env < lowest) {
            lowest = a->voices[i].env;
            slot = i;
        }
    }
    za_voice *v = &a->voices[slot];
    v->active = true;
    v->noise_mode = noise_mode;
    v->freq = freq;
    v->phase = 0.0f;
    v->env = 0.0f;
    v->attack = noise_mode ? 0.002f : 0.004f;
    v->decay = decay;
    v->gain = gain;
    v->pan = za_clampf(pan, -1.0f, 1.0f);
    v->harm2 = harm2;
    v->harm3 = harm3;
    v->lp = 0.0f;
}

static void trigger_ui_sfx(za_audio *a, u32 kind, za_mood mood) {
    switch (kind) {
    case ZA_SFX_UI_MOVE:
        spawn_voice(a, 659.25f, 0.08f, 0.14f, 0.0f, 0.18f, 0.0f, false);
        break;
    case ZA_SFX_UI_CONFIRM:
        spawn_voice(a, 523.25f, 0.11f, 0.42f, -0.18f, 0.24f, 0.06f, false);
        spawn_voice(a, 783.99f, 0.09f, 0.56f, 0.18f, 0.20f, 0.05f, false);
        break;
    case ZA_SFX_UI_BACK:
        spawn_voice(a, 587.33f, 0.08f, 0.20f, 0.12f, 0.18f, 0.0f, false);
        spawn_voice(a, 440.00f, 0.08f, 0.34f, -0.12f, 0.14f, 0.0f, false);
        break;
    case ZA_SFX_UI_MOOD: {
        f32 root = mood == ZA_MOOD_DAY ? 523.25f : (mood == ZA_MOOD_GOLDEN ? 440.00f : 349.23f);
        spawn_voice(a, root, 0.10f, 0.90f, -0.25f, 0.20f, 0.06f, false);
        spawn_voice(a, root * 1.5f, 0.08f, 1.10f, 0.22f, 0.15f, 0.04f, false);
        spawn_voice(a, root * 2.0f, 0.05f, 1.25f, 0.0f, 0.10f, 0.0f, false);
    } break;
    case ZA_SFX_UI_TALK:
        spawn_voice(a, 587.33f, 0.08f, 0.18f, -0.08f, 0.22f, 0.0f, false);
        spawn_voice(a, 880.00f, 0.06f, 0.26f, 0.12f, 0.12f, 0.0f, false);
        break;
    case ZA_SFX_SHOP:
        spawn_voice(a, 1318.51f, .046f, .92f, -.36f, .26f, .22f, false);
        spawn_voice(a, 1975.53f, .026f, .47f,  .28f, .17f, .12f, false);
        break;
    case ZA_SFX_LIFT:
        spawn_voice(a, 880.f, .062f, .70f, .13f, .15f, .07f, false);
        spawn_voice(a, 660.f, .043f, .89f,-.13f, .16f, .05f, false);
        break;
    case ZA_SFX_UI_PHOTO:
        spawn_voice(a, 0.0f, 0.12f, 0.03f, 0.0f, 0.0f, 0.0f, true);
        spawn_voice(a, 1046.50f, 0.08f, 0.55f, 0.15f, 0.26f, 0.08f, false);
        break;
    default:
        break;
    }
}

static void trigger_step_sfx(za_audio *a, f32 speed_norm, za_footing floor) {
    f32 s = za_clampf(speed_norm, 0.2f, 1.0f);
    f32 pitch = 118.0f + audio_rand_sym(&a->rng) * 18.0f + s * 24.0f;
    f32 pan = a->step_pan_sign * 0.18f;
    a->step_pan_sign = -a->step_pan_sign;
    if (floor == ZA_STEP_WOOD) {
        spawn_voice(a, pitch*.79f, .059f*s, .153f, pan, .41f, .34f, false);
        spawn_voice(a, pitch*3.1f, .019f, .06f, -pan, .2f, .16f, false);
        spawn_voice(a, 0.f, .029f*s, .034f, pan, 0.f, 0.f, true);
        return;
    }
    if (floor == ZA_STEP_TILE || floor == ZA_STEP_HALL) {
        f32 tail = floor == ZA_STEP_HALL ? .38f : .155f;
        spawn_voice(a, pitch*1.24f, .057f*s, .072f, pan, .22f, .09f, false);
        spawn_voice(a, pitch*4.28f, .014f, tail, -pan, .13f, .12f, false);
        spawn_voice(a, 0.f, .043f*s, tail*.48f, pan, 0.f, 0.f, true);
        return;
    }
    spawn_voice(a, pitch, 0.075f * (0.65f + 0.35f * s), 0.07f, pan, 0.12f, 0.0f, false);
    spawn_voice(a, 0.0f, 0.055f * (0.6f + 0.4f * s), 0.042f, pan, 0.0f, 0.0f, true);
}

static void mix_block(za_audio *a, i16 *out_pcm, u32 frames) {
    static const f32 furin_notes[5] = { 1046.50f, 1174.66f, 1318.51f, 1567.98f, 1760.00f };
    const f32 inv_sr = 1.0f / (f32)ZA_AUDIO_SR;
    za_mood mood = (za_mood)InterlockedCompareExchange(&a->mood, 0, 0);
    if (mood >= ZA_MOOD_COUNT) mood = ZA_MOOD_DAY;

    while (a->step_read != InterlockedCompareExchange(&a->step_write, 0, 0)) {
        a->step_read++;
        u32 step = (u32)InterlockedCompareExchange(&a->step, 0, 0);
        trigger_step_sfx(a, (step & 0xffffu)*.001f, (za_footing)(step >> 16));
    }
    while (a->ui_read != InterlockedCompareExchange(&a->ui_write, 0, 0)) {
        u32 idx = (u32)(a->ui_read & (LONG)ZA_AUDIO_UI_Q_MASK);
        a->ui_read++;
        trigger_ui_sfx(a, a->ui_queue[idx], mood);
    }

    f32 enclosure = (f32)InterlockedCompareExchange(&a->enclosure_q, 0, 0) * .001f;
    f32 t_day = mood == ZA_MOOD_DAY ? 1.0f : 0.0f;
    f32 t_gol = mood == ZA_MOOD_GOLDEN ? 1.0f : 0.0f;
    f32 t_dsk = mood == ZA_MOOD_DUSK ? 1.0f : 0.0f;

    for (u32 i = 0; i < frames; ++i) {
        a->g_day = za_lerp(a->g_day, t_day, 0.00018f);
        a->g_golden = za_lerp(a->g_golden, t_gol, 0.00018f);
        a->g_dusk = za_lerp(a->g_dusk, t_dsk, 0.00018f);
        a->t_sec += (f64)inv_sr;
        f32 tf = (f32)a->t_sec;

        f32 nl = audio_rand_sym(&a->rng);
        f32 nr = audio_rand_sym(&a->rng);
        a->pink_l = a->pink_l * 0.985f + nl * 0.045f;
        a->pink_r = a->pink_r * 0.985f + nr * 0.045f;
        a->breeze_l = a->breeze_l * 0.992f + a->pink_l * 0.08f;
        a->breeze_r = a->breeze_r * 0.992f + a->pink_r * 0.08f;

        f32 swell = 0.65f + 0.35f * sinf(tf * 0.56f);
        f32 wave_lap = 0.45f + 0.55f * (0.5f + 0.5f * sinf(tf * 0.85f));
        f32 breeze_gain = a->g_day * (0.20f * swell) + a->g_golden * (0.24f * wave_lap) + a->g_dusk * (0.28f * wave_lap);

        f32 l = a->breeze_l * breeze_gain;
        f32 r = a->breeze_r * breeze_gain;

        f32 cic_amt = a->g_day * 1.0f + a->g_golden * 0.32f;
        if (cic_amt > 0.002f) {
            a->cic_fm += (3.8f + 0.4f * sinf(tf * 0.27f)) * ZA_TAU * inv_sr;
            if (a->cic_fm > ZA_TAU) a->cic_fm -= ZA_TAU;
            f32 mod = 0.55f + 0.45f * sinf(a->cic_fm);
            f32 env = 0.55f + 0.45f * sinf(tf * 0.41f + 1.2f);
            a->cic_phase += (3480.0f + 110.0f * sinf(a->cic_fm)) * ZA_TAU * inv_sr;
            if (a->cic_phase > ZA_TAU) a->cic_phase -= ZA_TAU;
            f32 raw = sinf(a->cic_phase) * 0.6f + nl * 0.25f;
            a->cic_lp = a->cic_lp * 0.91f + raw * 0.09f;
            f32 s = a->cic_lp * mod * env * cic_amt * 0.045f;
            l += s * 0.92f;
            r += s * 1.06f;
        }

        if (a->g_dusk > 0.002f) {
            f32 cyc = fmodf(tf, 1.35f);
            f32 chirp = 0.0f;
            if (cyc < 0.075f) {
                chirp = sinf(cyc * (ZA_PI / 0.075f));
            } else if (cyc > 0.11f && cyc < 0.185f) {
                chirp = sinf((cyc - 0.11f) * (ZA_PI / 0.075f));
            }
            a->crk_phase += 4060.0f * ZA_TAU * inv_sr;
            if (a->crk_phase > ZA_TAU) a->crk_phase -= ZA_TAU;
            f32 cs = sinf(a->crk_phase) * chirp * a->g_dusk * 0.014f;
            l += cs * 1.1f;
            r += cs * 0.72f;
        }

        /* Smooth at sample rate. Keep steps, speech cues and UI audible. */
        a->enclosure = za_lerp(a->enclosure, enclosure, .00024f);
        f32 outdoors = 1.f - .87f*a->enclosure;
        l *= outdoors;
        r *= outdoors;
        a->furin_timer -= inv_sr;
        if (a->furin_timer <= 0.0f) {
            f32 chance = a->g_day * 1.0f + a->g_golden * 0.75f + a->g_dusk * 0.35f;
            if (chance > 0.15f) {
                u32 ni = (u32)(audio_rand_01(&a->rng) * 4.99f);
                f32 base = furin_notes[ni] * (a->g_dusk > 0.5f ? 0.5f : 1.0f);
                f32 pan = audio_rand_sym(&a->rng) * 0.65f;
                spawn_voice(a, base, 0.032f * chance * outdoors, 1.6f, pan, 0.28f, 0.12f, false);
            }
            a->furin_timer = 5.5f + audio_rand_01(&a->rng) * 6.5f;
        }

        for (int vi = 0; vi < (int)ZA_AUDIO_MAX_VOICES; ++vi) {
            za_voice *v = &a->voices[vi];
            if (!v->active) continue;
            if (v->attack > 0.0f) {
                v->env += inv_sr / v->attack;
                if (v->env >= 1.0f) {
                    v->env = 1.0f;
                    v->attack = 0.0f;
                }
            } else {
                v->env *= expf(-inv_sr * (4.8f / ZA_MAX(v->decay, 0.01f)));
                if (v->env < 0.0008f) {
                    v->active = false;
                    continue;
                }
            }
            f32 sample;
            if (v->noise_mode) {
                f32 wn = audio_rand_sym(&a->rng);
                v->lp = v->lp * 0.80f + wn * 0.20f;
                sample = (wn - v->lp) * v->env * v->gain;
            } else {
                v->phase += v->freq * ZA_TAU * inv_sr;
                if (v->phase > ZA_TAU) v->phase -= ZA_TAU;
                f32 s = sinf(v->phase) + v->harm2 * sinf(v->phase * 2.0f) + v->harm3 * sinf(v->phase * 2.71f);
                sample = s * v->env * v->gain;
            }
            f32 pl = 0.7071f * (1.0f - v->pan * 0.45f);
            f32 pr = 0.7071f * (1.0f + v->pan * 0.45f);
            l += sample * pl;
            r += sample * pr;
        }

        l = tanhf(l * 1.15f) * 0.65f;
        r = tanhf(r * 1.15f) * 0.65f;
        out_pcm[i * 2u + 0u] = (i16)za_clampf(l * 32767.0f, -32767.0f, 32767.0f);
        out_pcm[i * 2u + 1u] = (i16)za_clampf(r * 32767.0f, -32767.0f, 32767.0f);
    }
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

static za_result allocate_mixer(za_audio **out, za_arena *arena) {
    if (!out || !arena) return ZA_ERR_INVALID;
    *out = NULL;
    za_audio *a = ZA_PUSH_STRUCT(arena, za_audio);
    if (!a) return ZA_ERR_MEMORY;
    a->rng = 0x51A7BEEFu;
    a->g_day = 1.0f;
    a->furin_timer = 3.2f;
    a->step_pan_sign = 1.0f;
    *out = a;
    return ZA_OK;
}

za_result za_audio_create_offline(za_audio **out, za_arena *arena) {
    za_result rc = allocate_mixer(out,arena);
    if (rc == ZA_OK) (*out)->enabled = true;
    return rc;
}

bool za_audio_render(za_audio *audio, i16 *stereo, u32 frames) {
    if (!audio || !audio->enabled || audio->hwo || !stereo) return false;
    mix_block(audio,stereo,frames);
    return true;
}

za_result za_audio_create(za_audio **out, za_arena *arena, bool disabled) {
    if (!out || !arena) return ZA_ERR_INVALID;
    *out = NULL;
    if (disabled) return ZA_OK;
    za_result rc = allocate_mixer(out,arena);
    if (rc != ZA_OK) return rc;
    za_audio *a = *out;
    HANDLE evt = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!evt) return ZA_OK;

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
        return ZA_OK;
    }

    a->evt = evt;
    a->hwo = hwo;
    a->enabled = true;
    InterlockedExchange(&a->running, 1);

    for (u32 b = 0; b < ZA_AUDIO_BUF_COUNT; ++b) {
        memset(&a->headers[b], 0, sizeof(WAVEHDR));
        a->headers[b].lpData = (LPSTR)a->pcm[b];
        a->headers[b].dwBufferLength = sizeof(a->pcm[b]);
        waveOutPrepareHeader(a->hwo, &a->headers[b], sizeof(WAVEHDR));
        mix_block(a, a->pcm[b], ZA_AUDIO_BUF_FRAMES);
        waveOutWrite(a->hwo, &a->headers[b], sizeof(WAVEHDR));
    }

    a->thread = CreateThread(NULL, 0, audio_thread_proc, a, 0, NULL);
    if (!a->thread) {
        InterlockedExchange(&a->running, 0);
        waveOutReset(a->hwo);
        for (u32 b = 0; b < ZA_AUDIO_BUF_COUNT; ++b) {
            waveOutUnprepareHeader(a->hwo, &a->headers[b], sizeof(WAVEHDR));
        }
        waveOutClose(a->hwo);
        CloseHandle(a->evt);
        a->hwo = NULL;
        a->evt = NULL;
        a->enabled = false;
    }
    return ZA_OK;
}

void za_audio_destroy(za_audio *audio) {
    if (!audio || !audio->enabled) return;
    InterlockedExchange(&audio->running, 0);
    if (audio->evt) SetEvent(audio->evt);
    if (audio->thread) {
        WaitForSingleObject(audio->thread, 1500u);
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
    audio->enabled = false;
}

void za_audio_update(za_audio *audio, const za_scene *s, za_vec3 ear, f32 step_speed) {
    if (!audio || !audio->enabled) return;
    InterlockedExchange(&audio->mood, (LONG)(s->mood < ZA_MOOD_COUNT ? s->mood : ZA_MOOD_DAY));
    /* Follow the listener through the actual opening. Looking away from a
       still-open door must not make the street go abruptly silent. */
    const za_scene_room *eye = s->eye_room;
    if (s->asset.rooms) {
        f32 indoors = 0.f;
        if (eye) {
            za_vec3 sill = za_v3(eye->door[0], eye->door[1]+1.5f, eye->door[2]);
            f32 range = za_v3_len(za_v3_sub(ear, sill));
            f32 open = (f32)s->door_open[eye-s->asset.rooms] / 255.f;
            indoors = 1.f - open*(1.f-za_smoothstep(.32f, 4.5f, range));
        }
        InterlockedExchange(&audio->enclosure_q,(LONG)(indoors*1000.f+.5f));
    }

    /* Footfalls and shop bells follow the actor, even in first person.
       Publish only scalar data. The mixer never reads the scene. */
    const za_scene_room *room = s->player_room;
    u32 id = room ? (u32)(room-s->asset.rooms)+1u : 0u;
    if (id && audio->last_room != id && (room->flags & ZA_ROOM_TIMBER) && s->hosts[id-1])
        za_audio_play_ui(audio, ZA_SFX_SHOP);
    audio->last_room = id;
    if (step_speed > 0) {
        za_footing material = ZA_STEP_STREET;
        if (room) {
            f32 area = (room->max[0]-room->min[0])*(room->max[2]-room->min[2]);
            material = room->flags & ZA_ROOM_TIMBER ? ZA_STEP_WOOD :
                       area > 210.f ? ZA_STEP_HALL : ZA_STEP_TILE;
        }
        u32 speed = (u32)(za_clampf(step_speed, .2f, 1.f)*1000.f);
        InterlockedExchange(&audio->step,(LONG)(speed | ((u32)material << 16)));
        InterlockedIncrement(&audio->step_write);
    }
}

void za_audio_play_ui(za_audio *audio, u32 kind) {
    if (!audio || !audio->enabled) return;
    u32 idx = (u32)(audio->ui_write & (LONG)ZA_AUDIO_UI_Q_MASK);
    audio->ui_queue[idx] = kind;
    MemoryBarrier();
    InterlockedIncrement(&audio->ui_write);
}
