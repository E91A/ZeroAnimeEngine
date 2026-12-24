#ifndef ZA_GAME_H
#define ZA_GAME_H

#include "za_scene.h"
#include "za_platform.h"
#include "za_directory.h"

typedef struct za_game_snapshot {
    za_app_mode mode;
    za_mood     mood;
    u32         menu_index;
    const za_directory *directory;
    u32         near_npc_idx;
    u32         talking_npc_idx;
    const char *speaker;
    const char *dialogue_line;
    const char *photo_view;
    const char *photo_message;
    bool        show_perf;
    bool        free_cam;
    bool        request_quit;
    bool        request_reload;
    bool        step_triggered;
    f32         step_speed_norm;
} za_game_snapshot;

za_result za_game_create(za_game **out, za_arena *arena, za_scene *scene, const za_config *cfg);
void za_game_update(za_game *g, za_scene *scene, za_camera_state *cam,
                    const za_input *in, f32 dt, za_audio *audio,
                    za_game_snapshot *out_snap);
void za_game_set_mode(za_game *g, za_app_mode mode);
void za_game_set_mood(za_game *g, za_scene *scene, za_mood mood);
void za_game_teleport(za_game *g, za_scene *scene, za_vec3 pos, f32 yaw);
bool za_game_set_photo_view(za_game *g, za_scene *scene, u32 index, bool use_view_mood);
void za_game_set_camera_override(za_game *g, bool enable, za_vec3 eye, za_vec3 aim, f32 fov_deg);
void za_game_inject_input(za_game *g, f32 fwd, f32 right, bool run, bool interact,
                          f32 yaw_delta, f32 dur);

#endif
