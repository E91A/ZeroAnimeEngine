#include "common.hlsli"

struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut vs_main(uint vid : SV_VertexID) {
    VSOut o;
    float2 p = float2((vid == 2u) ? 3.0 : -1.0, (vid == 1u) ? -3.0 : 1.0);
    o.pos = float4(p, 1.0, 1.0);
    o.uv = float2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    return o;
}

// An azimuth-wrapped cumulus field. The derivative of an angle jumps at
// the seam, so use the explicit level and let the sampler wrap horizontally.
float3 asterfall_sky(float3 dir, float3 sky, float3 sun, float sdot, float t, float gold, float dusk) {
    float elevation = asin(clamp(dir.y, -1.0, 1.0)) * 0.63661977;
    float azimuth = atan2(dir.x, -dir.z) * 0.15915494 + 0.5;
    float2 uv = float2(azimuth + 0.0003 * t, clamp(elevation, 0.006, 0.995));
    float2 warp = float2(za_noise2(uv * float2(434, 141)), za_noise2(uv * float2(675, 160))) - 0.5;
    float4 cumulus = g_albedo.SampleLevel(g_samp_wrap, uv + warp * float2(0.0014, 0.003), 0);
    float flare = pow(saturate(sdot), 9.0);
    float3 lit = lerp(float3(1.71, 1.76, 1.95), float3(1.85, 0.93, 0.46), gold);
    float3 shade = lerp(float3(0.39, 0.63, 1.04), float3(0.54, 0.23, 0.37), gold);
    lit = lerp(lit, float3(0.68, 0.31, 0.56), dusk);
    shade = lerp(shade, float3(0.086, 0.083, 0.279), dusk);
    float3 cloud = lerp(shade, lit, smoothstep(0.16, 0.93, cumulus.g));
    float rim = (1.0 - smoothstep(0.18, 0.83, cumulus.r));
    cloud += sun * (0.32 * flare + 0.24 * rim);
    float cirrus = cumulus.b * (1.0 - smoothstep(0.16, 0.72, dir.y));
    sky = lerp(sky, lit, cirrus * (0.13 - 0.08 * dusk));
    float cover = smoothstep(0.04, 0.85, cumulus.r) * smoothstep(-0.02, 0.20, dir.y);
    sky = lerp(sky, cloud, cover * 0.97);
    float h = max(0.0, dir.y);
    float haze = exp(-12.0 * h) * (0.55 + 0.4 * cumulus.a);
    return lerp(sky, u_fog_color.rgb, haze);
}

