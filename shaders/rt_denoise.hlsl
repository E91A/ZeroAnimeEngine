#include "common.hlsli"

RWTexture2D<float>  u_out_shadow : register(u0);
RWTexture2D<float4> u_out_gi_ao  : register(u1);
RWTexture2D<float4> u_out_refl   : register(u2);

/* A group shares its 8x8 guides plus a one- or two-pixel border. Threads
   outside odd-sized targets still populate the border and reach the barrier. */
groupshared float4 g_guide[144];  // normalized world normal and linear depth
groupshared float  g_material[144];
groupshared float  g_shadow_tile[100];
groupshared float4 g_gi_tile[144];
groupshared float4 g_refl_tile[144];

void za_load_tile(uint2 group, uint lane, uint2 size, bool indirect) {
    int radius = indirect ? 2 : 1;
    int side = 8 + 2 * radius;
    float2 texel = rcp(float2(size));
    [loop]
    for (int k = (int)lane; k < side * side; k += 64) {
        int2 p = int2(group) * 8 + int2(k % side, k / side) - radius;
        // A cropped interior trace writes only its padded actor rectangle.
        // Never sample the inactive part of the transient raw textures.
        p = indirect ? clamp(p, int2(u_gi_origin), int2(u_gi_limit) - 1)
                     : clamp(p, int2(0, 0), int2(size) - 1);
        int2 fp = za_guide_pixel((float2(p) + 0.5) * texel);
        float4 n = g_normal_id.Load(int3(fp, 0));
        float depth = za_linearize_depth(g_depth_tex.Load(int3(fp, 0)));
        g_guide[k] = float4(normalize(n.xyz * 2.0 - 1.0), depth);
        g_material[k] = n.a;
        if (indirect) {
            g_gi_tile[k] = g_rt_gi_ao.Load(int3(p, 0));
            g_refl_tile[k] = g_rt_refl.Load(int3(p, 0));
        } else {
            g_shadow_tile[k] = g_rt_shadow.Load(int3(p, 0));
        }
    }
    GroupMemoryBarrierWithGroupSync();
}

float za_bilateral_weight(int center, int tap, float inv_depth_scale, bool indirect) {
    float4 a = g_guide[center], b = g_guide[tap];
    float wd = exp(-abs(a.w - b.w) * inv_depth_scale);
    float n = saturate(dot(a.xyz, b.xyz));
    float n2 = n * n, n4 = n2 * n2, n8 = n4 * n4;
    float wn = indirect ? n8 : n8 * n4 * n2;
    float delta = abs(g_material[center] - g_material[tap]);
    float wm = indirect ? (delta < 0.14 ? 1.0 : 0.05) : (delta < 0.12 ? 1.0 : 0.02);
    return wd * wn * wm;
}

[numthreads(8, 8, 1)]
void cs_denoise_shadow(uint3 tid : SV_DispatchThreadID, uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    uint2 size = za_ray_size(false);
    za_load_tile(group.xy, lane, size, false);
    if (any(tid.xy >= size)) return;
    int c = ((int)lane / 8 + 1) * 10 + (int)lane % 8 + 1;
    float depth = g_guide[c].w;
    if (depth > 160.0 || g_material[c] < 0.05) {
        u_out_shadow[tid.xy] = 1.0;
        return;
    }

    static const float kw[3] = { 0.25, 0.5, 0.25 };
    float inv_scale = rcp(depth * 0.04 + 0.05);
    float sum = 0.0, weights = 0.0;
    [unroll]
    for (int y = -1; y <= 1; ++y) {
        [unroll]
        for (int x = -1; x <= 1; ++x) {
            int tap = c + 10 * y + x;
            float w = kw[x + 1] * kw[y + 1] * za_bilateral_weight(c, tap, inv_scale, false);
            sum += g_shadow_tile[tap] * w;
            weights += w;
        }
    }
    u_out_shadow[tid.xy] = weights > 1e-4 ? sum / weights : g_shadow_tile[c];
}

[numthreads(8, 8, 1)]
void cs_denoise_gi_refl(uint3 tid : SV_DispatchThreadID, uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    uint2 size = za_ray_size(true);
    tid.xy += u_gi_origin;
    za_load_tile(group.xy + (u_gi_origin >> 3u), lane, size, true);
    if (any(tid.xy >= size)) return;
    int c = ((int)lane / 8 + 2) * 12 + (int)lane % 8 + 2;
    float depth = g_guide[c].w;
    if (depth > 240.0 || g_material[c] < 0.05) {
        u_out_gi_ao[tid.xy] = float4(0.0, 0.0, 0.0, 1.0);
        u_out_refl[tid.xy] = 0.0;
        return;
    }

    static const float kw[5] = { 0.0625, 0.25, 0.375, 0.25, 0.0625 };
    float inv_scale = rcp(depth * 0.05 + 0.08);
    float4 gi = 0.0, refl = 0.0;
    float gi_weights = 0.0, refl_weights = 0.0;
    [unroll]
    for (int y = -2; y <= 2; ++y) {
        [unroll]
        for (int x = -2; x <= 2; ++x) {
            int tap = c + 12 * y + x;
            float w = kw[x + 2] * kw[y + 2] * za_bilateral_weight(c, tap, inv_scale, true);
            gi += g_gi_tile[tap] * w;
            gi_weights += w;
            if (abs(x) <= 1 && abs(y) <= 1) {
                float4 sample_refl = g_refl_tile[tap];
                float rw = sample_refl.a > 0.01 ? w : 0.0;
                refl += sample_refl * rw;
                refl_weights += rw;
            }
        }
    }
    u_out_gi_ao[tid.xy] = gi_weights > 1e-4 ? gi / gi_weights : g_gi_tile[c];
    u_out_refl[tid.xy] = refl_weights > 1e-4 ? refl / refl_weights : g_refl_tile[c];
}
