#ifndef ZA_RENDERER_H
#define ZA_RENDERER_H

#include "za_types.h"
#include "za_arena.h"
#include "za_scene.h"

typedef struct za_render_stats {
    u32 draw_calls;
    u32 triangles;
    u32 visible_instances;
    u32 ground_contacts;
    bool rt_active;
    bool dxr_active;
    bool checking_ray_history;
    u32 ray_history_bytes;
    f32 gpu_ms;
} za_render_stats;

ZA_INLINE const char *za_rt_backend_name(const za_render_stats *s) {
    return !s->rt_active ? "off" : s->dxr_active ? "dxr" : "compute";
}

struct za_config;
typedef struct za_boot_times { u64 device, scene, uploaded, transfer_ticks; } za_boot_times;
za_result za_renderer_start(za_renderer **out, za_arena *arena, za_arena *upload, za_scene *scene,
                            void *hwnd, i32 w, i32 h, const struct za_config *cfg, za_boot_times *times);
za_result za_renderer_create(za_renderer **out, za_arena *arena, void *hwnd, i32 w, i32 h, const struct za_config *cfg);
void za_renderer_destroy(za_renderer *r);
za_result za_renderer_resize(za_renderer *r, i32 w, i32 h);
za_result za_renderer_upload_scene(za_renderer *r, za_scene *scene);
/* Packaging only. Compile portable stages without a window or GPU. */
bool za_renderer_bake_shaders(void);
u32 za_renderer_reload_shaders(za_renderer *r);
void za_renderer_render(za_renderer *r, const za_scene *scene, const za_camera_state *cam, f32 dt);
bool za_renderer_present(za_renderer *r, bool vsync);
/* For visible VSync gameplay, call before polling this frame's input. */
void za_renderer_wait_display(za_renderer *r);
bool za_renderer_wait_idle(za_renderer *r);
bool za_renderer_begin_timing(za_renderer *r, u32 frames, bool profile);
void za_renderer_report_timing(za_renderer *r);
void za_renderer_get_stats(const za_renderer *r, za_render_stats *out);
za_result za_renderer_readback_rgba8(za_renderer *r, u8 *dst, i32 *out_w, i32 *out_h);
za_result za_renderer_save_png(za_renderer *r, const char *path);
void za_renderer_size(const za_renderer *r, i32 *out_w, i32 *out_h);

#endif
