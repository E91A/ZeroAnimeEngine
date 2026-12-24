#ifndef ZA_BVH_H
#define ZA_BVH_H

#include "za_types.h"
#include "za_arena.h"
#include "za_math.h"

#pragma pack(push, 1)

/* Preorder. For an internal node offset skips the entire subtree on a miss.
   For a leaf (tri_count > 0) it indexes the first triangle. */
typedef struct za_bvh_node {
    f32 bmin[3];
    u32 offset;
    f32 bmax[3];
    u32 tri_count;
} za_bvh_node;

/* Three 16-byte loads. Only shaded hits need to reconstruct the normal. */
typedef struct za_bvh_tri {
    f32 v0[3];
    u32 color_pack;
    f32 e1[3];
    u32 mat_type;
    f32 e2[3];
    f32 emissive;
} za_bvh_tri;

#pragma pack(pop)

_Static_assert(sizeof(za_bvh_node) == 32, "za_bvh_node size");
_Static_assert(sizeof(za_bvh_tri) == 48, "za_bvh_tri size");

typedef struct za_bvh {
    za_bvh_node *nodes;
    za_bvh_tri  *tris;
    u32          node_count;
    u32          tri_count;
    f32          build_ms;
    za_aabb      bounds;
} za_bvh;

struct za_scene;

za_result za_bvh_build_scene(za_arena *arena, const struct za_scene *scene, za_bvh *out);
bool za_bvh_trace_ray(const za_bvh *bvh, za_vec3 orig, za_vec3 dir, f32 t_max, f32 *out_t, u32 *out_tri);

#endif
