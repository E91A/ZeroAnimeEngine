#ifndef ZA_SHADERS_H
#define ZA_SHADERS_H

#include "za_gpu12.h"
#include "za_types.h"

typedef enum za_vertex_stage {
    ZA_VS_SKY,
    ZA_VS_SHADOW_STATIC,
    ZA_VS_SHADOW_SKINNED,
    ZA_VS_ENV,
    ZA_VS_FOLIAGE,
    ZA_VS_WATER,
    ZA_VS_CHAR,
    ZA_VS_PRE_CHAR,
    ZA_VS_PRE_ENV,
    ZA_VS_WORLD,
    ZA_VS_PRE_WORLD,
    ZA_VS_ROOM,
    ZA_VS_PRE_ROOM,
    ZA_VS_PACKED_WORLD,
    ZA_VS_PRE_PACKED_WORLD,
    ZA_VS_PRE_FOLIAGE,
    ZA_VS_OUTLINE_STATIC,
    ZA_VS_OUTLINE_SKINNED,
    ZA_VS_PETALS,
    ZA_VS_POST,
    ZA_VS_UI,
    ZA_VS_COUNT
} za_vertex_stage;

typedef enum za_pixel_stage {
    ZA_PS_SKY,
    ZA_PS_SHADOW_CUTOUT,
    ZA_PS_ENV_PREPASS,
    ZA_PS_ENV,
    ZA_PS_WORLD,
    ZA_PS_PRE_OPAQUE,
    ZA_PS_FOLIAGE_PREPASS,
    ZA_PS_FOLIAGE,
    ZA_PS_WATER,
    ZA_PS_CHAR_PREPASS,
    ZA_PS_CHAR,
    ZA_PS_OUTLINE,
    ZA_PS_PETALS,
    ZA_PS_BLOOM_EXTRACT,
    ZA_PS_KAWASE_DOWN,
    ZA_PS_KAWASE_UP,
    ZA_PS_COMPOSITE,
    ZA_PS_UI,
    ZA_PS_MIP,
    ZA_PS_COUNT
} za_pixel_stage;

typedef enum za_compute_stage {
    ZA_CS_RT_SHADOW,
    ZA_CS_RT_GI_REFL,
    ZA_CS_DENOISE_SHADOW,
    ZA_CS_DENOISE_GI_REFL,
    ZA_CS_COUNT
} za_compute_stage;

enum { ZA_SHADER_COUNT = ZA_VS_COUNT + ZA_PS_COUNT + ZA_CS_COUNT };

typedef enum za_pipeline {
    PIPE_SHADOW,
    PIPE_SHADOW_CUT,
    PIPE_CHAR_SHADOW,
    PIPE_CHAR_SHADOW_CUT,
    PIPE_PRE,
    PIPE_PRE_WORLD,
    PIPE_PRE_ROOM,
    PIPE_PRE_ROOM_CUT,
    PIPE_PACKED_WORLD,
    PIPE_PRE_PACKED_WORLD,
    PIPE_PRE_CUT,
    PIPE_PRE_LEAVES,
    PIPE_PRE_CHAR,
    PIPE_PRE_CHAR_CUT,
    PIPE_ENV,
    PIPE_WORLD,
    PIPE_ROOM,
    PIPE_ROOM_CUT,
    PIPE_ENV_CUT,
    PIPE_LEAVES,
    PIPE_WATER,
    PIPE_WATER_CUT,
    PIPE_CHAR,
    PIPE_CHAR_CUT,
    PIPE_OUTLINE,
    PIPE_CHAR_OUTLINE,
    PIPE_SKY,
    PIPE_PETALS,
    PIPE_BLOOM,
    PIPE_DOWN,
    PIPE_UP,
    PIPE_COMPOSITE,
    PIPE_MIP,
    PIPE_MIP_SRGB,
    PIPE_UI,
    PIPE_COUNT
} za_pipeline;

typedef struct za_shader_set {
    ID3D12PipelineState *graphics[PIPE_COUNT];
    ID3D12PipelineState *compute[ZA_CS_COUNT];
    ID3D12PipelineState *dxr[2];
    bool rays_ready;
} za_shader_set;

/* Run the initial scene transfer on the caller as soon as the two mip
   pipelines are ready. Worker threads never record command lists. */
typedef struct za_mip_job {
    void (*run)(void *context, ID3D12PipelineState *linear, ID3D12PipelineState *srgb);
    void *context;
} za_mip_job;

u32 za_shaders_load(za_shader_set *set, za_gpu12 *g, bool try_dxr, const za_mip_job *upload);
void za_shaders_release(za_shader_set *set);

#endif
