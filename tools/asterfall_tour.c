/* Record the real game, the cinematic tours and uninterrupted gameplay visits.
   Keep the capture tool separate from the shipping entry point. */
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "za_anim.h"
#include "za_audio.h"
#include "za_game.h"
#include "za_renderer.h"
#include "za_ui.h"
#include "za_visits.h"

typedef struct shot {
    const char *name;
    za_mood mood;
    za_vec3 eye0, eye1, target0, target1;
    f32 fov;  /* Zero keeps the regular third-person camera. */
} shot;

static const shot tour[] = {
    {"Palace", ZA_MOOD_DAY, {21,16,40}, {12,15,37}, {-10,16,-31}, {-6,15,-32}, 47},
    {"Crossing", ZA_MOOD_DAY, {0}, {0}, {0}, {0}, 0},
    {"Market", ZA_MOOD_GOLDEN, {-2.17f,1.62f,9}, {-1.5f,2.14f,-4},
        {0,4.4f,-11}, {1,6.6f,-21}, 56},
    {"Court", ZA_MOOD_GOLDEN, {-1,6.3f,-36.5f}, {-3.4f,7.56f,-46.3f},
        {0,8.4f,-52}, {0,10.1f,-53}, 58},
    {"Harbor", ZA_MOOD_GOLDEN, {-29.5f,1.47f,21.5f}, {-22.4f,1.08f,21.8f},
        {2,3.2f,13.5f}, {1,3.1f,13.4f}, 47},
    {"Gate", ZA_MOOD_DUSK, {-1.75f,1.63f,19.8f}, {.5f,1.91f,29.8f},
        {.6f,6.4f,41}, {0,5.6f,44}, 56},
    {"Station", ZA_MOOD_DUSK, {2.24f,1.38f,42.24f}, {.5f,2.3f,51},
        {-.48f,6.6f,70}, {0,8,72}, 54},
    {"Sky", ZA_MOOD_DAY, {26,22,10}, {14,26,19}, {-4,23.5f,-54}, {-6,21,-54}, 48}
};

static const shot interiors[] = {
    {"Dawn Bakery", ZA_MOOD_DAY, {0}, {0}, {0}, {0}, 0},
    {"Hearth House", ZA_MOOD_GOLDEN,
        {-40.52f,1.52f,-4.65f}, {-41.87f,1.69f,-4.33f},
        {-45.02f,2.1f,-4.97f}, {-45.38f,2.4f,-5.24f}, 72},
    {"Star Palace", ZA_MOOD_DAY, {0,5.75f,-59.14f}, {.44f,6.34f,-74.7f},
        {0,7.77f,-86.03f}, {0,7.54f,-86.14f}, 62},
    {"Royal Library", ZA_MOOD_GOLDEN, {-28.93f,5.73f,-68.116f}, {-25.71f,6.9f,-73.53f},
        {-25.14f,6.642f,-81.73f}, {-22.39f,7.54f,-82.33f}, 65},
    {"Nova Records", ZA_MOOD_DUSK, {-10.52f,1.53f,85.114f}, {-15.7f,1.59f,84.979f},
        {-19.11f,1.58f,85.17f}, {-19.56f,1.44f,82.64f}, 68},
    {"Meridian Station", ZA_MOOD_DUSK, {.39f,1.69f,89.65f}, {-2.57f,2.213f,93.33f},
        {-1.25f,2.84f,99.21f}, {.33f,3.98f,99.85f}, 72},
    {"Pixel Arcade", ZA_MOOD_DUSK, {-95.55f,49.425f,33.197f}, {-96.47f,49.57f,35.083f},
        {-94.53f,49.33f,39.46f}, {-98.48f,49.45f,38.38f}, 74},
    {"Lookout", ZA_MOOD_GOLDEN, {-.972f,39.012f,111.134f}, {-3.963f,39.828f,109.143f},
        {-4.365f,38.171f,106.431f}, {-6.41f,36.86f,100.34f}, 69}
};

typedef struct walk_route {
    const char *option, *prefix, *title;
    u32 id;
} walk_route;

