#define COBJMACROS
#include <stdio.h>
#include "za_shaders.h"
#include "za_renderer.h"
#include "za_jobs.h"
#include "za_pso_cache.h"
#include <delayimp.h>
#include "za_shader_cache.h"
#include "za_platform.h"

typedef struct za_stage_source {
    const char *file;
    const char *entry;
} za_stage_source;

static const za_stage_source vertex_sources[ZA_VS_COUNT] = {
    [ZA_VS_SKY]              = { "sky.hlsl",         "vs_main" },
    [ZA_VS_SHADOW_STATIC]    = { "shadow.hlsl",      "vs_static" },
    [ZA_VS_SHADOW_SKINNED]   = { "shadow.hlsl",      "vs_skinned" },
    [ZA_VS_ENV]              = { "env.hlsl",         "vs_main" },
    [ZA_VS_FOLIAGE]          = { "foliage.hlsl",     "vs_main" },
    [ZA_VS_WATER]            = { "water.hlsl",       "vs_main" },
    [ZA_VS_CHAR]             = { "char.hlsl",        "vs_main" },
    [ZA_VS_PRE_CHAR]         = { "char.hlsl",        "vs_prepass" },
    [ZA_VS_PRE_ENV]          = { "env.hlsl",         "vs_prepass" },
    [ZA_VS_WORLD]            = { "env.hlsl",         "vs_world" },
    [ZA_VS_ROOM]             = { "env.hlsl",         "vs_room" },
    [ZA_VS_PACKED_WORLD]     = { "env.hlsl",         "vs_packed_world" },
    [ZA_VS_PRE_PACKED_WORLD] = { "env.hlsl",         "vs_pre_packed_world" },
    [ZA_VS_PRE_ROOM]         = { "env.hlsl",         "vs_pre_room" },
    [ZA_VS_PRE_WORLD]        = { "env.hlsl",         "vs_pre_world" },
    [ZA_VS_PRE_FOLIAGE]      = { "foliage.hlsl",     "vs_prepass" },
    [ZA_VS_OUTLINE_STATIC]   = { "outline.hlsl",     "vs_static" },
    [ZA_VS_OUTLINE_SKINNED]  = { "outline.hlsl",     "vs_skinned" },
    [ZA_VS_PETALS]           = { "petals.hlsl",      "vs_main" },
    [ZA_VS_UI]               = { "ui.hlsl",          "vs_main" },
    [ZA_VS_POST]             = { "post.hlsl",        "vs_fullscreen" },
};

static const za_stage_source pixel_sources[ZA_PS_COUNT] = {
    [ZA_PS_SKY]              = { "sky.hlsl",         "ps_main" },
    [ZA_PS_SHADOW_CUTOUT]    = { "shadow.hlsl",      "ps_cutout" },
    [ZA_PS_ENV_PREPASS]      = { "env.hlsl",         "ps_prepass" },
    [ZA_PS_ENV]              = { "env.hlsl",         "ps_main" },
    [ZA_PS_WORLD]            = { "env.hlsl",         "ps_world" },
    [ZA_PS_PRE_OPAQUE]       = { "env.hlsl",         "ps_pre_opaque" },
    [ZA_PS_FOLIAGE_PREPASS]  = { "foliage.hlsl",     "ps_prepass" },
    [ZA_PS_FOLIAGE]          = { "foliage.hlsl",     "ps_main" },
    [ZA_PS_WATER]            = { "water.hlsl",       "ps_main" },
    [ZA_PS_CHAR_PREPASS]     = { "char.hlsl",        "ps_prepass" },
    [ZA_PS_CHAR]             = { "char.hlsl",        "ps_main" },
    [ZA_PS_OUTLINE]          = { "outline.hlsl",     "ps_outline" },
    [ZA_PS_PETALS]           = { "petals.hlsl",      "ps_main" },
    [ZA_PS_BLOOM_EXTRACT]    = { "post.hlsl",        "ps_bloom_extract" },
    [ZA_PS_KAWASE_DOWN]      = { "post.hlsl",        "ps_kawase_down" },
    [ZA_PS_KAWASE_UP]        = { "post.hlsl",        "ps_kawase_up" },
    [ZA_PS_UI]               = { "ui.hlsl",          "ps_main" },
    [ZA_PS_MIP]              = { "mip.hlsl",         "ps_mip" },
    [ZA_PS_COMPOSITE]        = { "post.hlsl",        "ps_composite" },
};

