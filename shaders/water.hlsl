#include "common.hlsli"

struct VSOut {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 world_nrm : TEXCOORD1;
    float2 uv        : TEXCOORD2;
    float4 color     : COLOR0;
};

VSOut vs_main(StaticVSIn v) {
    VSOut o;
    float4 wp = mul(u_model, float4(v.pos, 1.0));
    float t = u_cam_pos.w;
    wp.y += sin(wp.x * 0.22 + t * 1.1) * 0.045 + cos(wp.z * 0.19 - t * 0.9) * 0.035;
    o.world_pos = wp.xyz;
    o.world_nrm = normalize(mul((float3x3)u_model, v.normal));
    o.pos = mul(u_view_proj, wp);
    o.uv = v.uv;
    o.color = v.color;
    return o;
}

float4 ps_main(VSOut i) : SV_TARGET0 {
    float t = u_cam_pos.w;
    float gold = u_sky_mid.w;
    float dusk = u_sky_zenith.w;
    float3 sun_dir = normalize(u_sun_dir.xyz);
    float3 v = normalize(u_cam_pos.xyz - i.world_pos);
    float2 p = i.world_pos.xz;

    float w1 = sin(p.x * 0.35 + p.y * 0.22 + t * 1.25);
    float w2 = cos(p.x * 0.18 - p.y * 0.42 + t * 0.95);
    float3 n = normalize(float3((w1 * 0.055 + w2 * 0.035), 1.0, (w2 * 0.055 - w1 * 0.035)));

    float dist = length(u_cam_pos.xyz - i.world_pos);
    float far_t = smoothstep(8.0, 140.0, dist);
    float fres = pow(1.0 - saturate(dot(n, v)), 3.2);

    float3 deep_c = lerp(float3(0.021, 0.198, 0.389), float3(0.038, 0.040, 0.142), gold);
    deep_c = lerp(deep_c, float3(0.013, 0.017, 0.082), dusk);

    float3 mid_c = lerp(float3(0.066, 0.374, 0.580), float3(0.190, 0.106, 0.259), gold);
    mid_c = lerp(mid_c, float3(0.068, 0.051, 0.164), dusk);

    float3 crest_c = lerp(float3(0.774, 0.924, 0.974), float3(1.000, 0.560, 0.280), gold);
    crest_c = lerp(crest_c, float3(1.000, 0.465, 0.198), dusk);

    [branch] if ((u_scene_flags & ZA_SCENE_ASTERFALL) != 0u) {
        float2 flow = p + float2(t * 0.226, t * 0.051);
        float a = za_noise2(flow * float2(1.11, 3.21));
        float b = za_noise2((p - float2(t * 0.19, 0.0)) * float2(3.13, 1.53));
        float2 suv = i.pos.xy * u_viewport.zw;
        float3 water = lerp(float3(0.012, 0.265, 0.339), float3(0.038, 0.383, 0.591),
                            saturate(a * 0.52 + b * 0.29 + far_t * 0.33));
        water = lerp(water, float3(0.023, 0.082, 0.199), gold * 0.54 + dusk * 0.92);
        float3 reflected = za_sky_gradient(reflect(-v, n));
        float visibility = 1.0;
        if (u_rt_params.x > 0.5) {
            float2 distortion = (float2(a, b) - 0.5) * float2(0.017, 0.037) * (1.0 - far_t);
            float4 rt = g_rt_refl.SampleLevel(g_samp_clamp, suv + distortion, 0);
            reflected = lerp(reflected, rt.rgb, saturate(rt.a * 1.14));
            visibility = g_rt_shadow.SampleLevel(g_samp_clamp, suv, 0).r;
        }
        water *= 0.61 + visibility * 0.39;
        float ripple = sin(p.x * 7.41 + p.y * 1.76 + a * 8.0 + b * 1.65 + t * 2.73);
        float rippleLine = smoothstep(0.94, 0.997, ripple) * smoothstep(0.48, 0.83, b);
        float3 glint = lerp(crest_c, float3(0.31, 0.72, 1.34), dusk * 0.85);
        float bank = min(abs(p.y-10.0), abs(p.y-26.0));
        float foam = 1.0 - smoothstep(0.01, 0.047+a*.13, bank);
        water = lerp(water, reflected * float3(0.86, 0.95, 1), 0.18 + fres * 0.54);
        water += glint * (0.32*foam + rippleLine * (0.26+visibility*0.57)) * (1.0 - far_t);
        return float4(za_apply_fog(water, i.world_pos, -v), 1.0);
    }

    float band_n = za_noise2(p * float2(0.18, 0.52) + float2(t * 0.14, -t * 0.07));
    float ripple = sin(p.y * 1.45 + band_n * 4.2 + t * 1.65) * 0.5 + 0.5;
    float mid_band = smoothstep(0.32, 0.39, ripple);

    float3 water = lerp(deep_c, mid_c, saturate(mid_band * 0.72 + far_t * 0.5));
    if (u_rt_params.x > 0.5) {
        float2 suv = i.pos.xy * u_viewport.zw;
        float wsh = g_rt_shadow.SampleLevel(g_samp_clamp, suv, 0).r;
        water *= lerp(0.76, 1.0, wsh);
    }

    float3 refl = reflect(-v, n);
    refl.y = max(refl.y, 0.04);
    float3 sky_r = za_sky_gradient(refl);
    if (u_rt_params.x > 0.5) {
        float2 suv = i.pos.xy * u_viewport.zw;
        float4 rt_r = g_rt_refl.SampleLevel(g_samp_clamp, suv, 0);
        sky_r = lerp(sky_r, rt_r.rgb, rt_r.a * 0.85);
    }
    water = lerp(water, sky_r, lerp(0.24, 0.78, fres));

    float foam_n = za_noise2(p * float2(0.45, 0.85) + float2(-t * 0.22, t * 0.11));
    float foam_band = smoothstep(0.80, 0.86, ripple * 0.65 + foam_n * 0.55) * (1.0 - far_t * 0.65);
    water = lerp(water, crest_c * 1.05, foam_band * 0.65);

    float3 h = normalize(sun_dir + v);
    float ndh = saturate(dot(n, h));
    float glint_cell = za_noise2(p * float2(1.4, 2.2) + float2(t * 0.85, -t * 0.45));
    float glint_cell2 = za_noise2(p * float2(2.6, 3.8) + float2(-t * 1.1, t * 0.65));
    float diamond = smoothstep(0.72, 0.90, glint_cell * glint_cell2 * 1.9);
    float spec_path = pow(ndh, lerp(28.0, 12.0, gold + dusk * 0.5));
    float ribbon = smoothstep(0.18, 0.34, spec_path + diamond * 0.38 * smoothstep(0.05, 0.5, spec_path));
    water += crest_c * (ribbon * (0.95 + 0.55 * gold) + diamond * smoothstep(0.08, 0.4, spec_path) * 1.25);

    water = za_apply_fog(water, i.world_pos, -v);
    return float4(water, 1.0);
}
