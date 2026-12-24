#ifndef ZA_PLATFORM_H
#define ZA_PLATFORM_H

#include "za_types.h"
#include "za_arena.h"

typedef enum za_key {
    ZA_KEY_W = 0,
    ZA_KEY_A,
    ZA_KEY_S,
    ZA_KEY_D,
    ZA_KEY_Z,
    ZA_KEY_Q,
    ZA_KEY_UP,
    ZA_KEY_DOWN,
    ZA_KEY_LEFT,
    ZA_KEY_RIGHT,
    ZA_KEY_SHIFT,
    ZA_KEY_SPACE,
    ZA_KEY_E,
    ZA_KEY_C,
    ZA_KEY_TAB,
    ZA_KEY_ESC,
    ZA_KEY_ENTER,
    ZA_KEY_1,
    ZA_KEY_2,
    ZA_KEY_3,
    ZA_KEY_F1,
    ZA_KEY_F2,
    ZA_KEY_F3,
    ZA_KEY_F4,
    ZA_KEY_F5,
    ZA_KEY_V,
    ZA_KEY_R,
    ZA_KEY_F,
    ZA_KEY_M,
    ZA_KEY_COUNT
} za_key;

typedef struct za_input {
    bool keys[ZA_KEY_COUNT];
    bool keys_pressed[ZA_KEY_COUNT];
    /* Preserve input order when typing an address in one frame. */
    char digits[8];
    u8 digit_count;
    f32  mouse_dx;
    f32  mouse_dy;
    f32  wheel_delta;
    i32  mouse_x;
    i32  mouse_y;
    i32  viewport_w, viewport_h;
    bool mouse_left;
    bool mouse_right;
    bool mouse_right_pressed;
    bool mouse_left_pressed;
    bool window_resized;
} za_input;

typedef struct za_config {
    i32  width;
    i32  height;
    u16  mcp_port;
    bool headless;
    bool no_sound;
    za_audio_levels levels;
    bool benchmark, route, interior_route, visit_route;
    bool profile, profile_swap, profile_display;
    bool rt_enabled;
    bool disable_ray_reuse;
    bool rt_balanced;
    za_rt_backend rt_backend;
    bool system_gpu;
    char scene_path[260];
    char shot_path[260];
    char view_name[32];
    char arrival[32];
    bool no_hud;
    u32  max_frames;
    za_mood initial_mood;
    bool mood_explicit;
    bool start_in_play;
    bool directory;
} za_config;

typedef struct za_platform za_platform;

void za_config_default(za_config *cfg);
void za_config_parse_args(za_config *cfg, int argc, char **argv);

za_result za_platform_create(za_platform **out, const za_config *cfg, const char *title);
void za_platform_destroy(za_platform *plat);
bool za_platform_poll(za_platform *plat, za_input *input);
void *za_platform_hwnd(const za_platform *plat);
void za_platform_size(za_platform *plat, i32 *out_w, i32 *out_h);
void za_platform_set_title(za_platform *plat, const char *title);
bool za_platform_is_headless(const za_platform *plat);
void za_platform_request_quit(za_platform *plat);

u64 za_time_now(void);
f64 za_time_diff_sec(u64 start, u64 end);
f64 za_time_diff_ms(u64 start, u64 end);
u64 za_process_memory_kb(void);

const u8 *za_file_map_read(const char *path, size_t *bytes);
void za_file_unmap(const void *base);
za_result za_file_read_all(za_arena *arena, const char *path, u8 **out_data, size_t *out_size);
za_result za_file_write_all(const char *path, const void *data, size_t size);
u64 za_file_mtime(const char *path);
bool za_file_exists(const char *path);
bool za_path_resolve_exe_dir(char *out_buf, size_t cap);
bool za_path_set_cwd(const char *dir);
void za_log(const char *fmt, ...);

#endif
