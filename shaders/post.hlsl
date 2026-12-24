#include "common.hlsli"

struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut vs_fullscreen(uint vid : SV_VertexID) {
    VSOut o;
    float2 p = float2((vid == 2u) ? 3.0 : -1.0, (vid == 1u) ? -3.0 : 1.0);
    o.pos = float4(p, 0.0, 1.0);
    o.uv = float2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    return o;
}

float4 ps_bloom_extract(VSOut i) : SV_TARGET0 {
    float2 texel = u_extra.zw;
    float3 c = g_scene_hdr.Sample(g_samp_clamp, i.uv + texel * float2(-0.5, -0.5)).rgb
             + g_scene_hdr.Sample(g_samp_clamp, i.uv + texel * float2( 0.5, -0.5)).rgb
             + g_scene_hdr.Sample(g_samp_clamp, i.uv + texel * float2(-0.5,  0.5)).rgb
             + g_scene_hdr.Sample(g_samp_clamp, i.uv + texel * float2( 0.5,  0.5)).rgb;
    c *= 0.25;
    float thresh = u_deep_tint.w;
    float lum = za_luma(c);
    float soft = clamp((lum - thresh + 0.25) * 2.0, 0.0, 1.0);
    float w = max(lum - thresh, 0.0) + soft * soft * 0.08;
    float3 halation = lerp(c, c * float3(1.12, 0.94, 0.84), 0.32 + 0.25 * u_sky_mid.w);
    return float4(halation * (w / max(lum, 1e-4)), 1.0);
}

float4 ps_kawase_down(VSOut i) : SV_TARGET0 {
    float2 t = u_extra.zw * u_extra.y;
    float3 sum = g_bloom_tex.Sample(g_samp_clamp, i.uv).rgb * 4.0;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(-t.x, -t.y)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2( t.x, -t.y)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(-t.x,  t.y)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2( t.x,  t.y)).rgb;
    return float4(sum * (1.0 / 8.0), 1.0);
}

float4 ps_kawase_up(VSOut i) : SV_TARGET0 {
    float2 t = u_extra.zw * u_extra.y;
    float3 sum = 0.0;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(-t.x * 2.0, 0.0)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2( t.x * 2.0, 0.0)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(0.0, -t.y * 2.0)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(0.0,  t.y * 2.0)).rgb;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(-t.x, -t.y)).rgb * 2.0;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2( t.x, -t.y)).rgb * 2.0;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2(-t.x,  t.y)).rgb * 2.0;
    sum += g_bloom_tex.Sample(g_samp_clamp, i.uv + float2( t.x,  t.y)).rgb * 2.0;
    return float4(sum * (1.0 / 12.0), 1.0);
}

float3 za_aces_soft(float3 x) {
    float3 a = x * (x + 0.0245786) - 0.000090537;
    float3 b = x * (0.983729 * x + 0.4329510) + 0.238081;
    return saturate(a / b);
}

// Blend along high-contrast contours before tone mapping. A low contrast
// region keeps its original sample, including the texture grain on the road.
float3 city_edge_resolve(float2 uv, float3 center) {
    float2 px = u_viewport.zw;
    float nw = za_luma(g_scene_hdr.SampleLevel(g_samp_clamp, uv - px * 0.62, 0).rgb);
    float se = za_luma(g_scene_hdr.SampleLevel(g_samp_clamp, uv + px * 0.62, 0).rgb);
    float ne = za_luma(g_scene_hdr.SampleLevel(g_samp_clamp, uv + px * float2(0.62, -0.62), 0).rgb);
    float sw = za_luma(g_scene_hdr.SampleLevel(g_samp_clamp, uv + px * float2(-0.62, 0.62), 0).rgb);
    float lc = za_luma(center);
    float lo = min(lc, min(min(nw, se), min(ne, sw)));
    float hi = max(lc, max(max(nw, se), max(ne, sw)));
    float spread = hi - lo;
    [branch] if (spread < max(0.017, hi * 0.14)) return center;
    float2 tangent = float2(sw + se - nw - ne, nw + sw - ne - se);
    float largest = max(abs(tangent.x), abs(tangent.y));
    float2 along = px * tangent * (0.742 / (largest + 0.086 * hi + 0.0001));
    float3 pair = g_scene_hdr.SampleLevel(g_samp_clamp, uv - along, 0).rgb
                + g_scene_hdr.SampleLevel(g_samp_clamp, uv + along, 0).rgb;
    float amount = smoothstep(hi * 0.14, hi * 0.72, spread) * 0.59;
    return lerp(center, pair * 0.5, amount);
}

