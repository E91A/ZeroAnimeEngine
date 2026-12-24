#ifndef ZA_ASSET_H
#define ZA_ASSET_H

#include "za_types.h"
#include "za_arena.h"
#include "za_math.h"

#define ZA_MAGIC_MESH  0x314D415Au
#define ZA_MAGIC_RIG   0x3152415Au
#define ZA_MAGIC_ANIM  0x3141415Au
#define ZA_MAGIC_TEX   0x3154415Au
#define ZA_MAGIC_SCENE 0x3153415Au

#define ZA_ASSET_VERSION 1u
#define ZA_MAX_BONES 128u
#define ZA_MAX_ROOMS 1024u /* One byte per door in cbFrame. */

typedef enum za_mat_type {
    ZA_MAT_DEFAULT  = 0,
    ZA_MAT_WALL     = 1,
    ZA_MAT_ROOF     = 2,
    ZA_MAT_ROAD     = 3,
    ZA_MAT_BRICK    = 4,
    ZA_MAT_GLASS    = 5,
    ZA_MAT_EMISSIVE = 6,
    ZA_MAT_FOLIAGE  = 7,
    ZA_MAT_WATER    = 8,
    ZA_MAT_SIGN     = 9,
    ZA_MAT_METAL    = 10,
    ZA_MAT_PROP     = 11,
    ZA_MAT_TERRAIN  = 12,
    ZA_MAT_FACADE   = 13, /* Alpha encodes window lighting. */
    ZA_MAT_ARC      = 14, /* Animated luminous inlays. */
    ZA_MAT_NEON     = 15,
    ZA_MAT_CURTAIN  = 16
} za_mat_type;

typedef enum za_part_id {
    ZA_PART_SKIN         = 0,
    ZA_PART_FACE         = 1,
    ZA_PART_EYE          = 2,
    ZA_PART_BROW_LASH    = 3,
    ZA_PART_MOUTH        = 4,
    ZA_PART_HAIR         = 5,
    ZA_PART_CLOTH_MAIN   = 6,
    ZA_PART_CLOTH_TRIM   = 7,
    ZA_PART_CLOTH_BOTTOM = 8,
    ZA_PART_SHOE         = 9,
    ZA_PART_ACCESSORY    = 10
} za_part_id;

enum {
    ZA_ANIM_FLAG_LOOP     = 1u << 0,
    ZA_ANIM_FLAG_HAS_FACE = 1u << 1
};

enum {
    ZA_TEX_SRGB    = 1u << 0,
    ZA_TEX_CLAMP   = 1u << 1,
    ZA_TEX_CUTOUT  = 1u << 2,
    ZA_TEX_NO_MIPS = 1u << 3
};

enum {
    ZA_INST_CAST_SHADOW = 1u << 0,
    ZA_INST_NO_OUTLINE  = 1u << 1,
    ZA_INST_SWAY        = 1u << 2,
    ZA_INST_WATER       = 1u << 3,
    ZA_INST_SCENERY     = 1u << 4, /* Raster-only distant scenery or small decorations. */
    ZA_INST_RAIL        = 1u << 5,
    ZA_INST_AIRSHIP     = 1u << 6,
    ZA_INST_INTERIOR    = 1u << 7, /* Visible from inside or through an open doorway. */
    ZA_INST_DOORS       = 1u << 8, /* Tangent encodes the slide vector and room index. */
    ZA_INST_LIFT        = 1u << 9, /* Cab-local door travel in the tangent. */
    ZA_INST_FRONTAGE    = 1u << 10 /* Shared X-scaled porch facing +Z or -Z. */
};

static inline bool za_instance_in_bvh(u32 flags) {
    return !(flags & (ZA_INST_WATER | ZA_INST_SCENERY | ZA_INST_RAIL | ZA_INST_AIRSHIP));
}

enum {
    ZA_SCENE_ASTERFALL = 1u << 0,
    ZA_SCENE_ROOMS     = 1u << 1
};

enum {
    ZA_COLLIDER_PLAYER_ONLY = 1u << 0,
    ZA_COLLIDER_RAILING     = 1u << 1,
    ZA_COLLIDER_CAMERA_ONLY = 1u << 2
};

enum {
    ZA_RAMP_UPPER = 1u << 0 /* A stair or a second floor above usable space. */
};

enum {
    ZA_CHAR_PLAYER    = 1u << 0,
    ZA_CHAR_NPC       = 1u << 1,
    ZA_CHAR_POSE_LOCK = 1u << 2,
    ZA_CHAR_RESIDENT  = 1u << 3,
    ZA_CHAR_HOST      = 1u << 4, /* Stationary staff, activated with their room. */
    /* Optional costume sections use the same bits in za_mesh_submesh.flags. */
    ZA_CHAR_OUTFIT    = 0xff00u
};

#pragma pack(push, 1)

