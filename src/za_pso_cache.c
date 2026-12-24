#include "za_pso_cache.h"
#include "za_shader_cache.h"
#include <stdio.h>
#include <stdlib.h>

void za_pso_open(za_pso_cache *cache, za_gpu12 *g, u64 key, bool dxr) {
    D3D12_FEATURE_DATA_SHADER_CACHE support = { 0 };
    if (FAILED(ID3D12Device_CheckFeatureSupport(g->dev, D3D12_FEATURE_SHADER_CACHE, &support, sizeof(support))) ||
        !(support.SupportFlags & D3D12_SHADER_CACHE_SUPPORT_LIBRARY)) return;
    wchar_t leaf[80];
    swprintf(leaf, ZA_ARRAY_LEN(leaf), L"driver-%04x-%04x-%ls.psolib", g->vendor_id, g->device_id,
             dxr ? L"dxr" : L"compute");
    if (!za_cache_path(cache->path, ZA_ARRAY_LEN(cache->path), leaf) ||
        FAILED(ID3D12Device_QueryInterface(g->dev, &IID_ID3D12Device1, (void **)&cache->device))) return;
    cache->key = key;
    cache->backing = za_cache_read(cache->path, key);
    /* The library retains references into its input buffer. D3D also
       checks compatibility with the current adapter and driver here. */
    if (cache->backing) {
        ID3D12Device1_CreatePipelineLibrary(cache->device, ID3D10Blob_GetBufferPointer(cache->backing),
            ID3D10Blob_GetBufferSize(cache->backing), &IID_ID3D12PipelineLibrary, (void **)&cache->library);
    }
}

static const wchar_t *slot(wchar_t *name, UINT id) {
    swprintf(name, 16, L"p%u", id);
    return name;
}

/* Graphics, compute and DXIL kernels occupy disjoint names. Every worker
   loads a different name. The driver validates the entire PSO descriptor. */
bool za_pso_graphics(za_pso_cache *cache, za_gpu12 *g, UINT id,
                     const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, ID3D12PipelineState **out) {
    wchar_t name[16];
    if (cache->library && SUCCEEDED(ID3D12PipelineLibrary_LoadGraphicsPipeline(cache->library,
            slot(name, id), desc, &IID_ID3D12PipelineState, (void **)out))) {
        InterlockedIncrement(&cache->hits);
        return true;
    }
    return ZA_DX(ID3D12Device_CreateGraphicsPipelineState(g->dev, desc, &IID_ID3D12PipelineState, (void **)out));
}

bool za_pso_compute(za_pso_cache *cache, za_gpu12 *g, UINT id,
                    const D3D12_COMPUTE_PIPELINE_STATE_DESC *desc, ID3D12PipelineState **out) {
    wchar_t name[16];
    if (cache->library && SUCCEEDED(ID3D12PipelineLibrary_LoadComputePipeline(cache->library,
            slot(name, PIPE_COUNT + id), desc, &IID_ID3D12PipelineState, (void **)out))) {
        InterlockedIncrement(&cache->hits);
        return true;
    }
    return ZA_DX(ID3D12Device_CreateComputePipelineState(g->dev, desc, &IID_ID3D12PipelineState, (void **)out));
}

static bool save_library(za_pso_cache *cache, const za_shader_set *set, UINT count) {
    if (FAILED(ID3D12Device1_CreatePipelineLibrary(cache->device, NULL, 0, &IID_ID3D12PipelineLibrary,
                                                  (void **)&cache->library))) return false;
    for (UINT i = 0; i < count; ++i) {
        wchar_t name[16];
        ID3D12PipelineState *pso = i < PIPE_COUNT ? set->graphics[i] :
            i < PIPE_COUNT + ZA_CS_COUNT ? set->compute[i - PIPE_COUNT] : set->dxr[i - PIPE_COUNT - ZA_CS_COUNT];
        if (FAILED(ID3D12PipelineLibrary_StorePipeline(cache->library, slot(name, i), pso))) return false;
    }
    SIZE_T size = ID3D12PipelineLibrary_GetSerializedSize(cache->library);
    if (!size || size > ZA_CACHE_LIMIT) return false;
    void *bytes = malloc(size);
    bool ok = bytes && SUCCEEDED(ID3D12PipelineLibrary_Serialize(cache->library, bytes, size)) &&
              za_cache_write(cache->path, cache->key, bytes, size);
    free(bytes);
    return ok;
}

void za_pso_close(za_pso_cache *cache, const za_shader_set *complete) {
    ZA_RELEASE(cache->library);
    ZA_RELEASE(cache->backing);
    if (cache->device && complete && complete->rays_ready) {
        UINT count = PIPE_COUNT + ZA_CS_COUNT + (complete->dxr[0] ? 2 : 0);
        /* Rebuild as one transaction on a miss. Names in a loaded library
           cannot be replaced individually. Never cache a partial reload. */
        const char *status = (UINT)cache->hits == count ? "hit" :
                             save_library(cache, complete, count) ? "saved" : "uncached";
        za_log("[pipelines] reused=%ld total=%u cache=%s\n", cache->hits, count, status);
    }
    ZA_RELEASE(cache->library);
    ZA_RELEASE(cache->device);
}
