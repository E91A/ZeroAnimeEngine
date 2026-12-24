#include <stdio.h>
#include <string.h>

#include "za_types.h"
#include "za_arena.h"
#include "za_math.h"
#include "za_asset.h"
#include "za_platform.h"
#include "za_scene.h"
#include "za_renderer.h"
#include "za_anim.h"
#include "za_audio.h"
#include "za_game.h"
#include "za_ui.h"
#include "za_mcp.h"
#include "za_benchmark.h"
#include "za_visits.h"

#define ZA_MAIN_ARENA_BYTES (128u * 1024u * 1024u)

static void set_cwd_exe_parent_if_needed(const char *scene_path) {
    if (za_file_exists(scene_path)) return;
    char dir[260];
    if (!za_path_resolve_exe_dir(dir, sizeof(dir))) return;
    for (int up = 0; up < 3; ++up) {
        char probe[520];
        snprintf(probe, sizeof(probe), "%s/%s", dir, scene_path);
        if (za_file_exists(probe)) {
            za_path_set_cwd(dir);
            return;
        }
        size_t len = strlen(dir);
        while (len > 0 && dir[len - 1] != '\\' && dir[len - 1] != '/') --len;
        if (len > 0) dir[len - 1] = '\0';
    }
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--bake-shaders")) return za_renderer_bake_shaders() ? 0 : 1;
    u64 t_boot = za_time_now();

    za_config cfg;
    za_config_default(&cfg);
    za_config_parse_args(&cfg, argc, argv);
    set_cwd_exe_parent_if_needed(cfg.scene_path);

    const za_visit *visit = NULL;
    if (cfg.visit_route) {
        for (u32 i=0; i<ZA_ARRAY_LEN(za_visits); ++i)
            if (!strcmp(cfg.arrival,za_visits[i].name)) visit = za_visits+i;
        if (!visit) {
            za_log("[za] --visit-route expects --arrival bakery|house|palace|observatory|bridge\n");
            return 1;
        }
        if (cfg.max_frames > visit->ticks) {
            za_log("[za] --visit-route %s runs for at most %u frames\n",visit->name,visit->ticks);
            return 1;
        }
        cfg.directory = visit->directory;
        cfg.start_in_play = !visit->directory;
        if (visit->directory) cfg.arrival[0] = 0;
        if (!cfg.max_frames) cfg.max_frames = visit->ticks;
    }
    if (cfg.interior_route && !cfg.arrival[0]) {
        za_log("[za] --interior-route needs a building approach such as --arrival bakery\n");
        return 1;
    }
    if (cfg.profile_swap && cfg.shot_path[0]) {
        za_log("[profile] use --profile for offscreen screenshot capture\n");
        return 1;
    }
    za_arena arena = { 0 }, upload = { 0 };
    za_platform *plat = NULL;
    za_renderer *renderer = NULL;
    za_audio *audio = NULL;
    za_game *game = NULL;
    za_ui *ui = NULL;
    za_mcp *mcp = NULL;
    int exit_code = 1;

    if (za_arena_init(&arena, ZA_MAIN_ARENA_BYTES) != ZA_OK ||
        za_arena_init(&upload, ZA_MAIN_ARENA_BYTES) != ZA_OK) {
        za_log("[za] arena init failed\n");
        goto shutdown;
    }
    if (za_platform_create(&plat, &cfg, "ZeroAnimeEngine") != ZA_OK) {
        za_log("[za] platform init failed\n");
        goto shutdown;
    }

    i32 win_w = cfg.width, win_h = cfg.height;
    za_platform_size(plat, &win_w, &win_h);
    za_scene scene;
    za_boot_times boot;
    za_result startup = za_renderer_start(&renderer, &arena, &upload, &scene, za_platform_hwnd(plat),
                                           win_w, win_h, &cfg, &boot);
    if (startup != ZA_OK) {
        za_log("[za] renderer/scene startup failed for '%s' (%d)\n", cfg.scene_path, (int)startup);
        goto shutdown;
    }
    za_scene_finish_upload(&scene, &upload);
    u64 t_upload = za_time_now();
    za_anim_init_scene(&scene);

    if (za_is_asterfall(&scene)) za_platform_set_title(plat,"Shiomi | ZeroAnimeEngine");
    za_result sound = za_audio_create(&audio, &arena, cfg.no_sound || cfg.headless);
    za_audio_set_levels(audio,cfg.levels);
    if (sound!=ZA_OK) za_log("[audio] output unavailable (%d)\n", (int)sound);
    if (za_game_create(&game, &arena, &scene, &cfg) != ZA_OK) {
        za_log("[za] game init failed\n");
        goto shutdown;
    }
    if (visit) {
        za_game_set_mood(game,&scene,visit->mood);
        za_log("[visit] route=%s\n",visit->name);
    }
    if (cfg.view_name[0]) {
        u32 index = ZA_INVALID_INDEX;
        for (u32 i = 0; i < scene.asset.header->camera_count; ++i) {
            const za_scene_camera_desc *c = &scene.asset.cameras[i];
            if (strncmp(c->name, cfg.view_name, sizeof(c->name)) == 0) {
                index = i;
                break;
            }
        }
        if (cfg.route || !za_game_set_photo_view(game, &scene, index, !cfg.mood_explicit)) {
            za_log("[za] --view requires a named scene camera and cannot be combined with --route\n");
            goto shutdown;
        }
    }
    if (!cfg.no_hud && za_ui_create(&ui, &arena, renderer) != ZA_OK) {
        za_log("[za] UI init failed\n");
        goto shutdown;
    }
    if (cfg.mcp_port > 0) za_mcp_create(&mcp, &arena, cfg.mcp_port);
    exit_code = 0;

    za_camera_state cam = { 0 };
    cam.fov_deg = 48.0f;
    cam.near_z = 0.1f;
    cam.far_z = 900.0f;
    cam.eye = za_v3(0.0f, 3.0f, 10.0f);
    cam.aim = za_v3(0.0f, 1.4f, 0.0f);

    u64 t_ready = za_time_now();
    f64 boot_ms = za_time_diff_ms(t_boot, t_ready);
    za_log("[za] boot=%.2fms mem=%lluKB arena=%lluKB scene=%u inst %u chars %u meshes %u tex\n",
           boot_ms,
           (unsigned long long)za_process_memory_kb(),
           (unsigned long long)(arena.offset / 1024u),
           scene.inst_count,
           scene.char_count,
           scene.mesh_count,
           scene.tex_count);

    if (cfg.profile) za_log("[startup] device=%.2fms scene=%.2fms shaders_upload=%.2fms upload=%.2fms game_ui=%.2fms rays_cleanup=%.2fms\n",
                             za_time_diff_ms(t_boot, boot.device), za_time_diff_ms(boot.device, boot.scene),
                             za_time_diff_ms(boot.scene, boot.uploaded), za_time_diff_ms(0, boot.transfer_ticks),
                             za_time_diff_ms(t_upload, t_ready),
                             za_time_diff_ms(boot.uploaded, t_upload));
    u64 update = 0, cull = 0, record = 0, overlay = 0, submit = 0;
    u64 t_prev = za_time_now();
    f32 smooth_ms = 8.33f;
    f32 smooth_fps = 120.0f;
    u32 frame_count = 0;
    const u32 warmup = ZA_MIN(cfg.max_frames / 4u, 30u);
    za_route_stats route = { 0 };
    za_pacing pacing = { 0 };
    if (cfg.profile && cfg.max_frames > warmup) {
        pacing.ticks = ZA_PUSH_ARRAY(&arena,u64,cfg.max_frames-warmup);
        pacing.intervals = ZA_PUSH_ARRAY(&arena,u64,cfg.max_frames-warmup);
        if (!pacing.ticks || !pacing.intervals) {
            za_log("[profile] insufficient memory for frame timings\n");
            exit_code = 1;
            goto shutdown;
        }
    }
    u64 bench_start = 0, poll_peak = 0, before_wait_peak = 0;
    u32 dxr_frames = 0, compute_frames = 0;
    u64 mem_kb = za_process_memory_kb();
    u64 mem_sample_time = t_ready;
    const char *photo_message = NULL;
    f32 photo_until = 0;
    za_input input;
    memset(&input, 0, sizeof(input));

    for (;;) {
        if (cfg.benchmark && frame_count == warmup) {
            if (!za_renderer_wait_idle(renderer)) {
                za_log("[bench] GPU warmup failed\n");
                exit_code = 1;
                break;
            }
            if ((cfg.rt_enabled || cfg.profile) &&
                !za_renderer_begin_timing(renderer, cfg.max_frames - warmup, cfg.profile)) {
                za_log("[bench] GPU timestamps unavailable\n");
                exit_code = 1;
                break;
            }
            bench_start = za_time_now();
            pacing.previous_end = bench_start;
        }
        bool profile = cfg.profile && frame_count >= warmup;
        if (profile) {
            u64 elapsed = za_time_now() - pacing.previous_end;
            before_wait_peak = ZA_MAX(before_wait_peak, elapsed);
        }
        za_renderer_wait_display(renderer);
        u64 t_poll = profile ? za_time_now() : 0;
        if (!za_platform_poll(plat, &input)) break;
        u64 t_now = za_time_now();
        if (profile) poll_peak = ZA_MAX(poll_peak, t_now - t_poll);
        f32 raw_dt = (f32)za_time_diff_sec(t_prev, t_now);
        t_prev = t_now;
        f32 dt = cfg.benchmark ? 1.0f / 60.0f : za_clampf(raw_dt, 1.0f / 240.0f, 0.05f);
        if (visit) scene.time_sec = frame_count * dt;
        else scene.time_sec += dt;

        if (input.window_resized) {
            win_w = input.viewport_w;
            win_h = input.viewport_h;
            if (za_renderer_resize(renderer, win_w, win_h) != ZA_OK) {
                za_log("[za] resize failed (%dx%d)\n", win_w, win_h);
                exit_code = 1;
                break;
            }
        }

        za_game_snapshot snap;
        memset(&snap, 0, sizeof(snap));
        if (visit) input = visit->input(frame_count);
        else if (cfg.interior_route) za_interior_route_input(&input, frame_count, cfg.arrival);
        else if (cfg.route) za_route_input(&input, frame_count);
        za_game_update(game, &scene, &cam, &input, dt, audio, &snap);
        if (input.keys_pressed[ZA_KEY_F4]) {
            scene.rt_enabled = !scene.rt_enabled;
            za_log("[za] RT %s\n", scene.rt_enabled ? "ON" : "OFF");
        }
        if (snap.request_reload || input.keys_pressed[ZA_KEY_F5]) {
            u32 ok_count = za_renderer_reload_shaders(renderer);
            za_log("[za] shaders reloaded: %u\n", ok_count);
        }
        if (snap.request_quit) {
            za_platform_request_quit(plat);
            break;
        }
        u64 t_anim = profile ? za_time_now() : 0;
        i32 rw = win_w, rh = win_h;
        za_renderer_size(renderer, &rw, &rh);
        f32 aspect = rh > 0 ? (f32)rw / (f32)rh : (16.0f / 9.0f);
        za_camera_update_matrices(&cam, aspect);
        za_scene_cull(&scene, &cam);
        za_audio_listen(audio, &scene, &cam, snap.step_triggered ? snap.step_speed_norm : 0.f);
        za_anim_update_scene(&scene, dt, snap.talking_npc_idx);

        u64 t_draw = profile ? za_time_now() : 0;
        za_renderer_render(renderer, &scene, &cam, dt);
        u64 t_ui = profile ? za_time_now() : 0;

        za_render_stats stats = { 0 };
        za_renderer_get_stats(renderer, &stats);
        if (cfg.route) za_route_record(&route, &cam, &stats, frame_count >= warmup);
        if (cfg.interior_route || visit) za_record_crossing(&route, &scene);
        if (visit && !za_visit_on_course(visit,frame_count,&scene,snap.mode)) {
            za_log("[visit] missed %s milestone at frame %u\n",visit->name,frame_count);
            exit_code = 1;
            break;
        }
        if ((snap.show_perf || mcp) && za_time_diff_sec(mem_sample_time, t_now) >= 1.0) {
            mem_kb = za_process_memory_kb();
            mem_sample_time = t_now;
        }
        u64 arena_kb = (u64)(arena.offset / 1024u);

        /* Save the pre-UI frame. Submission for readback closes the command
           list, so skip the viewfinder for the shutter frame only. */
        if (snap.mode == ZA_MODE_PHOTO && input.keys_pressed[ZA_KEY_ENTER] && !cfg.benchmark) {
            char path[128];
            snprintf(path, sizeof(path), "build/Photo-%llu.png", (unsigned long long)t_now);
            bool saved = za_renderer_save_png(renderer, path) == ZA_OK;
            za_log("[photo] %s %s\n", saved ? "saved" : "failed to save", path);
            photo_message = saved ? "Photo saved in build/" : "Could not save photo";
            photo_until = scene.time_sec + 2.25f;
        } else if (ui) {
            if (scene.time_sec < photo_until) snap.photo_message = photo_message;
            za_ui_render(ui, renderer, &scene, &snap, &stats, smooth_ms, smooth_fps, mem_kb, scene.time_sec);
        }

        if (mcp) {
            za_mcp_frame_info info;
            info.fps = smooth_fps;
            info.frame_ms = smooth_ms;
            info.draw_calls = stats.draw_calls;
            info.triangles = stats.triangles;
            info.arena_kb = arena_kb;
            info.working_set_kb = mem_kb;
            info.rt_active = stats.rt_active;
            info.dxr_active = stats.dxr_active;
            za_mcp_poll(mcp, &scene, game, &cam, renderer, &snap, &info);
        }

        if (cfg.benchmark && frame_count >= warmup && stats.rt_active) {
            if (stats.dxr_active) ++dxr_frames;
            else ++compute_frames;
        }
        bool last_frame = frame_count + 1u == cfg.max_frames;
        u64 t_submit = profile ? za_time_now() : 0;
        if (cfg.benchmark && !za_renderer_present(renderer, cfg.profile_display)) {
            exit_code = 1;
            break;
        }
        if (cfg.profile && !frame_count && warmup) {
            /* Only in the profiler, before measurement begins. Include the
               first frame's GPU and DXGI work in time-to-play. */
            u64 first = za_time_now();
            if (!za_renderer_wait_idle(renderer)) {
                exit_code = 1;
                break;
            }
            za_log("[first] submit_ms=%.3f complete_ms=%.3f\n",
                   za_time_diff_ms(t_boot, first), za_time_diff_ms(t_boot, za_time_now()));
        }
        if (profile) {
            update += t_anim - t_now;
            cull += t_draw - t_anim;
            record += t_ui - t_draw;
            overlay += t_submit - t_ui;
            u64 submitted = za_time_now();
            submit += submitted - t_submit;
            za_pacing_sample(&pacing,&scene,route.crossed,t_now,t_draw,t_submit,submitted);
        }
        if (cfg.benchmark && last_frame) {
            if (!za_renderer_wait_idle(renderer)) {
                za_log("[bench] GPU completion failed\n");
                exit_code = 1;
                break;
            }
            u32 measured = cfg.max_frames - warmup;
            f64 ms = za_time_diff_ms(bench_start, za_time_now()) / measured;
            if (cfg.route) za_route_report(&route);
            if (cfg.interior_route || visit)
                za_log("[interior] entered=%u exited=%u indoor=%u enclosed=%u\n",
                       route.entered, route.exited, route.indoor, route.enclosed);
            za_log("[bench] %dx%d rt=%s backend=%s warmup=%u frames=%u mean=%.3fms fps=%.1f draws=%u tris=%u working_set=%lluKB arena=%lluKB\n",
                   rw, rh, stats.rt_active ? (cfg.rt_balanced ? "balanced" : "full") : "off",
                   za_rt_backend_name(&stats), warmup, measured, ms, 1000.0 / ms,
                   stats.draw_calls, stats.triangles, (unsigned long long)za_process_memory_kb(),
                   (unsigned long long)arena_kb);
            if (profile) {
                za_pacing_report(&pacing);
                za_log("[cpu] poll_peak=%.4fms before_wait_peak=%.4fms\n",
                       za_time_diff_ms(0, poll_peak), za_time_diff_ms(0, before_wait_peak));
                za_log("[cpu] update=%.5fms anim_cull=%.5fms record_incl_wait=%.5fms ui=%.5fms submit_incl_present=%.5fms\n",
                       za_time_diff_ms(0, update) / measured, za_time_diff_ms(0, cull) / measured,
                       za_time_diff_ms(0, record) / measured, za_time_diff_ms(0, overlay) / measured,
                       za_time_diff_ms(0, submit) / measured);
            }
            if (cfg.rt_enabled || profile) za_renderer_report_timing(renderer);
            if (cfg.rt_enabled && ((cfg.rt_backend == ZA_RT_DXR && dxr_frames != measured) ||
                (cfg.rt_backend == ZA_RT_COMPUTE && compute_frames != measured) ||
                (cfg.rt_backend == ZA_RT_AUTO && dxr_frames != measured && compute_frames != measured))) {
                za_log("[bench] invalid backend for comparison: dxr_frames=%u compute_frames=%u measured=%u\n",
                       dxr_frames, compute_frames, measured);
                exit_code = 1;
            }
        }
        if (cfg.shot_path[0] && last_frame) {
            za_result shot = za_renderer_save_png(renderer, cfg.shot_path);
            if (shot != ZA_OK) {
                za_log("[za] screenshot failed '%s' (%d)\n", cfg.shot_path, (int)shot);
                exit_code = 1;
            } else {
                za_log("[za] shot saved: %s (%dx%d)\n", cfg.shot_path, rw, rh);
            }
        }

        if (!cfg.benchmark && !za_renderer_present(renderer, !cfg.headless && cfg.mcp_port == 0)) {
            za_log("[za] frame submission failed\n");
            exit_code = 1;
            break;
        }

        u64 t_end = za_time_now();
        /* Live FPS must include the display wait and input poll before simulation. */
        f32 frame_ms = !cfg.benchmark && frame_count ? raw_dt * 1000.f :
                       (f32)za_time_diff_ms(t_now, t_end);
        smooth_ms = za_lerp(smooth_ms, frame_ms, 0.12f);
        if (smooth_ms > 0.01f) smooth_fps = 1000.0f / smooth_ms;

        ++frame_count;
        if (cfg.max_frames > 0 && frame_count >= cfg.max_frames) {
            if (!cfg.benchmark) {
                za_log("[za] exiting after %u frames (fps=%.1f ms=%.2f draws=%u tris=%u mem=%lluKB)\n",
                       frame_count, smooth_fps, smooth_ms, stats.draw_calls, stats.triangles,
                       (unsigned long long)za_process_memory_kb());
            }
            break;
        }
    }

shutdown:
    za_mcp_destroy(mcp);
    za_ui_destroy(ui);
    za_audio_destroy(audio);
    za_renderer_destroy(renderer);
    za_platform_destroy(plat);
    za_arena_destroy(&upload);
    za_arena_destroy(&arena);
    return exit_code;
}