typedef struct za_mesh_header {
    u32 magic;
    u32 version;
    u32 vertex_count;
    u32 index_count;
    u32 submesh_count;
    u32 flags;
    f32 aabb_min[3];
    f32 aabb_max[3];
    char level_name[16]; /* Optional lift destination. Was reserved in v1. */
} za_mesh_header;

/* smooth_normal is snorm16x4 (w=0) for lossless crack-free outlines in 48 bytes. */
typedef struct za_mesh_vertex {
    f32 pos[3];
    f32 normal[3];
    i16 smooth_normal[4];
    f32 uv[2];
    u8  color[4];
    u8  mat_type;
    u8  outline_w;
    u8  ao;
    u8  flags;
} za_mesh_vertex;

typedef struct za_mesh_submesh {
    u32  index_offset;
    u32  index_count;
    u32  mat_type;
    u32  flags;
    f32  tint[4];
    char tex_name[32];
} za_mesh_submesh;

typedef struct za_rig_palette {
    za_rgba8 hair_color;
    za_rgba8 skin_color;
    za_rgba8 cloth_color;
    za_rgba8 trim_color;
    za_rgba8 eye_color;
    za_rgba8 shoe_color;
} za_rig_palette;

typedef struct za_rig_header {
    u32 magic;
    u32 version;
    u32 vertex_count;
    u32 index_count;
    u32 bone_count;
    u32 submesh_count;
    f32 garment_half_width;
    f32 height;
    u32 flags;
    f32 aabb_min[3];
    f32 aabb_max[3];
    za_rig_palette palette;
    u32 hair_style;
    u32 face_flags;
    u32 eye_variant;
    u32 reserved[8];
} za_rig_header;

typedef struct za_rig_vertex {
    f32 pos[3];
    f32 normal[3];
    i16 smooth_normal[4];
    f32 uv[2];
    u8  color[4];
    u8  bones[4];
    u8  weights[4];
    u8  part_id;
    u8  outline_w;
    u8  ao;
    u8  flags;
} za_rig_vertex;

typedef struct za_rig_bone {
    char name[32];
    i32  parent;
    f32  bind_pos[3];
    f32  bind_rot[4];
    f32  bind_scale[3];
    u32  flags;
    f32  inv_bind[16];
} za_rig_bone;

typedef struct za_anim_header {
    u32  magic;
    u32  version;
    char name[32];
    f32  fps;
    u32  frame_count;
    u32  bone_count;
    u32  flags;
    u32  reserved[2];
} za_anim_header;

typedef struct za_trs {
    f32 pos[3];
    f32 rot[4];
    f32 scale[3];
} za_trs;

typedef struct za_face_frame {
    f32 blink;
    f32 smile;
    f32 mouth_open;
    f32 blush;
} za_face_frame;

typedef struct za_tex_header {
    u32 magic;
    u32 version;
    u32 width;
    u32 height;
    u32 flags;
    u32 mip_count;
    u32 data_bytes;
    u32 reserved;
} za_tex_header;

typedef struct za_asset_ref {
    char path[64];
} za_asset_ref;

typedef struct za_scene_header {
    u32 magic;
    u32 version;
    u32 mesh_count;
    u32 tex_count;
    u32 rig_count;
    u32 anim_count;
    u32 instance_count;
    u32 char_count;
    u32 collider_count;
    u32 ramp_count;
    u32 camera_count;
    u32 flags;
    f32 sun_dir[3][3];
    f32 spawn_pos[3];
    f32 spawn_yaw;
    f32 water_level;
    u32 mood_default;
    u32 player_char_index;
    u32 room_count; /* Formerly reserved. Zero in older scenes. */
    u32 reserved[3];
} za_scene_header;

typedef struct za_scene_instance_desc {
    f32 model[16];
    u32 mesh_idx;
    u32 tex_override_idx;
    u8  tint[4];
    u32 flags;
} za_scene_instance_desc;

typedef struct za_scene_char_desc {
    char name[32];
    u32  rig_idx;
    u32  idle_anim_idx;
    u32  walk_anim_idx;
    u32  run_anim_idx;
    u32  wave_anim_idx;
    u32  talk_anim_idx;
    f32  pos[3];
    f32  yaw;
    u32  role_flags;
    u32  archetype;
    char dialogue[128];
    /* Formerly reserved. Used by street residents and indoor staff. */
    f32  walk_m, walk_mps;
    u32  hair_rgb, coat_rgb;
} za_scene_char_desc;

typedef struct za_scene_collider {
    f32 min[3];
    f32 max[3];
    u32 flags;
    u32 reserved;
} za_scene_collider;

typedef struct za_scene_ramp {
    f32 min_x, min_z, max_x, max_z;
    f32 y00, y10, y01, y11;
    u32 flags;
    u32 reserved[3];
} za_scene_ramp;

typedef struct za_scene_camera_desc {
    char name[32];
    f32  eye[3];
    f32  aim[3];
    f32  fov_deg;
    u32  mood;
} za_scene_camera_desc;

