#ifndef ZA_BENCHMARK_H
#define ZA_BENCHMARK_H

#include <stdlib.h>
#include <string.h>
#include "za_platform.h"
#include "za_renderer.h"

/* Exercise the normal third-person controls at 60 Hz. A full cycle includes
   walking, sprinting, a jump, strafing and reversing the orbit. */
static inline void za_route_input(za_input *in, u32 frame) {
    u32 t = frame % 600;
    *in = (za_input){ 0 };
    in->keys[ZA_KEY_W] = t < 180 || (t >= 270 && t < 420);
    in->keys[ZA_KEY_D] = t >= 180 && t < 270;
    in->keys[ZA_KEY_A] = t >= 420 && t < 510;
    in->keys[ZA_KEY_S] = t >= 510;
    in->keys[ZA_KEY_SHIFT] = t >= 60 && t < 150;
    in->keys_pressed[ZA_KEY_SPACE] = t == 108;
    in->mouse_right = true;
    in->mouse_dx = t < 150 || t >= 450 ? 1.75f : -1.75f;
    in->mouse_dy = (t / 75) % 2 ? -0.5f : 0.5f;
}

/* Walk from the street into the room, orbit through 180 degrees, walk
   back out and look back at the facade. Collision and the camera boom stay
   active. The longer halls also exercise sprinting through the threshold. */
static inline void za_interior_route_input(za_input *in, u32 frame, const char *entry) {
    u32 t = frame % 300;
    bool hall = !strcmp(entry, "palace") || !strcmp(entry, "chapel") || !strcmp(entry, "station");
    u32 walk = hall ? 200u : !strcmp(entry, "kiosk") ? 92u : 148u;
    *in = (za_input){ 0 };
    in->keys[ZA_KEY_W] = t < walk;
    in->keys[ZA_KEY_SHIFT] = hall && t >= 36 && t < 115;
    in->mouse_right = true;
    if (t >= walk) in->mouse_dx = (frame % 600 < 300 ? -1.f : 1.f) *
        (3.14159265f / (.0045f * (f32)(300u - walk)));
}

typedef struct za_route_stats {
    za_mat4 previous;
    u64 draws, triangles;
    u32 moving, signature;
    u32 indoor, enclosed, entered, exited;
    bool was_inside, crossed;
} za_route_stats;

static inline void za_route_record(za_route_stats *s, const za_camera_state *camera,
                            const za_render_stats *stats, bool measured) {
    if (measured) {
        if (memcmp(&s->previous, &camera->view_proj, sizeof(s->previous))) ++s->moving;
        const u8 *bytes = (const u8 *)&camera->view_proj;
        for (size_t i = 0; i < sizeof(s->previous); ++i)
            s->signature = (s->signature ^ bytes[i]) * 16777619u;
        s->draws += stats->draw_calls;
        s->triangles += stats->triangles;
    }
    s->previous = camera->view_proj;
}

static inline void za_record_crossing(za_route_stats *s, const za_scene *scene) {
    bool inside = scene->player_room != NULL;
    if (inside) ++s->indoor;
    if (scene->indoor_only) ++s->enclosed;
    if (inside && !s->was_inside) ++s->entered;
    if (!inside && s->was_inside) ++s->exited;
    s->crossed = s->was_inside != inside;
    s->was_inside = inside;
}

/* Time simulation through submission, including any waits for a frame slot.
   The final drain still contributes to the throughput mean, but is deliberately
   outside these individual CPU samples. No per-frame logging or fence waits. */
typedef struct za_pacing {
    u64 *ticks, *intervals;
    u64 previous_end, longest_gap, longest_interval, door_interval, enter_interval, exit_interval;
    u32 worst_interval;
    u32 count, near_door, peak_frame;
    u64 doorway_peak, peak, game, recording, submit;
    u64 entering, exiting, threshold_game, room_change, room_game;
    const za_scene_room *previous;
    bool enclosed, inside;
} za_pacing;