float4 ps_composite(VSOut i) : SV_TARGET0 {
    float2 uv = i.uv;
    int2 pixel = int2(i.pos.xy);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;

    float3 scene = g_scene_hdr.Load(int3(pixel, 0)).rgb;
    bool city = (u_scene_flags & ZA_SCENE_ASTERFALL) != 0u;
    [branch] if (city) scene = city_edge_resolve(uv, scene);
    float3 bloom = g_bloom_tex.Sample(g_samp_clamp, uv).rgb;

    float4 nrm_c = g_normal_id.Load(int3(pixel, 0));
    float mat_c = nrm_c.a;
    float dc = za_linearize_depth(g_depth_tex.Load(int3(pixel, 0)));

    bool ink = mat_c > 0.05 && mat_c <= 0.72 && !(mat_c > 0.28 && mat_c < 0.42);
    [branch] if (ink && dc < 92.0) {
        int2 limit = int2(u_viewport.xy) - 1;
        int3 left  = int3(max(pixel - int2(1, 0), 0), 0);
        int3 right = int3(min(pixel + int2(1, 0), limit), 0);
        int3 down  = int3(min(pixel + int2(0, 1), limit), 0);
        int3 up    = int3(max(pixel - int2(0, 1), 0), 0);
        float3 nc = nrm_c.rgb * 2.0 - 1.0;
        float4 nl = g_normal_id.Load(left);
        float4 nr = g_normal_id.Load(right);
        float4 nd = g_normal_id.Load(down);
        float4 nu = g_normal_id.Load(up);
        float dl = za_linearize_depth(g_depth_tex.Load(left));
        float dr = za_linearize_depth(g_depth_tex.Load(right));
        float dd = za_linearize_depth(g_depth_tex.Load(down));
        float du = za_linearize_depth(g_depth_tex.Load(up));

        float d_lap = abs((dl + dr + dd + du) - 4.0 * dc) / max(dc, 1.0);
        float edge_d = smoothstep(0.045, 0.125, d_lap);

        float n_diff = length(nc - (nl.rgb * 2.0 - 1.0))
                     + length(nc - (nr.rgb * 2.0 - 1.0))
                     + length(nc - (nd.rgb * 2.0 - 1.0))
                     + length(nc - (nu.rgb * 2.0 - 1.0));
        float edge_n = smoothstep(0.88, 1.75, n_diff) * step(0.05, min(min(nl.a, nr.a), min(nd.a, nu.a)));

        float edge_w = 1.0;
        if (mat_c > 0.42 && mat_c < 0.56) edge_w = 0.20;
        else if (mat_c > 0.56 && mat_c < 0.70) edge_w = 0.35;

        float dist_fade = 1.0 - smoothstep(22.0, 92.0, dc);
        float ink_strength = city ? lerp(0.46, 0.54, dusk) : lerp(0.58, 0.68, dusk);
        float ink_amt = saturate(max(edge_d, edge_n * 0.80)) * edge_w * dist_fade * ink_strength;

        float3 ink_col = lerp(ZA_INK_SLATE_NAVY, ZA_INK_PLUM, dusk * 0.7 + gold * 0.3);
        ink_col = lerp(ink_col, scene * 0.34, 0.40);
        scene = lerp(scene, ink_col, ink_amt);
    }

    float bloom_int = u_bounce_tint.w;
    float3 halation = bloom * lerp(float3(1.0, 0.96, 0.90), float3(1.0, 0.80, 0.68), gold + dusk * 0.5);
    scene += halation * bloom_int;

    float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float4 far_p = mul(u_inv_view_proj, float4(ndc, 1.0, 1.0));
    float3 rdir = normalize(far_p.xyz / max(far_p.w, 1e-5) - u_cam_pos.xyz);
    float sun_glare = pow(saturate(dot(rdir, normalize(u_sun_dir.xyz))), 7.0);
    scene += u_sun_color.rgb * sun_glare * (0.06 + 0.08 * gold) * smoothstep(-0.08, 0.25, rdir.y);

    float lum = za_luma(scene);
    float3 shadow_grade = lerp(float3(0.96, 0.97, 1.03), float3(1.02, 0.95, 1.04), gold + dusk * 0.5);
    float3 hi_grade = lerp(float3(1.02, 1.00, 0.96), float3(1.05, 0.96, 0.89), gold);
    scene *= lerp(shadow_grade, hi_grade, smoothstep(0.18, 0.75, lum));

    float2 vc = uv - 0.5;
    float vig = 1.0 - dot(vc, vc) * u_fog_color.w * 2.1;
    scene *= saturate(vig);

    if (city) {
        float luma = za_luma(scene);
        scene = max(0.0, lerp(luma.xxx, scene, 1.078));
        scene += float3(0.015, 0.022, 0.051) * (1.0 - smoothstep(0.0, 0.23, luma));
    }
    scene = za_aces_soft(scene * (city ? 1.143 : 1.04));
    scene = za_linear_to_srgb(scene);
    return float4(scene, 1.0);
}