float4 ps_main(VSOut i) : SV_TARGET0 {
    float2 ndc = float2(i.uv.x * 2.0 - 1.0, 1.0 - i.uv.y * 2.0);
    float4 far_p = mul(u_inv_view_proj, float4(ndc, 1.0, 1.0));
    float3 dir = normalize(far_p.xyz / max(far_p.w, 1e-5) - u_cam_pos.xyz);

    float3 sun_dir = normalize(u_sun_dir.xyz);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;
    float t = u_cam_pos.w;

    float3 sky = za_sky_gradient(dir);

    float sdot = dot(dir, sun_dir);
    float disc = smoothstep(0.9986, 0.99935, sdot);
    float halo = pow(saturate(sdot), 32.0) * (0.45 + 0.55 * gold) + pow(saturate(sdot), 5.0) * (0.14 + 0.16 * gold);
    float3 sun_col = lerp(ZA_DAY_SUN * 1.45, ZA_GOLD_SUN * 1.55, gold);
    sun_col = lerp(sun_col, ZA_DUSK_SUN * 1.35, dusk);
    float above_horizon = smoothstep(-0.04, 0.04, dir.y);
    sky += sun_col * (disc * 2.2 + halo * 0.85) * above_horizon;

    if (dusk > 0.2) {
        float2 suv = dir.xz / max(dir.y + 0.35, 0.2);
        float2 cell = floor(suv * 48.0);
        float rnd = za_hash21(cell);
        float2 fp = frac(suv * 48.0) - 0.5;
        float star = step(0.992, rnd) * smoothstep(0.24, 0.02, length(fp));
        float twinkle = 0.7 + 0.3 * sin(t * 2.8 + rnd * 40.0);
        sky += float3(0.95, 0.92, 1.0) * star * twinkle * smoothstep(0.18, 0.55, dir.y) * dusk * 0.85;
    }

    [branch] if ((u_scene_flags & ZA_SCENE_ASTERFALL) != 0u) {
        return float4(asterfall_sky(dir, sky, sun_col, sdot, t, gold, dusk), 1.0);
    }

    if (dir.y > 0.015) {
        float inv_y = 1.0 / (dir.y + 0.16);
        float2 cuv_far = dir.xz * inv_y * 0.62 + float2(t * 0.0022, 0.0);
        float base_f = za_fbm(cuv_far * float2(1.1, 0.9) + float2(3.1, 7.4));
        float ridge_f = za_fbm(cuv_far * 2.15 + float2(1.2, -2.5));
        float puff = smoothstep(0.47, 0.68, base_f * 0.72 + ridge_f * 0.36);

        float2 sun_off = normalize(sun_dir.xz + float2(1e-4, 0.0)) * 0.11;
        float lit_s = za_fbm((cuv_far + sun_off) * float2(1.1, 0.9) + float2(3.1, 7.4));
        float shade_step = smoothstep(-0.08, 0.12, base_f - lit_s + dir.y * 0.25);

        float3 c_lit = lerp(float3(1.0, 0.975, 0.94), float3(1.0, 0.79, 0.64), gold);
        c_lit = lerp(c_lit, float3(0.92, 0.56, 0.52), dusk * 0.85);
        float3 c_shade = lerp(float3(0.48, 0.60, 0.82), float3(0.46, 0.34, 0.52), gold);
        c_shade = lerp(c_shade, float3(0.18, 0.15, 0.31), dusk);

        float rim = pow(saturate(dot(dir, sun_dir)), 3.0) * (1.0 - shade_step * 0.45);
        float3 cloud_col = lerp(c_shade, c_lit, shade_step) + sun_col * rim * 0.35;
        float band_mask = smoothstep(0.02, 0.16, dir.y) * smoothstep(0.92, 0.25, dir.y);
        sky = lerp(sky, cloud_col, puff * band_mask * 0.88);

        float2 cuv_mid = dir.xz * (1.0 / (dir.y + 0.09)) * 0.95 + float2(t * 0.0042 + 8.3, 4.1);
        float billow = za_fbm(cuv_mid) * 0.75 + za_fbm(cuv_mid * 2.5 - 3.0) * 0.25;
        float cum_mask = smoothstep(0.55, 0.66, billow) * smoothstep(0.02, 0.10, dir.y) * smoothstep(0.45, 0.16, dir.y);
        float cum_lit = smoothstep(0.54, 0.73, billow + 0.08 * dot(normalize(dir.xz + 1e-4), normalize(sun_dir.xz + 1e-4)));
        float3 cum_col = lerp(c_shade * 0.95, c_lit * 1.06, cum_lit);
        sky = lerp(sky, cum_col, cum_mask * 0.78);
    }

    float az = atan2(dir.x, -dir.z);
    float ridge_far = 0.032 + 0.022 * sin(az * 3.1 + 0.5) + 0.011 * sin(az * 7.4 - 1.2) + 0.006 * sin(az * 15.0);
    float ridge_mask = smoothstep(ridge_far + 0.003, ridge_far - 0.003, dir.y) * smoothstep(-0.02, 0.005, dir.y);
    float3 ridge_col = lerp(float3(0.40, 0.53, 0.72), float3(0.32, 0.24, 0.42), gold);
    ridge_col = lerp(ridge_col, float3(0.11, 0.10, 0.22), dusk);
    sky = lerp(sky, lerp(ridge_col, u_fog_color.rgb, 0.48), ridge_mask * 0.92);

    /* Iconic distant Mt. Fuji slightly left of north (-Z). */
    float fuji_x = az + 0.18;
    float fuji_dist = abs(fuji_x);
    float fuji_cone = 0.165 * exp(-pow(fuji_dist / 0.135, 1.45));
    float fuji_crown = min(fuji_cone, 0.132 - abs(fuji_x) * 0.05);
    float fuji_h = fuji_crown * smoothstep(0.34, 0.06, fuji_dist);
    float fuji_mask = smoothstep(fuji_h + 0.0025, fuji_h - 0.002, dir.y) * smoothstep(-0.005, 0.005, dir.y) * step(dir.z, 0.0);
    if (fuji_mask > 0.001) {
        float slope_lit = smoothstep(-0.04, 0.06, fuji_x * (sun_dir.x >= 0.0 ? 1.0 : -1.0));
        float snow_line = 0.088 + 0.011 * sin(fuji_x * 65.0) + 0.005 * cos(fuji_x * 130.0);
        float is_snow = smoothstep(snow_line - 0.006, snow_line + 0.004, dir.y);
        float3 fuji_rock = lerp(float3(0.28, 0.39, 0.62), float3(0.33, 0.22, 0.39), gold);
        fuji_rock = lerp(fuji_rock, float3(0.11, 0.09, 0.21), dusk);
        float3 fuji_snow = lerp(float3(0.95, 0.96, 1.00), float3(1.00, 0.80, 0.72), gold);
        fuji_snow = lerp(fuji_snow, float3(0.72, 0.56, 0.68), dusk);
        float3 fuji_col = lerp(fuji_rock, fuji_snow, is_snow) * lerp(0.84, 1.12, slope_lit);
        fuji_col = lerp(fuji_col, u_fog_color.rgb, 0.42 * (1.0 - saturate(dir.y * 5.0)) + 0.16);
        sky = lerp(sky, fuji_col, fuji_mask);
    }

    float horizon_mist = exp(-pow(abs(dir.y) / 0.075, 1.4));
    sky = lerp(sky, u_fog_color.rgb, horizon_mist * 0.58);

    float below = smoothstep(0.01, -0.06, dir.y);
    float3 sea_base = lerp(float3(0.066, 0.374, 0.580), float3(0.190, 0.106, 0.259), gold);
    sea_base = lerp(sea_base, float3(0.068, 0.051, 0.164), dusk);
    sky = lerp(sky, sea_base, below);

    return float4(max(sky, 0.0), 1.0);
}
