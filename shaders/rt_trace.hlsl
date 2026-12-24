#include "common.hlsli"

bool za_sun_cell(float3 origin, float3 direction, out uint index) {
    index = 0;
    if (u_sun_grid.z == 0.0 || direction.y < 0.1 || any(abs(origin) > 1024.0)) return false;
    float2 pos = (origin.xz - origin.y * (direction.xz / direction.y) - u_sun_grid.xy) * u_sun_grid.z;
    if (any(pos < 0) || any(pos >= 256.0)) return false;
    uint2 cell = (uint2)pos;
    index = (uint)u_sun_grid.w + cell.y * 256u + cell.x;
    return true;
}

#ifdef ZA_DXR
StructuredBuffer<uint2> g_sun_cells : register(t11);

RaytracingAccelerationStructure g_world : register(t9);
cbuffer cbGeometry : register(b4) { uint u_opaque_count; };
#else
StructuredBuffer<uint> g_sun_lists : register(t11);
StructuredBuffer<BvhNode> g_bvh_nodes : register(t9);
RWStructuredBuffer<uint3> u_history : register(u3);
cbuffer cbReuse : register(b4) { uint u_reuse; };

/* Each grid has a disjoint range, with one writer per element. Store the
   original R32 depth and all four R16F guide channels, without hashing.
   The raw output textures survive between frames and denoising still runs. */
bool za_reuse(uint2 pixel, uint2 size, float depth, float4 guide, bool indirect) {
    [branch] if (!u_reuse) return false;
    uint2 shadow = za_ray_size(false);
    uint index = pixel.y * size.x + pixel.x + (indirect ? shadow.x * shadow.y : 0);
    uint4 packed = f32tof16(guide);
    uint3 key = uint3(asuint(depth), packed.x | (packed.y << 16), packed.z | (packed.w << 16));
    // The wave normal in reflection rays depends on time even at fixed depth.
    bool water = indirect && guide.a > 0.28 && guide.a < 0.42;
    [branch] if (u_reuse == 2 && !water) {
        if (all(u_history[index] == key)) return true;
    }
    u_history[index] = key;
    return false;
}
#endif
#ifdef ZA_DXR
struct DxrHit {
    float3 e1;
    uint color_pack;
    float3 e2;
    float emissive;
};
StructuredBuffer<DxrHit> g_bvh_tris : register(t10);
#else
StructuredBuffer<BvhTri> g_bvh_tris : register(t10);
#endif

RWTexture2D<float>  u_out_shadow : register(u0);
RWTexture2D<float4> u_out_gi_ao  : register(u1);
RWTexture2D<float4> u_out_refl   : register(u2);

#ifdef ZA_DXR
// Foliage is the only non-opaque geometry. Its transmission is applied
// once, regardless of how many leaf triangles a shadow ray intersects.
float za_bvh_shadow_ray(float3 orig, float3 dir, float t_max) {
    uint cell;
    float opaque_limit = t_max;
    [branch] if (za_sun_cell(orig, dir, cell) && orig.y > -128.0) {
        // Keep the full ray path for origins outside the encoded range.
        uint2 codes = g_sun_cells[cell];
        float4 bounds = float4(codes.x & 65535u, codes.x >> 16, codes.y & 65535u, codes.y >> 16)
                      * (1.0 / 256.0) - 128.0;
        if (orig.y > bounds.x) return 1.0;
        if (orig.y + t_max * dir.y > bounds.x) {
            if (orig.y < bounds.y) return 0.0;
            if (orig.y > bounds.z && orig.y < bounds.w) return 0.42;
        }
        // Bound the inline traversal by the highest possible blocker.
        t_max = min(t_max, (bounds.x - orig.y) / dir.y + 0.01);
        opaque_limit = orig.y > bounds.z ? 0.0 : min(t_max, (bounds.z - orig.y) / dir.y + 0.01);
    }
    RayDesc ray = { orig, 1e-3, dir, t_max };
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(g_world, RAY_FLAG_NONE, 0xff, ray);
    if (!q.Proceed()) return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : 1.0;

    // The first leaf settles transmission. Only a solid can override it.
    // Traversal order is unspecified, so retest from the original TMin.
    q.Abort();
    if (opaque_limit == 0.0 || !u_opaque_count) return 0.42;
    ray.TMax = opaque_limit;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH |
             RAY_FLAG_CULL_NON_OPAQUE> solid;
    solid.TraceRayInline(g_world, RAY_FLAG_NONE, 0xff, ray);
    solid.Proceed();
    return solid.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : 0.42;
}