static const walk_route routes[] = {
    {"--ride","doors/ride","Meridian Observatory",ZA_OBSERVATORY},
    {"--visit","doors/visit","A morning at Dawn Bakery",ZA_BAKERY},
    {"--loft","doors/loft","Hearth House",ZA_HOUSE},
    {"--court","doors/court","Hall of the Morning Star",ZA_PALACE},
    {"--bridge","doors/bridge","From the bridge to the throne",ZA_BRIDGE_WALK}
};

static FILE *open_stream(void) {
    /* Keep all diagnostic output, including the game log, off the video pipe. */
    if (_isatty(_fileno(stdout))) return NULL;
    int fd = _dup(_fileno(stdout));
    if (fd < 0) return NULL;
    if (_setmode(fd, _O_BINARY) < 0 || _dup2(_fileno(stderr), _fileno(stdout)) < 0) {
        _close(fd);
        return NULL;
    }
    FILE *stream = _fdopen(fd, "wb");
    if (!stream) _close(fd);
    return stream;
}

#define REQUIRE(expr) do { if (!(expr)) { \
    fprintf(stderr, "Capture failed at %d: %s\n", __LINE__, #expr); goto finish; \
} } while (0)

int main(int argc, char **argv) {
    const bool proof = argc >= 2 && !strcmp(argv[1], "--proof");
    const bool audio_only = argc >= 2 && !strcmp(argv[1], "--audio");
    const bool portraits = proof && argc == 3 && !strcmp(argv[2], "--staff");
    const bool indoors = argc == 3 && !strcmp(argv[2], "--interiors");
    const walk_route *route = NULL;
    if (argc == 3) for (u32 i=0; i<ZA_ARRAY_LEN(routes); ++i)
        if (!strcmp(argv[2],routes[i].option)) route = routes+i;
    const bool realtime = route != NULL;
    const za_visit *script = route ? za_visits+route->id : NULL;
    if (argc < 2 || (argc > 2 && !indoors && !realtime && !portraits) || (!audio_only && !proof && strcmp(argv[1], "--render"))) {
        fprintf(stderr, "Use --audio, --proof or --render, optionally with --interiors, --ride, --visit, --loft, --court or --bridge.\n");
        return 2;
    }
    int result = 1;
    za_arena arena = {0}, upload = {0};
    za_renderer *renderer = NULL;
    za_game *game = NULL;
    za_audio *mixer = NULL;
    FILE *effects = NULL;
    za_ui *ui = NULL;
    za_scene scene;
    za_config cfg;
    za_config_default(&cfg);
    cfg.headless = cfg.no_sound = true;
    cfg.directory = script && script->directory;
    cfg.start_in_play = !cfg.directory;
    cfg.width = proof ? 768 : realtime ? 1920 : 3840;
    cfg.height = cfg.width * 9 / 16;
    if (indoors || (script && !script->directory))
        snprintf(cfg.arrival, sizeof(cfg.arrival), "%s", indoors ? "bakery" : script->name);
    size_t size = (size_t)cfg.width * cfg.height * 4;
    FILE *stream = proof || audio_only ? NULL : open_stream();
    u8 *frame = proof || audio_only ? NULL : malloc(size);
    REQUIRE(proof || audio_only || (stream && frame));
    REQUIRE(za_arena_init(&arena, 128u << 20) == ZA_OK);
    REQUIRE(za_arena_init(&upload, 128u << 20) == ZA_OK);
    if (!audio_only) REQUIRE(za_renderer_create(&renderer, &arena, NULL, cfg.width, cfg.height, &cfg) == ZA_OK);
    REQUIRE(za_scene_load(&arena, &upload, &scene, "assets/scenes/asterfall.zascene") == ZA_OK);
    scene.rt_enabled = true;
    if (!audio_only) REQUIRE(za_renderer_upload_scene(renderer, &scene) == ZA_OK);
    za_scene_finish_upload(&scene, &upload);
    za_anim_init_scene(&scene);
    REQUIRE(za_game_create(&game, &arena, &scene, &cfg) == ZA_OK);
    if (realtime && !audio_only) {
        REQUIRE(za_ui_create(&ui, &arena, renderer) == ZA_OK);
    }
    if (!portraits) {
        REQUIRE(za_audio_create_offline(&mixer,&arena) == ZA_OK);
        char file[128];
        if (audio_only)
            snprintf(file,sizeof(file),"build/Shiomi-%s.pcm",route ? script->name : indoors ? "interiors" : "skyline");
        else
            snprintf(file,sizeof(file),"build/%s.pcm",route ? route->prefix : indoors ? "doors/interiors" : "city/skyline");
        effects = fopen(file,"wb");
        REQUIRE(effects);
    }
    za_camera_state cam = {0};
    cam.near_z = .1f;
    cam.far_z = 900;
    const f32 dt = 1.0f / 60.0f;
    if (portraits) {
        u32 recorded = 0;
        for (u32 i=0; i<scene.char_count; ++i) {
            const za_char_runtime *actor = scene.chars+i;
            if (!(actor->role_flags & ZA_CHAR_HOST)) continue;
            f32 height = scene.rigs[actor->rig_idx].header->height;
            cam.eye = za_v3_add(actor->pos,za_v3(-sinf(actor->yaw),.88f*height,-cosf(actor->yaw)));
            cam.aim = za_v3_add(actor->pos,za_v3(0,.847f*height,0));
            cam.fov_deg = 53.f;
            za_camera_update_matrices(&cam,(f32)cfg.width/cfg.height);
            za_scene_cull(&scene,&cam);
            za_anim_update_scene(&scene,dt,ZA_INVALID_INDEX);
            za_renderer_render(renderer,&scene,&cam,dt);
            char path[128];
            snprintf(path,sizeof(path),"build/doors/host_%02u.png",recorded++);
            fprintf(stderr,"[%02u] %s (%u)\n",recorded-1,actor->name,actor->rig_idx);
            REQUIRE(za_renderer_save_png(renderer,path) == ZA_OK);
            if (recorded<=3 || recorded==9) {
                scene.chars[i].blink = 1.f;
                cam.fov_deg = 24.f;
                cam.aim.y = actor->pos.y+.888f*height;
                za_camera_update_matrices(&cam,(f32)cfg.width/cfg.height);
                za_renderer_render(renderer,&scene,&cam,dt);
                snprintf(path,sizeof(path),"build/doors/blink_%02u.png",recorded-1);
                REQUIRE(za_renderer_save_png(renderer,path) == ZA_OK);
            }
        }
        REQUIRE(recorded);
        result = 0;
        goto finish;
    }
    const u32 ticks = realtime ? script->ticks : 240u;
    const u32 stride = realtime ? 1 : 2;
    shot visit = {0};
    if (route) {
        visit.name = route->title;
        visit.mood = script->mood;
    }
    const shot *list = route ? &visit : indoors ? interiors : tour;
    const u32 count = route ? 1u : indoors ? ZA_ARRAY_LEN(interiors) : ZA_ARRAY_LEN(tour);
    u32 proof_index = 0, audio_ticks = 0, pause = 0;
    f64 mix_time = 0;
    for (u32 j = 0; j < count; ++j) {
        const shot *cut = &list[j];
        const bool walk = cut->fov == 0;
        fprintf(stderr, "[tour] %s\n", cut->name);
        za_game_set_mood(game, &scene, cut->mood);
        if (walk && list == tour) za_game_teleport(game, &scene, za_v3(0, 0, 20.5f), 0);
        if (j > 0 && list[j-1].fov == 0) za_game_teleport(game, &scene, za_v3(34, 0, 18), 0);
        if (walk) za_game_set_camera_override(game, false, (za_vec3){0}, (za_vec3){0}, 0);
        za_input keys = {0};
        keys.keys[ZA_KEY_W] = walk;
        for (u32 tick = 0; tick < ticks; ) {
            f32 t = (f32)tick / (ticks - 1);
            t = za_lerp(t, t * t * (3 - 2 * t), .4f);
            if (!walk) za_game_set_camera_override(game, true, za_v3_lerp(cut->eye0, cut->eye1, t),
                                                   za_v3_lerp(cut->target0, cut->target1, t), cut->fov);
            if (route) keys = script->input(tick);
            if (indoors && walk) {
                keys.keys[ZA_KEY_W] = tick < 153;
                keys.mouse_right = true;
                keys.mouse_dx = za_visit_turn(tick, 136, 222, .24f) / .0045f;
            }
            za_game_snapshot snap = {0};
            scene.time_sec = audio_ticks * dt;
            za_game_update(game, &scene, &cam, &keys, dt, mixer, &snap);
            za_camera_update_matrices(&cam, (f32)cfg.width / cfg.height);
            za_scene_cull(&scene, &cam);
            za_anim_update_scene(&scene, dt, snap.talking_npc_idx);
            if (mixer) {
                i16 samples[ZA_AUDIO_CH * (ZA_AUDIO_SR/60)];
                u64 start=za_time_now();
                za_audio_listen(mixer,&scene,&cam,snap.step_triggered ? snap.step_speed_norm : 0.f);
                REQUIRE(za_audio_render(mixer,samples,ZA_AUDIO_SR/60));
                mix_time+=za_time_diff_ms(start,za_time_now());
                REQUIRE(fwrite(samples,sizeof(samples),1,effects)==1);
                ++audio_ticks;
            }
            if (route) {
                za_vec3 p = scene.chars[scene.player_idx].pos;
                if (proof && (tick%60==0 || tick==ticks-1))
                    fprintf(stderr,"%u: %.2f %.2f %.2f, mode %u, %s\n",tick,p.x,p.y,p.z,snap.mode,
                            scene.player_room ? scene.player_room->name : "street");
                REQUIRE(za_visit_on_course(script,tick,&scene,snap.mode));
            }
            /* Hold the idle frame before a scripted advance until the line
               ends. The benchmark itself retains its fixed controller trace. */
            u32 shot_tick=tick;
            bool waiting=false;
            if (snap.mode==ZA_MODE_DIALOGUE && route && tick+1<ticks) {
                za_input next=script->input(tick+1);
                if (next.keys_pressed[ZA_KEY_E]) {
                    REQUIRE(audio_ticks<ticks+1200);
                    if (!za_audio_offline_speaking(mixer)) ++pause;
                    waiting=pause<=16;
                }
            }
            if (!waiting) {
                ++tick;
                pause=0;
            }
            if (audio_only || shot_tick % stride) continue;
            if (proof && (indoors || realtime ? shot_tick % (realtime ? 30u : 40u) != 0 && shot_tick != ticks-stride
                                            : shot_tick != 0 && shot_tick != 120 && shot_tick != 238)) continue;
            za_renderer_render(renderer, &scene, &cam, (f32)stride * dt);
            if (ui) {
                za_render_stats stats = {0};
                za_renderer_get_stats(renderer, &stats);
                za_ui_render(ui, renderer, &scene, &snap, &stats, 0, 0, 0, scene.time_sec);
            }
            if (proof) {
                char path[128];
                const char *prefix = route ? route->prefix : indoors ? "doors/room" : "city/proof";
                snprintf(path, sizeof(path), "build/%s_%02u.png", prefix, proof_index++);
                REQUIRE(za_renderer_save_png(renderer, path) == ZA_OK);
            } else {
                REQUIRE(za_renderer_readback_rgba8(renderer, frame, NULL, NULL) == ZA_OK);
                REQUIRE(fwrite(frame, 1, size, stream) == size);
            }
        }
    }
    if (audio_ticks) fprintf(stderr,"[mix] %u ticks at 60 Hz, mean %.3f ms per tick\n",
                             audio_ticks,mix_time/audio_ticks);
    result = 0;
finish:
    if (stream && fclose(stream)) result = 1;
    if (effects && fclose(effects)) result = 1;
    za_audio_destroy(mixer);
    free(frame);
    za_ui_destroy(ui);
    za_renderer_destroy(renderer);
    za_arena_destroy(&upload);
    za_arena_destroy(&arena);
    return result;
}