static const za_stage_source compute_sources[ZA_CS_COUNT] = {
    [ZA_CS_RT_SHADOW]        = { "rt_trace.hlsl",    "cs_rt_shadow" },
    [ZA_CS_RT_GI_REFL]       = { "rt_trace.hlsl",    "cs_rt_gi_refl" },
    [ZA_CS_DENOISE_SHADOW]   = { "rt_denoise.hlsl",  "cs_denoise_shadow" },
    [ZA_CS_DENOISE_GI_REFL]  = { "rt_denoise.hlsl",  "cs_denoise_gi_refl" },
};

static const D3D12_INPUT_ELEMENT_DESC mesh_inputs[] = {
    { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,  0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TANGENT",  0, DXGI_FORMAT_R16G16B16A16_SNORM, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 1, DXGI_FORMAT_R8G8B8A8_UINT,      0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
};

static const D3D12_INPUT_ELEMENT_DESC rig_inputs[] = {
    { "POSITION",     0, DXGI_FORMAT_R32G32B32_FLOAT,    0,  0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "NORMAL",       0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TANGENT",      0, DXGI_FORMAT_R16G16B16A16_SNORM, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD",     0, DXGI_FORMAT_R32G32_FLOAT,       0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "COLOR",        0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT,      0, 44, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "BLENDWEIGHT",  0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, 48, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD",     1, DXGI_FORMAT_R8G8B8A8_UINT,      0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
};

static void za_resolve_shader_dir(char *out, size_t cap) {
    if (za_file_exists("shaders/common.hlsli")) {
        snprintf(out, cap, "shaders");
        return;
    }
    char exe[260];
    if (za_path_resolve_exe_dir(exe, sizeof(exe))) {
        char probe[300];
        snprintf(probe, sizeof(probe), "%s/shaders/common.hlsli", exe);
        if (za_file_exists(probe)) {
            snprintf(out, cap, "%s/shaders", exe);
            return;
        }
        snprintf(probe, sizeof(probe), "%s/../shaders/common.hlsli", exe);
        if (za_file_exists(probe)) {
            snprintf(out, cap, "%s/../shaders", exe);
            return;
        }
    }
    snprintf(out, cap, "shaders");
}

static const D3D12_INPUT_ELEMENT_DESC ui_inputs[] = {
    { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 8,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 48, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
};

static const D3D12_INPUT_ELEMENT_DESC room_input = {
    "POSITION", 0, DXGI_FORMAT_R16G16B16A16_UINT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
};
enum { INPUT_NONE, INPUT_MESH, INPUT_RIG, INPUT_UI, INPUT_ROOM };
enum { DEPTH = 1, BIAS = 2, TWO_SIDED = 4, FRONT = 8, READ_ONLY = 16, ALPHA = 32,
       POST = 64 | TWO_SIDED, LDR = 128, GAMMA = 256 };

typedef struct pipeline_desc {
    za_vertex_stage vs;
    za_pixel_stage ps;
    UINT input, flags;
} pipeline_desc;

/* Matching shader, layout, depth, blending and output format form one PSO.
   A depth-only draw has no pixel shader unless its texture needs a cutout. */
static const pipeline_desc pipelines[PIPE_COUNT] = {
    [PIPE_SHADOW]           = { ZA_VS_SHADOW_STATIC,     ZA_PS_COUNT,           INPUT_MESH, DEPTH|BIAS },
    [PIPE_SHADOW_CUT]       = { ZA_VS_SHADOW_STATIC,     ZA_PS_SHADOW_CUTOUT,   INPUT_MESH, DEPTH|TWO_SIDED },
    [PIPE_CHAR_SHADOW]      = { ZA_VS_SHADOW_SKINNED,    ZA_PS_COUNT,           INPUT_RIG,  DEPTH|BIAS },
    [PIPE_CHAR_SHADOW_CUT]  = { ZA_VS_SHADOW_SKINNED,    ZA_PS_SHADOW_CUTOUT,   INPUT_RIG,  DEPTH|TWO_SIDED },
    [PIPE_PRE]              = { ZA_VS_PRE_ENV,           ZA_PS_PRE_OPAQUE,      INPUT_MESH, 0 },
    [PIPE_PACKED_WORLD]      = { ZA_VS_PACKED_WORLD,     ZA_PS_WORLD,           INPUT_ROOM, READ_ONLY },
    [PIPE_PRE_PACKED_WORLD]  = { ZA_VS_PRE_PACKED_WORLD, ZA_PS_PRE_OPAQUE,      INPUT_ROOM, 0 },
    [PIPE_PRE_ROOM]         = { ZA_VS_PRE_ROOM,          ZA_PS_PRE_OPAQUE,      INPUT_ROOM, 0 },
    [PIPE_PRE_ROOM_CUT]     = { ZA_VS_PRE_ROOM,          ZA_PS_ENV_PREPASS,     INPUT_ROOM, TWO_SIDED },
    [PIPE_ROOM]             = { ZA_VS_ROOM,              ZA_PS_ENV,             INPUT_ROOM, READ_ONLY },
    [PIPE_ROOM_CUT]         = { ZA_VS_ROOM,              ZA_PS_ENV,             INPUT_ROOM, TWO_SIDED|READ_ONLY },
    [PIPE_PRE_WORLD]        = { ZA_VS_PRE_WORLD,         ZA_PS_PRE_OPAQUE,      INPUT_MESH, 0 },
    [PIPE_PRE_CUT]          = { ZA_VS_PRE_ENV,           ZA_PS_ENV_PREPASS,     INPUT_MESH, TWO_SIDED },
    [PIPE_PRE_LEAVES]       = { ZA_VS_PRE_FOLIAGE,       ZA_PS_FOLIAGE_PREPASS, INPUT_MESH, TWO_SIDED },
    [PIPE_PRE_CHAR]         = { ZA_VS_PRE_CHAR,          ZA_PS_CHAR_PREPASS,    INPUT_RIG,  0 },
    [PIPE_PRE_CHAR_CUT]     = { ZA_VS_PRE_CHAR,          ZA_PS_CHAR_PREPASS,    INPUT_RIG,  TWO_SIDED },
    [PIPE_ENV]              = { ZA_VS_ENV,               ZA_PS_ENV,             INPUT_MESH, READ_ONLY },
    [PIPE_WORLD]            = { ZA_VS_WORLD,             ZA_PS_WORLD,           INPUT_MESH, READ_ONLY },
    [PIPE_ENV_CUT]          = { ZA_VS_ENV,               ZA_PS_ENV,             INPUT_MESH, TWO_SIDED|READ_ONLY },
    [PIPE_LEAVES]           = { ZA_VS_FOLIAGE,           ZA_PS_FOLIAGE,         INPUT_MESH, TWO_SIDED|READ_ONLY },
    [PIPE_WATER]            = { ZA_VS_WATER,             ZA_PS_WATER,           INPUT_MESH, 0 },
    [PIPE_WATER_CUT]        = { ZA_VS_WATER,             ZA_PS_WATER,           INPUT_MESH, TWO_SIDED },
    [PIPE_CHAR]             = { ZA_VS_CHAR,              ZA_PS_CHAR,            INPUT_RIG,  READ_ONLY },
    [PIPE_CHAR_CUT]         = { ZA_VS_CHAR,              ZA_PS_CHAR,            INPUT_RIG,  TWO_SIDED|READ_ONLY },
    [PIPE_OUTLINE]          = { ZA_VS_OUTLINE_STATIC,    ZA_PS_OUTLINE,         INPUT_MESH, FRONT },
    [PIPE_CHAR_OUTLINE]     = { ZA_VS_OUTLINE_SKINNED,   ZA_PS_OUTLINE,         INPUT_RIG,  FRONT },
    [PIPE_SKY]              = { ZA_VS_SKY,               ZA_PS_SKY,             INPUT_NONE, TWO_SIDED|READ_ONLY },
    [PIPE_PETALS]           = { ZA_VS_PETALS,            ZA_PS_PETALS,          INPUT_NONE, TWO_SIDED|READ_ONLY|ALPHA },
    [PIPE_BLOOM]            = { ZA_VS_POST,              ZA_PS_BLOOM_EXTRACT,   INPUT_NONE, POST },
    [PIPE_DOWN]             = { ZA_VS_POST,              ZA_PS_KAWASE_DOWN,     INPUT_NONE, POST },
    [PIPE_UP]               = { ZA_VS_POST,              ZA_PS_KAWASE_UP,       INPUT_NONE, POST },
    [PIPE_COMPOSITE]        = { ZA_VS_POST,              ZA_PS_COMPOSITE,       INPUT_NONE, POST|LDR },
    [PIPE_MIP]              = { ZA_VS_POST,              ZA_PS_MIP,             INPUT_NONE, POST|LDR },
    [PIPE_MIP_SRGB]         = { ZA_VS_POST,              ZA_PS_MIP,             INPUT_NONE, POST|GAMMA },
    [PIPE_UI]               = { ZA_VS_UI,                ZA_PS_UI,              INPUT_UI,   POST|LDR|ALPHA },
};

static D3D12_SHADER_BYTECODE bytecode(ID3DBlob *blob) {
    return (D3D12_SHADER_BYTECODE){ ID3D10Blob_GetBufferPointer(blob), ID3D10Blob_GetBufferSize(blob) };
}

static bool graphics(za_gpu12 *g, za_pso_cache *cache, UINT id, ID3D12PipelineState **out, pipeline_desc spec,
                     ID3DBlob *const *vs, ID3DBlob *const *ps) {
    const UINT f = spec.flags;
    bool post = (f & POST) == POST;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = { 0 };
    d.pRootSignature = g->root;
    d.VS = bytecode(vs[spec.vs]);
    if (spec.ps != ZA_PS_COUNT) d.PS = bytecode(ps[spec.ps]);
    const D3D12_INPUT_LAYOUT_DESC inputs[] = {
        { NULL, 0 }, { mesh_inputs, ZA_ARRAY_LEN(mesh_inputs) },
        { rig_inputs, ZA_ARRAY_LEN(rig_inputs) }, { ui_inputs, ZA_ARRAY_LEN(ui_inputs) },
        { &room_input, 1 }
    };
    d.InputLayout = inputs[spec.input];
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    d.RasterizerState.CullMode = (f & TWO_SIDED) ? D3D12_CULL_MODE_NONE :
                                 (f & FRONT) ? D3D12_CULL_MODE_FRONT : D3D12_CULL_MODE_BACK;
    d.RasterizerState.FrontCounterClockwise = TRUE;
    d.RasterizerState.DepthClipEnable = TRUE;
    if (f & BIAS) {
        d.RasterizerState.DepthBias = 12;
        d.RasterizerState.SlopeScaledDepthBias = 0.8f;
        d.RasterizerState.DepthBiasClamp = 0.004f;
    }
    d.SampleMask = UINT_MAX;
    d.SampleDesc.Count = 1;
    d.DepthStencilState.DepthEnable = !post;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    d.DepthStencilState.DepthWriteMask = post || (f & READ_ONLY) ?
        D3D12_DEPTH_WRITE_MASK_ZERO : D3D12_DEPTH_WRITE_MASK_ALL;
    d.DSVFormat = post ? DXGI_FORMAT_UNKNOWN : DXGI_FORMAT_D32_FLOAT;
    D3D12_RENDER_TARGET_BLEND_DESC *b = &d.BlendState.RenderTarget[0];
    b->RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    b->BlendEnable = (f & ALPHA) != 0;
    b->SrcBlend = D3D12_BLEND_SRC_ALPHA;
    b->SrcBlendAlpha = D3D12_BLEND_ONE;
    b->DestBlend = b->DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    b->BlendOp = b->BlendOpAlpha = D3D12_BLEND_OP_ADD;
    b->LogicOp = D3D12_LOGIC_OP_NOOP;
    if (!(f & DEPTH)) {
        d.NumRenderTargets = 1;
        d.RTVFormats[0] = (f & GAMMA) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : (f & LDR) ? ZA_LDR : ZA_HDR;
    }
    return za_pso_graphics(cache, g, id, &d, out);
}

static ID3DBlob *load_dxil(const char *entry) {
    char dir[260], path[512];
    wchar_t file[512];
    if (!za_path_resolve_exe_dir(dir, sizeof(dir))) return NULL;
    /* Incompatible with the old 48-byte hit layout. A stale build without
       DXC must fall back to compute instead of reading the wrong stride. */
    snprintf(path, sizeof(path), "%s/dxr/%s.v2.dxil", dir, entry);
    ID3DBlob *blob = NULL;
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, file, ZA_ARRAY_LEN(file)) ||
        FAILED(D3DReadFileToBlob(file, &blob))) return NULL;
    return blob;
}

void za_shaders_release(za_shader_set *set) {
    for (UINT i = 0; i < PIPE_COUNT; ++i) ZA_RELEASE(set->graphics[i]);
    for (UINT i = 0; i < ZA_CS_COUNT; ++i) ZA_RELEASE(set->compute[i]);
    for (UINT i = 0; i < 2; ++i) ZA_RELEASE(set->dxr[i]);
    *set = (za_shader_set){ 0 };
}

/* Jobs write individual slots. Publish only after all workers have joined,
   so a bad edit on F5 cannot leave a mixed old/new shader set. */
typedef struct za_shader_build {
    za_gpu12 *gpu;
    const za_mip_job *upload;
    za_shader_set next;
    za_pso_cache cache;
    ID3DBlob *stages[ZA_SHADER_COUNT + 2];
    char dir[260];
    UINT kernels;
} za_shader_build;

enum { FIRST_PS = ZA_VS_COUNT, FIRST_CS = FIRST_PS + ZA_PS_COUNT };

static void read_stage(void *context, u32 index) {
    za_shader_build *b = context;
    /* Start the heavy compute shaders first on a cold build. */
    UINT i = (index + FIRST_CS) % (FIRST_CS + b->kernels);
    if (i >= ZA_SHADER_COUNT) {
        b->stages[i] = load_dxil(i == ZA_SHADER_COUNT ? "cs_rt_shadow" : "cs_rt_gi_refl");
        return;
    }
    za_stage_source s = i < FIRST_PS ? vertex_sources[i] :
                        i < FIRST_CS ? pixel_sources[i - FIRST_PS] : compute_sources[i - FIRST_CS];
    const char *target = i < FIRST_PS ? "vs_5_0" : i < FIRST_CS ? "ps_5_0" : "cs_5_0";
    b->stages[i] = za_compile_hlsl(b->dir, s.file, s.entry, target);
}

bool za_renderer_bake_shaders(void) {
    za_shader_build b = { 0 };
    b.kernels = ZA_CS_COUNT;
    za_resolve_shader_dir(b.dir, sizeof(b.dir));
    za_run_jobs(read_stage, &b, ZA_SHADER_COUNT, 4);
    UINT stages = 0;
    for (UINT i = 0; i < ZA_SHADER_COUNT; ++i) {
        if (b.stages[i]) ++stages;
        ZA_RELEASE(b.stages[i]);
    }
    za_log("[bake] stages=%u\n", stages);
    return stages == ZA_SHADER_COUNT;
}

static void build_graphics(za_shader_build *b, UINT i) {
    if (!graphics(b->gpu, &b->cache, i, b->next.graphics + i, pipelines[i], b->stages, b->stages + FIRST_PS))
        za_log("[gfx] graphics PSO %u failed\n", i);
}

static void build_pipeline(void *context, u32 index) {
    za_shader_build *b = context;
    /* Job zero owns both mip PSOs and the command queue. The rest of the
       pipeline set can compile in parallel with texture and mesh uploads. */
    if (!index) {
        build_graphics(b, PIPE_MIP);
        build_graphics(b, PIPE_MIP_SRGB);
        ID3D12PipelineState *linear = b->next.graphics[PIPE_MIP];
        ID3D12PipelineState *srgb = b->next.graphics[PIPE_MIP_SRGB];
        if (linear && srgb && b->upload) b->upload->run(b->upload->context, linear, srgb);
        return;
    }
    --index;
    if (index < b->kernels) {
        UINT i = b->kernels - 1 - index;
        ID3DBlob *blob = b->stages[FIRST_CS + i];
        if (!blob) return;
        D3D12_COMPUTE_PIPELINE_STATE_DESC d = { 0 };
        d.pRootSignature = b->gpu->root;
        d.CS = bytecode(blob);
        ID3D12PipelineState **out = i < ZA_CS_COUNT ? b->next.compute + i : b->next.dxr + (i - ZA_CS_COUNT);
        za_pso_compute(&b->cache, b->gpu, i, &d, out);
        return;
    }
    UINT i = index - b->kernels;
    if (i != PIPE_MIP && i != PIPE_MIP_SRGB) build_graphics(b, i);
}

u32 za_shaders_load(za_shader_set *set, za_gpu12 *g, bool try_dxr, const za_mip_job *upload) {
    u64 start = za_time_now();
    za_shader_build b = { 0 };
    b.gpu = g;
    b.upload = upload;
    b.kernels = ZA_CS_COUNT + (try_dxr && g->dxr ? 2 : 0);
    za_resolve_shader_dir(b.dir, sizeof(b.dir));
    u32 count = 0;
    za_run_jobs(read_stage, &b, FIRST_CS + b.kernels, 4);
    u64 loaded = za_time_now();
    for (UINT i = 0; i < FIRST_CS; ++i) if (!b.stages[i]) goto finish;
    bool want_dxr = b.kernels > ZA_CS_COUNT;
    if (!b.stages[ZA_SHADER_COUNT] || !b.stages[ZA_SHADER_COUNT + 1]) b.kernels = ZA_CS_COUNT;
    for (UINT i = FIRST_CS; i < ZA_SHADER_COUNT; ++i) {
        if (!b.stages[i]) b.kernels = ZA_CS_COUNT;
    }

    u64 key = za_cache_hash(g->root_key, pipelines, sizeof(pipelines));
    for (UINT i = 0; i < FIRST_CS + b.kernels; ++i) {
        if (!b.stages[i]) continue;
        D3D12_SHADER_BYTECODE code = bytecode(b.stages[i]);
        key = za_cache_hash(key, &code.BytecodeLength, sizeof(code.BytecodeLength));
        key = za_cache_hash(key, code.pShaderBytecode, code.BytecodeLength);
    }
    za_pso_open(&b.cache, g, key, b.kernels > ZA_CS_COUNT);
    za_run_jobs(build_pipeline, &b, 1 + PIPE_COUNT + b.kernels, upload ? 5 : 4);
    for (UINT i = 0; i < PIPE_COUNT; ++i) if (!b.next.graphics[i]) goto finish;
    u32 kernels = 0;
    for (UINT i = 0; i < ZA_CS_COUNT; ++i) kernels += b.next.compute[i] != NULL;
    b.next.rays_ready = kernels == ZA_CS_COUNT;
    if (!b.next.rays_ready && set->rays_ready) goto finish;
    if (want_dxr && (!b.next.dxr[0] || !b.next.dxr[1])) {
        if (set->dxr[0]) goto finish;
        ZA_RELEASE(b.next.dxr[0]);
        ZA_RELEASE(b.next.dxr[1]);
        za_log("[gfx] DXIL unavailable, using compute fallback\n");
    }
    za_shaders_release(set);
    *set = b.next;
    count = FIRST_CS + kernels;
    za_log("[gfx] %u/%u shader stages, %u graphics pipelines, DXR=%d\n",
           count, ZA_SHADER_COUNT, PIPE_COUNT, set->dxr[0] != NULL);
finish:
    za_pso_close(&b.cache, count && (b.kernels == ZA_CS_COUNT || set->dxr[0]) ? set : NULL);
    for (UINT i = 0; i < ZA_ARRAY_LEN(b.stages); ++i) ZA_RELEASE(b.stages[i]);
    if (!count) za_shaders_release(&b.next);
    /* All compiler blobs are gone. Only PSOs survive until the next reload. */
    __FUnloadDelayLoadedDLL2("D3DCOMPILER_47.dll");
    za_log("[pipelines] bytecode_ms=%.3f pipelines_ms=%.3f\n",
           za_time_diff_ms(start, loaded), za_time_diff_ms(loaded, za_time_now()));
    return count;
}