uint za_bvh_closest_ray(float3 orig, float3 dir, float t_max, out float distance) {
    RayDesc ray = { orig, 1e-3, dir, t_max };
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_FORCE_OPAQUE> q;
    q.TraceRayInline(g_world, RAY_FLAG_NONE, 0xff, ray);
    q.Proceed();
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        distance = q.CommittedRayT();
        return q.CommittedPrimitiveIndex() + (q.CommittedGeometryIndex() ? u_opaque_count : 0u);
    }
    distance = t_max;
    return 0xffffffffu;
}
#else
float3 za_safe_inv_dir(float3 d) {
    float3 ad = abs(d);
    float3 s = float3(d.x >= 0.0 ? 1.0 : -1.0, d.y >= 0.0 ? 1.0 : -1.0, d.z >= 0.0 ? 1.0 : -1.0);
    return rcp(max(ad, 1e-6) * s);
}

bool za_ray_aabb(float3 orig, float3 inv_d, BvhNode node, float t_max) {
    float3 t0 = (node.bmin - orig) * inv_d;
    float3 t1 = (node.bmax - orig) * inv_d;
    float3 mn = min(t0, t1);
    float3 mx = max(t0, t1);
    float near_t = max(max(mn.x, mn.y), max(mn.z, 0.0));
    float far_t = min(min(mx.x, mx.y), min(mx.z, t_max));
    return near_t <= far_t;
}

float za_ray_tri(float3 orig, float3 dir, BvhTri tri, float t_max) {
    float3 p = cross(dir, tri.e2);
    float3 s = orig - tri.v0;
    float3 q = cross(s, tri.e1);
    float det = dot(tri.e1, p);
    float inv_det = rcp(det);
    float u = dot(s, p) * inv_det;
    float v = dot(dir, q) * inv_det;
    float t = dot(tri.e2, q) * inv_det;
    bool inside = abs(det) >= 1e-7 && u >= 0.0 && v >= 0.0 && u + v <= 1.0;
    return inside && t > 1e-3 && t < t_max ? t : t_max;
}

/* Preorder escape links advance monotonically. Each node is tested once,
   with no per-thread stack or iteration budget that can drop intersections.
   shadow is constant at each call site so FXC eliminates the unused path. */
uint za_trace(float3 orig, float3 dir, float t_max, bool shadow, out float distance, out float transmission) {
    uint count, stride;
    g_bvh_nodes.GetDimensions(count, stride);
    float3 inv_d = za_safe_inv_dir(dir);
    uint closest = 0xFFFFFFFFu;
    distance = t_max;
    transmission = 1.0;

    [loop]
    for (uint idx = 0u; idx < count;) {
        BvhNode node = g_bvh_nodes[idx++];
        bool hit = za_ray_aabb(orig, inv_d, node, distance);
        if (!hit && node.tri_count == 0u) idx = node.offset;
        if (!hit || node.tri_count == 0u) continue;

        [loop]
        for (uint i = 0u; i < node.tri_count; ++i) {
            uint ti = node.offset + i;
            BvhTri tri = g_bvh_tris[ti];
            float t = za_ray_tri(orig, dir, tri, distance);
            if (t < distance) {
                if (shadow) {
                    if (tri.mat_type != ZA_MAT_FOLIAGE) {
                        transmission = 0.0;
                        return ti;
                    }
                    transmission = 0.42;
                } else {
                    distance = t;
                    closest = ti;
                }
            }
        }
    }
    return closest;
}