/* Optional trailer after all cameras. Bounds and entrances are world-space.
   The normal is the outward horizontal unit vector of the front wall. */
enum {
    ZA_ROOM_LIFT = 1u << 0, /* Levels ordered by elevation, followed by one moving cabin. */
    ZA_ROOM_LOOKOUT = 1u << 1, /* Glass on all sides of the upper landing. */
    ZA_ROOM_FRONT_WINDOW = 1u << 2, /* The upper window looks over the entrance. */
    ZA_ROOM_MEZZANINE = 1u << 3, /* A walkable loft shares the ground mesh. */
    ZA_ROOM_TIMBER = 1u << 4 /* Wood underfoot in homes and market shops. */
};
typedef struct za_scene_room {
    char name[32];
    f32  min[3], max[3];
    f32  door[3], half_width, height;
    f32  nx, nz;
    u32  first_instance, instance_count;
    u8   flags, district;
    u16  wall_height_cm; /* Opaque exterior can extend above occupied levels. */
} za_scene_room;

#pragma pack(pop)

_Static_assert(sizeof(za_mesh_header) == 64, "za_mesh_header size");
_Static_assert(sizeof(za_mesh_vertex) == 48, "za_mesh_vertex size");
_Static_assert(sizeof(za_mesh_submesh) == 64, "za_mesh_submesh size");
_Static_assert(sizeof(za_rig_palette) == 24, "za_rig_palette size");
_Static_assert(sizeof(za_rig_header) == 128, "za_rig_header size");
_Static_assert(sizeof(za_rig_vertex) == 56, "za_rig_vertex size");
_Static_assert(sizeof(za_rig_bone) == 144, "za_rig_bone size");
_Static_assert(sizeof(za_anim_header) == 64, "za_anim_header size");
_Static_assert(sizeof(za_trs) == 40, "za_trs size");
_Static_assert(sizeof(za_face_frame) == 16, "za_face_frame size");
_Static_assert(sizeof(za_tex_header) == 32, "za_tex_header size");
_Static_assert(sizeof(za_scene_header) == 128, "za_scene_header size");
_Static_assert(sizeof(za_scene_instance_desc) == 80, "za_scene_instance_desc size");
_Static_assert(sizeof(za_scene_char_desc) == 224, "za_scene_char_desc size");
_Static_assert(sizeof(za_scene_collider) == 32, "za_scene_collider size");
_Static_assert(sizeof(za_scene_ramp) == 48, "za_scene_ramp size");
_Static_assert(sizeof(za_scene_room) == 96, "za_scene_room size");
_Static_assert(sizeof(za_scene_camera_desc) == 64, "za_scene_camera_desc size");

typedef struct za_mesh_data {
    const za_mesh_header  *header;
    const za_mesh_vertex  *vertices;
    const u32             *indices;
    const za_mesh_submesh *submeshes;
    za_aabb                bounds;
    u32                    gpu_id;
} za_mesh_data;

typedef struct za_rig_data {
    const za_rig_header   *header;
    const za_rig_vertex   *vertices;
    const u32             *indices;
    const za_rig_bone     *bones;
    const za_mesh_submesh *submeshes;
    za_aabb                bounds;
    u32                    gpu_id;
} za_rig_data;

typedef struct za_anim_data {
    const za_anim_header *header;
    const char           (*bone_names)[32];
    const za_trs         *frames;
    const za_face_frame  *face_frames;
} za_anim_data;

typedef struct za_tex_data {
    const za_tex_header *header;
    const u8            *pixels;
    u32                  gpu_id;
} za_tex_data;

typedef struct za_scene_asset {
    const za_scene_header        *header;
    const za_asset_ref           *mesh_refs;
    const za_asset_ref           *tex_refs;
    const za_asset_ref           *rig_refs;
    const za_asset_ref           *anim_refs;
    const za_scene_instance_desc *instances;
    const za_scene_char_desc     *chars;
    const za_scene_collider      *colliders;
    const za_scene_ramp          *ramps;
    const za_scene_camera_desc   *cameras;
    const za_scene_room          *rooms;
} za_scene_asset;

za_result za_asset_map_mesh(const char *path, za_mesh_data *out);
void za_asset_unmap_mesh(za_mesh_data *view);
za_result za_asset_load_mesh(za_arena *arena, const char *path, za_mesh_data *out);
za_result za_asset_load_rig(za_arena *arena, const char *path, za_rig_data *out);
za_result za_asset_load_anim(za_arena *arena, const char *path, za_anim_data *out);
/* Views from map_tex must be paired with unmap_tex. Arena textures are independent. */
za_result za_asset_map_tex(const char *path, za_tex_data *out);
void za_asset_unmap_tex(za_tex_data *view);
za_result za_asset_load_tex(za_arena *arena, const char *path, za_tex_data *out);
za_result za_asset_load_scene(za_arena *arena, const char *path, za_scene_asset *out);

#endif
