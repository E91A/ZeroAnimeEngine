#ifndef ZA_SCENE_H
#define ZA_SCENE_H

#include "za_types.h"
#include "za_arena.h"
#include "za_math.h"
#include "za_asset.h"
#include "za_bvh.h"

#define ZA_MAX_INSTANCES 4096u
#define ZA_MAX_CHARS     128u
#define ZA_MAX_CONTACTS  32u
#define ZA_MAX_VISIBLE   4096u

typedef struct za_camera_state {
    za_vec3 eye;
    za_vec3 aim;
    f32     fov_deg;
    f32     near_z;
    f32     far_z;
    za_mat4 view;
    za_mat4 proj;
    za_mat4 view_proj;
    za_frustum frustum;
    bool hide_player;
} za_camera_state;

typedef struct za_char_runtime {
    char         name[32];
    char         dialogue[128];
    u32          rig_idx;
    u32          idle_anim_idx;
    u32          walk_anim_idx;
    u32          run_anim_idx;
    u32          wave_anim_idx;
    u32          talk_anim_idx;
    za_vec3      pos;
    f32          yaw;
    f32          lean;
    f32          speed;
    u32          role_flags;
    u32          archetype;
    u32          active_anim_idx;
    f32          anim_time;
    f32          blink;
    f32          smile;
    f32          mouth_open;
    f32          blush;
    f32          eye_yaw;
    f32          eye_pitch;
    f32          phase_offset;
    f32          route_time;
    u32          hair_rgb, coat_rgb;
    za_mat4      world;
    za_mat4      bone_mats[ZA_MAX_BONES];
    u32          bone_count;
} za_char_runtime;

typedef struct za_collision_grid {
    f32 x, z;
    u32 nx, nz;
    u32 *offset;
    u16 *ids;
} za_collision_grid;

typedef struct za_neighbors {
    const u16 *ids;
    u32 count;
} za_neighbors;

ZA_INLINE f32 za_express_offset(f32 t) {
    return fmodf(11.f*t+130.f,260.f)-130.f;
}

typedef struct za_lift {
    const za_scene_room *room;
    u32 start, target;
    f32 elapsed, duration;
    f32 y, closed;
    bool moving;
} za_lift;

typedef struct za_scene {
    za_scene_asset asset;

    za_mesh_data *meshes;
    u32           mesh_count;
    char         (*level_names)[16]; /* Small labels retained after mesh upload. */
    za_tex_data  *textures;
    u32           tex_count;
    za_rig_data  *rigs;
    u32           rig_count;
    za_anim_data *anims;
    u32           anim_count;

    /* SoA static instance buffers for cache-friendly frustum culling. */
    u32      inst_count;
    za_mat4 *inst_models;
    za_aabb *inst_bounds;
    u32     *inst_mesh_idx;
    u32     *inst_tex_idx;
    u32     *inst_tint;
    u32     *inst_flags;

    u32 *visible_inst;
    u32  visible_inst_count;
    za_collision_grid grid;
    u32 ground_count, exterior_count;
    za_lift lift;
    const za_scene_room *eye_room, *player_room, *near_door;
    bool indoor_only;
    u8 door_open[ZA_MAX_ROOMS];

    za_char_runtime *chars;
    u32              char_count;
    u32              player_idx;
    /* Stable actor IDs, but only animate and submit staff of visible rooms. */
    u32              active_chars[ZA_MAX_CHARS];
    u32              street_count, active_count;
    u16              *hosts; /* one-based actor per ground floor, or zero */

    za_mood mood;
    bool    rt_enabled;
    f32     time_sec;
    bool    voiced;
    f32     speech_level;
    f32     water_level;
    za_vec3 sun_dir[ZA_MOOD_COUNT];
    za_bvh  bvh;
} za_scene;

ZA_INLINE bool za_is_asterfall(const za_scene *s) {
    return s && s->asset.header && (s->asset.header->flags & ZA_SCENE_ASTERFALL) != 0;
}

/* A sealed room can only contain its own host and possibly the player.
   The rest of the city keeps moving with no bone palette or draw cost. */
ZA_INLINE bool za_scene_needs_pose(const za_scene *s, u32 id) {
    if (!s->indoor_only) return true;
    if (id == s->player_idx) return s->player_room == s->eye_room;
    return s->hosts[s->eye_room - s->asset.rooms] == id + 1;
}

/* Upload owns raw geometry and pixels until the renderer has copied them. */
za_result za_scene_load(za_arena *arena, za_arena *upload, za_scene *scene, const char *scene_path);
void za_scene_finish_upload(za_scene *scene, za_arena *upload);
void za_scene_cull(za_scene *scene, const za_camera_state *camera);
za_neighbors za_scene_neighbors(const za_scene *scene, za_vec3 point, f32 reach);
const za_scene_room *za_scene_room_at(const za_scene *scene, za_vec3 p);
const char *za_room_level_name(const za_scene *scene, const za_scene_room *room, u32 level);
bool za_room_in_cabin(const za_scene *s, const za_scene_room *room, za_vec3 point);
u32 za_room_level_at(const za_scene *scene, const za_scene_room *room, f32 y);
f32 za_room_level_y(const za_scene *scene, const za_scene_room *room, u32 level);
f32 za_scene_floor_at(const za_scene *scene, za_vec3 point);
f32 za_scene_sample_ground(const za_scene *scene, f32 x, f32 z, f32 fallback_y);
f32 za_scene_jump_ceiling(const za_scene *scene, za_vec3 feet, f32 radius, f32 height);
za_vec3 za_scene_resolve_collisions(const za_scene *scene, za_vec3 pos, f32 radius, f32 height);
za_vec3 za_scene_sun_dir(const za_scene *scene, za_mood mood);
void za_camera_update_matrices(za_camera_state *cam, f32 aspect);

typedef struct za_renderer za_renderer;
typedef struct za_anim_sys za_anim_sys;
typedef struct za_game     za_game;
typedef struct za_audio    za_audio;
typedef struct za_ui       za_ui;
typedef struct za_mcp      za_mcp;

#endif