float za_bvh_shadow_ray(float3 orig, float3 dir, float t_max) {
    uint cell;
    [branch] if (za_sun_cell(orig, dir, cell)) {
        uint range = g_sun_lists[cell];
        [branch] if (range != 0xffffffffu) {
            float visibility = 1.0;
            uint first = range >> 8;
            uint end = first + (range & 255u);
            [loop] for (uint j = first; j < end; ++j) {
                uint pair = g_sun_lists[j >> 1];
                uint id = (pair >> ((j & 1u) * 16u)) & 65535u;
                BvhTri tri = g_bvh_tris[id];
                [branch] if (za_ray_tri(orig, dir, tri, t_max) < t_max) {
                    // At grazing edges a rounded triangle hit can fall outside
                    // its leaf. Match the original traversal's slab test.
                    BvhNode leaf = g_bvh_nodes[g_sun_lists[id]];
                    if (!za_ray_aabb(orig, za_safe_inv_dir(dir), leaf, t_max)) continue;
                    if (tri.mat_type != ZA_MAT_FOLIAGE) return 0.0;
                    visibility = 0.42;
                }
            }
            return visibility;
        }
    }
    float distance, transmission;
    za_trace(orig, dir, t_max, true, distance, transmission);
    return transmission;
}

uint za_bvh_closest_ray(float3 orig, float3 dir, float t_max, out float distance) {
    float transmission;
    return za_trace(orig, dir, t_max, false, distance, transmission);
}

#endif

float3 za_reconstruct_world(float2 uv, float depth) {
    float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float4 wp = mul(u_inv_view_proj, float4(ndc, depth, 1.0));
    return wp.xyz / max(wp.w, 1e-5);
}

float3 za_cosine_hemisphere(float3 n, float u1, float u2) {
    float r = sqrt(u1);
    float phi = 6.2831853 * u2;
    float x = r * cos(phi);
    float y = r * sin(phi);
    float z = sqrt(max(1.0 - u1, 0.0));
    float3 up = abs(n.y) < 0.99 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
    float3 t = normalize(cross(up, n));
    float3 b = cross(n, t);
    return normalize(t * x + b * y + n * z);
}

float za_ign(float2 p) {
    return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715))));
}

float3 za_shade_hit(uint index, float3 hit_p, float3 ray_dir) {
#ifdef ZA_DXR
    DxrHit tri = g_bvh_tris[index];
    bool emitting = tri.emissive > 0.05;
#else
    BvhTri tri = g_bvh_tris[index];
    bool emitting = tri.mat_type == ZA_MAT_EMISSIVE || tri.emissive > 0.05;
#endif
    float3 n = normalize(cross(tri.e1, tri.e2));
    if (dot(n, ray_dir) > 0.0) n = -n;
    float3 l = normalize(u_sun_dir.xyz);
    float3 alb = za_unpack_rgba8_lin(tri.color_pack);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;

    if (emitting) {
        return max(alb, ZA_DUSK_LAMP) * max(tri.emissive, 1.35) * lerp(0.65, 1.55, saturate(gold * 0.5 + dusk));
    }
    float ndl = smoothstep(-0.12, 0.22, dot(n, l));
    float3 lit_c = u_sun_color.rgb * 1.05 + u_ambient_tint.rgb * 0.16;
    float3 sh_c = u_shadow_tint.rgb + u_ambient_tint.rgb * (n.y * 0.5 + 0.5) * 0.22;
    float3 c = alb * lerp(sh_c, lit_c, ndl);
    return za_apply_fog(c, hit_p, ray_dir);
}

