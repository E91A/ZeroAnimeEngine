#ifndef ZA_GPU_SCENE_H
#define ZA_GPU_SCENE_H

#include "za_gpu12.h"
#include "za_scene.h"
#include "za_vertex_pack.h"

typedef struct za_gpu_tex {
    ID3D12Resource *texture;
    ID3D12Heap *backing;
    UINT blank_tiles;
    u32 flags;
    char stem[64];
    bool solid_white;
} za_gpu_tex;

typedef struct za_gpu_submesh {
    u32 index_offset;
    u32 index_count;
    u32 mat_type;
    u32 required_outfit;
    u32 tex_idx;
    za_vec4 tint;
} za_gpu_submesh;

typedef struct za_gpu_mesh {
    D3D12_VERTEX_BUFFER_VIEW vertices;
    D3D12_INDEX_BUFFER_VIEW indices;
    D3D12_GPU_VIRTUAL_ADDRESS attributes;
    u32 offsets[3];
    u32 submesh_count;
    za_gpu_submesh *submeshes;
} za_gpu_mesh;

typedef struct za_gpu_rig {
    za_gpu_mesh mesh;
    u32 palette_size; /* Include every clamped index fetched by the skin shader. */
    za_aabb influence[ZA_MAX_BONES + 1]; /* Last slot holds unweighted vertices. */
    za_vec4         hair_color;
    za_vec4         skin_color;
    za_vec4         cloth_color;
    za_vec4         trim_color;
    za_vec4         eye_color;
    za_vec4         shoe_color;
    f32             height;
    f32             head_y;
    u32             hair_style;
    u32             eye_variant;
} za_gpu_rig;

typedef struct za_gpu_scene {
    za_gpu_tex *textures;
    za_gpu_mesh *meshes;
    za_gpu_rig *rigs;
    za_vec4 *tints;
    u32 tex_count, mesh_count, rig_count;
    u32 cloud_idx, street_light_idx, room_light_idx;
    ID3D12Resource *white, *geometry;
} za_gpu_scene;

za_vertex_pack *za_pack_scenery(const za_scene *scene);
void za_free_packs(za_vertex_pack *packs, u32 count);
za_result za_gpu_scene_load(za_gpu_scene *gpu, za_gpu12 *g, za_scene *scene,
                             ID3D12PipelineState *linear, ID3D12PipelineState *srgb, za_vertex_pack *packs);
void za_gpu_scene_release(za_gpu_scene *gpu);
bool za_sparse_material(za_gpu12 *g, za_gpu_tex *tex, const D3D12_RESOURCE_DESC *desc, const u8 *pixels);
bool za_font_atlas(za_gpu12 *g, ID3D12Resource **out, const u8 *pixels, UINT w, UINT h);
za_aabb za_gpu_rig_bounds(const za_gpu_rig *rig, const za_char_runtime *ch);

#endif
