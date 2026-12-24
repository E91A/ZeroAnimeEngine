#ifndef ZA_PSO_CACHE_H
#define ZA_PSO_CACHE_H

#include "za_shaders.h"

typedef struct za_pso_cache {
    ID3D12Device1 *device;
    ID3D12PipelineLibrary *library;
    ID3DBlob *backing;
    wchar_t path[512];
    u64 key;
    volatile LONG hits;
} za_pso_cache;

void za_pso_open(za_pso_cache *cache, za_gpu12 *g, u64 key, bool dxr);
bool za_pso_graphics(za_pso_cache *cache, za_gpu12 *g, UINT id,
                     const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, ID3D12PipelineState **out);
bool za_pso_compute(za_pso_cache *cache, za_gpu12 *g, UINT id,
                    const D3D12_COMPUTE_PIPELINE_STATE_DESC *desc, ID3D12PipelineState **out);
void za_pso_close(za_pso_cache *cache, const za_shader_set *complete);

#endif