[numthreads(8, 8, 1)]
void cs_rt_shadow(uint3 tid : SV_DispatchThreadID) {
    uint2 size = za_ray_size(false);
    if (any(tid.xy >= size)) return;
    float2 uv = (float2(tid.xy) + 0.5) * rcp(float2(size));
    int2 fp = za_guide_pixel(uv);
    float depth = g_depth_tex.Load(int3(fp, 0));
    float4 nrm_id = g_normal_id.Load(int3(fp, 0));
#ifndef ZA_DXR
    [branch] if (za_reuse(tid.xy, size, depth, nrm_id, false)) return;
#endif
    float mat_code = nrm_id.a;
    if (depth >= 0.9999 || mat_code < 0.05 || abs(mat_code - ZA_MATCODE_ROOM) < .015) {
        u_out_shadow[tid.xy] = 1.0;
        return;
    }

    float3 wp = za_reconstruct_world(uv, depth);
    float3 n = normalize(nrm_id.rgb * 2.0 - 1.0);
    float3 l = normalize(u_sun_dir.xyz);

    // Keep foliage and opaque traversal separate. Merging their origins
    // changes shadow edges on the 1080p Shader Model 5 path.
    if (mat_code > 0.42 && mat_code < 0.56) {
        float transm = za_bvh_shadow_ray(wp + n * 0.08 + l * 0.08, l, 42.0);
        u_out_shadow[tid.xy] = lerp(0.58, 1.0, transm);
        return;
    }

    if (mat_code < 0.72 && dot(n, l) <= -0.05) {
        u_out_shadow[tid.xy] = 0.0;
        return;
    }

    float cam_dist = length(wp - u_cam_pos.xyz);
    if (cam_dist > 110.0) {
        u_out_shadow[tid.xy] = 1.0;
        return;
    }
    float bias = (mat_code > 0.72) ? 0.065 : (0.024 + cam_dist * 0.0007);
    u_out_shadow[tid.xy] = za_bvh_shadow_ray(wp + n * bias, l, 54.0);
}

#ifndef ZA_DXR
// Give adjacent lanes similar hemisphere angles so they visit more of the
// same BVH nodes. Sorting the local IGN values once approximates the angle
// order for any tile. All sampling still uses the original pixel coordinates.
uint2 za_gi_pixel(uint2 pixel, uint2 size) {
    uint2 base = pixel & ~15u;
    if (any(base + 16u > size)) return pixel;

    // Sort y*16+x by za_ign(float2(x,y)), then pack four IDs per word,
    // lowest byte first. Each 8x8 group takes a disjoint quarter of the list.
    static const uint order[64] = {
        0x9d940900u, 0xd9d04e45u, 0x3b328a81u, 0x28cf77c6u, 0x6d64bcb3u, 0xa01e15f8u, 0xe55a51a9u, 0xee960b02u,
        0x9fdbd247u, 0x3d348c83u, 0x217970c8u, 0xf166b52au, 0xa217befau, 0x5c536fabu, 0x980d04e7u, 0xddd44940u,
        0xc1368e85u, 0x3f7b72cau, 0x68b72c23u, 0x1910fcf3u, 0x5e55ada4u, 0x9106e9e0u, 0x0f4b429au, 0x38df87d6u,
        0x7d74ccc3u, 0xb9b02e25u, 0x12f56a61u, 0x57fea61bu, 0x08afebe2u, 0x4d449c93u, 0x318980d8u, 0xce76c53au,
        0x7fbbb227u, 0x14f76c63u, 0x5950a81du, 0x0a01ede4u, 0xd1469e95u, 0x4f8b82dau, 0x78c73c33u, 0xbdb42920u,
        0xf9f06e65u, 0x52aaa116u, 0x03e61f5bu, 0x48ef970cu, 0x8d84dcd3u, 0xc9c03e35u, 0x2b227a71u, 0xfbf267b6u,
        0xaca318bfu, 0x05e85d54u, 0x4199900eu, 0xde86d54au, 0x8fcbc237u, 0x2d247c73u, 0xf46960b8u, 0xa51a11fdu,
        0xeae156aeu, 0x5f9b9207u, 0x88d74c43u, 0xcdc43930u, 0xb1267e75u, 0x2f6b62bau, 0xa71c13f6u, 0xece358ffu
    };
    uint2 p = pixel - base;
    uint group = (p.y / 8u) * 2u + p.x / 8u;
    uint lane = group * 64u + (p.y % 8u) * 8u + p.x % 8u;
    uint id = (order[lane / 4u] >> ((lane % 4u) * 8u)) & 255u;
    return base + uint2(id % 16u, id / 16u);
}
#endif