static inline void za_pacing_sample(za_pacing *p, const za_scene *s, bool crossed,
                                   u64 start, u64 draw, u64 submit, u64 end) {
    if (!p->ticks) return;
    u64 ticks = end-start;
    u64 game = draw-start;
    /* Submission to submission includes platform polling, intentional
       display pacing and any scheduling gaps outside the game loop. */
    u64 interval = p->previous_end ? end - p->previous_end : ticks;
    if (p->previous_end) p->longest_gap = ZA_MAX(p->longest_gap, start - p->previous_end);
    p->previous_end = end;
    if (p->intervals) p->intervals[p->count] = interval;
    p->ticks[p->count++] = ticks;
    if (interval > p->longest_interval) {
        p->longest_interval = interval;
        p->worst_interval = p->count;
    }
    if (ticks > p->peak) {
        p->peak = ticks;
        p->peak_frame = p->count;
        p->game = game;
        p->recording = submit-draw;
        p->submit = end-submit;
    }
    const za_scene_room *room = s->player_room ? s->player_room : s->near_door;
    if (room && s->door_open[room-s->asset.rooms]) {
        ++p->near_door;
        p->door_interval = ZA_MAX(p->door_interval, interval);
        p->doorway_peak = ZA_MAX(ticks,p->doorway_peak);
    }
    if (crossed) {
        if (s->player_room) p->entering = ZA_MAX(ticks,p->entering);
        else p->exiting = ZA_MAX(ticks,p->exiting);
        if (s->player_room) p->enter_interval = ZA_MAX(p->enter_interval, interval);
        else p->exit_interval = ZA_MAX(p->exit_interval, interval);
        p->threshold_game = ZA_MAX(game,p->threshold_game);
    }
    /* Activation (a door starts opening), camera crossing and occlusion
       need not coincide with a player crossing. Measure those too. */
    const za_scene_room *active = s->eye_room ? s->eye_room : room;
    if (p->count > 1 && (p->previous != active || p->enclosed != s->indoor_only ||
                        p->inside != (s->eye_room != NULL))) {
        p->room_change = ZA_MAX(ticks,p->room_change);
        p->room_game = ZA_MAX(game,p->room_game);
    }
    p->inside = s->eye_room != NULL;
    p->previous = active;
    p->enclosed = s->indoor_only;
}

static inline int za_tick_order(const void *a, const void *b) {
    u64 x = *(const u64 *)a, y = *(const u64 *)b;
    return (x>y)-(x<y);
}

static inline void za_pacing_report(za_pacing *p) {
    if (!p->count) return;
    if (p->intervals) {
        u64 *v = p->intervals;
        u32 n = p->count, over60 = 0, over30 = 0;
        qsort(v, n, sizeof(*v), za_tick_order);
        while (over60 < n && za_time_diff_ms(0, v[n-1-over60]) > 1000./60.) ++over60;
        while (over30 < n && za_time_diff_ms(0, v[n-1-over30]) > 1000./30.) ++over30;
        za_log("[cadence] wall_p50=%.4fms wall_p95=%.4fms wall_p99=%.4fms wall_p999=%.4fms "
               "wall_peak=%.4fms wall_frame=%u over_60=%u over_30=%u gap_peak=%.4fms "
               "wall_door=%.4fms wall_enter=%.4fms wall_exit=%.4fms\n",
               za_time_diff_ms(0, v[(n-1)/2]), za_time_diff_ms(0, v[n-1-n/20]),
               za_time_diff_ms(0, v[n-1-n/100]), za_time_diff_ms(0, v[n-1-n/1000]),
               za_time_diff_ms(0, v[n-1]), p->worst_interval, over60, over30,
               za_time_diff_ms(0, p->longest_gap), za_time_diff_ms(0, p->door_interval),
               za_time_diff_ms(0, p->enter_interval), za_time_diff_ms(0, p->exit_interval));
    }
    qsort(p->ticks,p->count,sizeof(*p->ticks),za_tick_order);
    u32 over = 0;
    while (over < p->count && za_time_diff_ms(0,p->ticks[p->count-1-over]) > 1000./60.) ++over;
    za_log("[pacing] timed=%u p50=%.4fms p95=%.4fms p99=%.4fms peak=%.4fms over_budget=%u "
           "near_door=%u door_peak=%.4fms\n",p->count,
           za_time_diff_ms(0,p->ticks[(p->count-1)/2]),
           za_time_diff_ms(0,p->ticks[p->count-1-p->count/20]),
           za_time_diff_ms(0,p->ticks[p->count-1-p->count/100]),
           za_time_diff_ms(0,p->ticks[p->count-1]),over,p->near_door,za_time_diff_ms(0,p->doorway_peak));
    za_log("[pacing] peak_frame=%u peak_game=%.4fms peak_recording=%.4fms peak_submit=%.4fms "
           "enter=%.4fms exit=%.4fms threshold_game=%.4fms room_change=%.4fms room_game=%.4fms\n",
           p->peak_frame, za_time_diff_ms(0,p->game),za_time_diff_ms(0,p->recording),
           za_time_diff_ms(0,p->submit),za_time_diff_ms(0,p->entering),za_time_diff_ms(0,p->exiting),
           za_time_diff_ms(0,p->threshold_game),za_time_diff_ms(0,p->room_change),za_time_diff_ms(0,p->room_game));
}

static inline void za_route_report(const za_route_stats *s) {
    za_log("[route] moving=%u camera=%08x draws=%llu triangles=%llu\n",
           s->moving, s->signature, s->draws, s->triangles);
}

#endif
