#include "common.hlsli"

struct VSOut {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 world_nrm : TEXCOORD1;
    float2 uv        : TEXCOORD2;
    float4 color     : COLOR0;
    float  ao        : TEXCOORD3;
    float  crown_t   : TEXCOORD4;
};

struct PrepassOut {
    float4 normal_id : SV_TARGET0;
};

VSOut vs_main(StaticVSIn v) {
    VSOut o;
    float4 wp = mul(u_model, float4(v.pos, 1.0));
    float weight = saturate(1.0 - v.uv.y * 0.65);
    wp.xyz = za_wind_sway(v.pos, wp.xyz, weight, u_draw_flags.y | ZA_INST_SWAY);
    o.world_pos = wp.xyz;
    float3 sm = v.smooth_normal.xyz;
    float sm_len = dot(sm, sm);
    float3 sn_loc = (sm_len > 1e-4) ? sm * rsqrt(sm_len) : v.normal;
    float3 sn = normalize(mul((float3x3)u_model, sn_loc));
    float3 gn = normalize(mul((float3x3)u_model, v.normal));
    o.world_nrm = normalize(lerp(gn, sn, 0.65));
    o.pos = mul(u_view_proj, wp);
    o.uv = v.uv;
    o.color = v.color;
    o.ao = (float)v.meta.z * (1.0 / 255.0);
    o.crown_t = saturate((v.pos.y * 0.25) + 0.35 + (o.ao - 0.5) * 0.6);
    return o;
}

// Keep deformation identical while dropping color-only interpolators.
struct PrepassVertex {
    float4 pos : SV_POSITION;
    float3 world_nrm : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

PrepassVertex vs_prepass(StaticVSIn v) {
    VSOut vertex = vs_main(v);
    PrepassVertex result = { vertex.pos, vertex.world_nrm, vertex.uv };
    return result;
}

PrepassOut ps_prepass(PrepassVertex i) {
    if (u_draw_flags.z != 0u) {
        float a = g_albedo.Sample(g_samp_wrap, i.uv).a;
        clip(a - 0.36);
    }
    PrepassOut o;
    o.normal_id = float4(normalize(i.world_nrm) * 0.5 + 0.5, ZA_MATCODE_FOLIAGE);
    return o;
}

[earlydepthstencil]
float4 ps_main(VSOut i) : SV_TARGET0 {
    float3 n = normalize(i.world_nrm);
    float3 v = normalize(u_cam_pos.xyz - i.world_pos);
    float3 l = normalize(u_sun_dir.xyz);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;

    float4 tex = float4(1.0, 1.0, 1.0, 1.0);
    if (u_draw_flags.z != 0u) {
        tex = g_albedo.Sample(g_samp_wrap, i.uv);
        clip(tex.a - 0.36);
    }

    float3 vcol = za_srgb_to_linear(i.color.rgb) * u_tint.rgb * tex.rgb;
    float is_blossom = smoothstep(0.08, 0.26, vcol.r - vcol.g);
    float2 suv = i.pos.xy * u_viewport.zw;
    bool rt_on = u_rt_params.x > 0.5;
    float sh = za_sample_shadow(i.world_pos, n);
    if (rt_on) sh = min(sh, g_rt_shadow.SampleLevel(g_samp_clamp, suv, 0).r);
    float4 rt_ga = rt_on ? g_rt_gi_ao.SampleLevel(g_samp_clamp, suv, 0) : float4(0.0, 0.0, 0.0, 1.0);
    float ndl = dot(n, l) * 0.5 + 0.5;
    float exposure = saturate(ndl * 0.62 + i.crown_t * 0.42) * lerp(0.50, 1.0, sh) * lerp(0.68, 1.0, rt_ga.a);

    bool city = (u_scene_flags & ZA_SCENE_ASTERFALL) != 0u;
    [branch] if (city) {
        // The small-scale canopy pattern is anchored to the model. The same
        // three values carry from the crown onto the wind-blown sprays.
        float2 leaves = (i.world_pos.xz + i.world_pos.y * float2(0.49, 1.07)) * 3.6;
        float clusters = za_noise2(leaves);
        float dapple = za_noise2(leaves*4.2 + 11.63);
        exposure = exposure * 0.81 + clusters * 0.25 + dapple * 0.17 - 0.153;
        is_blossom = smoothstep(0.025, 0.087, i.color.r - i.color.g);
        float canopy = smoothstep(1.4, 6.4, i.world_pos.y);
        exposure += 0.143 * canopy - 0.09;
        vcol *= lerp(0.72, 1.10, smoothstep(0.32, 0.67, dapple + clusters*0.18));
    }

    float3 pal_core = lerp(ZA_FOL_DEEP_DAY, ZA_FOL_DEEP_DUSK, saturate(gold * 0.45 + dusk));
    float3 pal_mid  = lerp(ZA_FOL_MID_DAY,  ZA_FOL_MID_DUSK,  saturate(gold * 0.45 + dusk));
    float3 pal_tip  = lerp(ZA_FOL_TIP_DAY,  float3(0.86, 0.54, 0.36), gold);
    pal_tip = lerp(pal_tip, ZA_FOL_RIM_DUSK * 0.72, dusk);

    float b1 = smoothstep(0.24, 0.36, exposure);
    float b2 = smoothstep(0.66, 0.78, exposure);
    float3 green_ramp = lerp(pal_core, pal_mid, b1);
    green_ramp = lerp(green_ramp, pal_tip, b2);

    float3 bl_core = lerp(float3(0.592, 0.330, 0.459), float3(0.29, 0.17, 0.30), dusk);
    float3 bl_mid  = lerp(float3(0.957, 0.715, 0.774), float3(0.68, 0.41, 0.50), dusk);
    float3 bl_tip  = lerp(float3(1.000, 0.916, 0.932), float3(1.00, 0.74, 0.63), saturate(gold + dusk * 0.7));
    float3 blossom_ramp = lerp(bl_core, bl_mid, b1);
    blossom_ramp = lerp(blossom_ramp, bl_tip, b2);

    float3 ramp = lerp(green_ramp, blossom_ramp, is_blossom);
    float3 col = lerp(vcol * lerp(u_shadow_tint.rgb, u_sun_color.rgb * 1.12, b1 * 0.6 + b2 * 0.4), ramp, 0.42);

    if (city) {
        float3 leaf_shadow = lerp(float3(.025, .139, .131), float3(.46, .157, .244), is_blossom);
        float3 leaf_light = lerp(float3(.59, .87, .114), float3(1.46, .739, .814), is_blossom);
        float3 bands = lerp(leaf_shadow, leaf_light, 0.19*b1 + 0.62*b2);
        col = lerp(col, bands * lerp(u_sun_color.rgb, u_ambient_tint.rgb, .26), .374);
        col *= lerp(1.0, 0.64, dusk);
    }

    float back = pow(saturate(dot(-v, l)), 3.0);
    float fres = pow(1.0 - abs(dot(n, v)), 2.2);
    float3 sss_col = lerp(float3(1.0, 0.92, 0.68), ZA_FOL_RIM_DUSK, saturate(gold * 0.8 + dusk));
    col += sss_col * (back * fres * 0.42 + back * 0.16 * i.crown_t);

    float3 bounce = u_bounce_tint.rgb * saturate(-n.y) * 0.12;
    col += vcol * bounce;

    col = max(col, pal_core * (0.65 + 0.35 * dusk));
    col = za_apply_fog(col, i.world_pos, -v);
    return float4(col, 1.0);
}