[numthreads(8, 8, 1)]
void cs_rt_gi_refl(uint3 tid : SV_DispatchThreadID) {
    uint2 size = za_ray_size(true);
    tid.xy += u_gi_origin;
#ifndef ZA_DXR
    tid.xy = za_gi_pixel(tid.xy, size);
#endif
    if (any(tid.xy >= size)) return;
    float2 uv = (float2(tid.xy) + 0.5) * rcp(float2(size));
    int2 fp = za_guide_pixel(uv);
    float depth = g_depth_tex.Load(int3(fp, 0));
    float4 nrm_id = g_normal_id.Load(int3(fp, 0));
#ifndef ZA_DXR
    [branch] if (za_reuse(tid.xy, size, depth, nrm_id, true)) return;
#endif
    float mat_code = nrm_id.a;

    if (depth >= 0.9999 || mat_code < 0.05 || abs(mat_code - ZA_MATCODE_ROOM) < .015) {
        u_out_gi_ao[tid.xy] = float4(0.0, 0.0, 0.0, 1.0);
        u_out_refl[tid.xy] = float4(0.0, 0.0, 0.0, 0.0);
        return;
    }

    float3 wp = za_reconstruct_world(uv, depth);
    float3 n = normalize(nrm_id.rgb * 2.0 - 1.0);
    float3 vdir = normalize(wp - u_cam_pos.xyz);
    float cam_dist = length(wp - u_cam_pos.xyz);
    float3 orig = wp + n * (0.032 + cam_dist * 0.0007);

    float3 gi_sum = 0.0;
    float ao_sum = 0.0;
    const uint RAY_COUNT = 2u;
    float base_ang = za_ign(float2(tid.xy));

    [unroll]
    for (uint r = 0u; r < RAY_COUNT; ++r) {
        float u1 = frac(((float)r + 0.35) * 0.5 + base_ang * 0.41);
        float u2 = frac((float)r * 0.5 + base_ang);
        float3 rdir = za_cosine_hemisphere(n, max(u1, 0.04), u2);
        float ht;
        uint htri = za_bvh_closest_ray(orig, rdir, 5.5, ht);
        if (htri != 0xFFFFFFFFu) {
            float ao_t = smoothstep(0.08, 3.6, ht);
            ao_sum += lerp(0.24, 1.0, ao_t);
            float3 hc = za_shade_hit(htri, orig + rdir * ht, rdir);
            float bounce_fade = 1.0 - smoothstep(1.2, 5.5, ht);
            gi_sum += hc * bounce_fade * 0.85;
        } else {
            ao_sum += 1.0;
            gi_sum += za_sky_gradient(rdir) * 0.55;
        }
    }

    float ao = ao_sum * 0.5;
    float3 gi = gi_sum * 0.5;
    if (mat_code > 0.72) ao = lerp(0.68, 1.0, ao);
    u_out_gi_ao[tid.xy] = float4(gi, ao);

    bool want_refl = (mat_code > 0.28 && mat_code < 0.42) || (mat_code > 0.56 && mat_code < 0.70);
    if (want_refl) {
        float3 rn = n;
        if (mat_code > 0.28 && mat_code < 0.42) {
            float t = u_cam_pos.w;
            float w1 = sin(wp.x * 0.35 + wp.z * 0.22 + t * 1.25);
            float w2 = cos(wp.x * 0.18 - wp.z * 0.42 + t * 0.95);
            rn = normalize(float3(w1 * 0.04 + w2 * 0.025, 1.0, w2 * 0.04 - w1 * 0.025));
        }
        float3 rdir = reflect(vdir, rn);
        if (mat_code > 0.28 && mat_code < 0.42) rdir.y = max(rdir.y, 0.02);
        float ht;
        uint htri = za_bvh_closest_ray(wp + rn * 0.06, rdir, 140.0, ht);
        if (htri != 0xFFFFFFFFu) {
            float3 rc = za_shade_hit(htri, wp + rn * 0.06 + rdir * ht, rdir);
            u_out_refl[tid.xy] = float4(rc, 1.0);
        } else {
            float3 sky_r = za_sky_gradient(rdir);
            float sdot = saturate(dot(rdir, normalize(u_sun_dir.xyz)));
            sky_r += u_sun_color.rgb * smoothstep(0.996, 0.9992, sdot) * 1.6;
            u_out_refl[tid.xy] = float4(sky_r, 0.92);
        }
    } else {
        u_out_refl[tid.xy] = float4(0.0, 0.0, 0.0, 0.0);
    }
}
