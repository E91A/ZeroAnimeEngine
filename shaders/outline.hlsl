#include "common.hlsli"

struct VSOut {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 ink_color : COLOR0;
    float  alpha     : TEXCOORD1;
};

float3 za_char_ink(uint part, float3 base_col, float dusk) {
    float3 c = ZA_INK_PLUM;
    float3 capped = min(base_col * 0.24, float3(0.06, 0.06, 0.08));
    if (part == ZA_PART_FACE || part == ZA_PART_SKIN) {
        c = lerp(ZA_INK_MAHOGANY, float3(0.16, 0.05, 0.05), dusk * 0.35);
    } else if (part == ZA_PART_HAIR) {
        c = lerp(ZA_INK_PLUM, capped, 0.55);
    } else if (part == ZA_PART_CLOTH_MAIN || part == ZA_PART_CLOTH_TRIM || part == ZA_PART_CLOTH_BOTTOM) {
        c = lerp(ZA_INK_SLATE_NAVY, capped, 0.45);
    } else if (part == ZA_PART_SHOE) {
        c = lerp(ZA_INK_UMBER, capped, 0.45);
    }
    return c;
}

float za_char_weight(uint part) {
    if (part == ZA_PART_EYE || part == ZA_PART_BROW_LASH || part == ZA_PART_MOUTH) return 0.0;
    if (part == ZA_PART_FACE) return 0.56;
    if (part == ZA_PART_SKIN) return 0.50;
    if (part == ZA_PART_HAIR) return 0.72;
    if (part == ZA_PART_ACCESSORY) return 0.35;
    return 0.85;
}

VSOut vs_static(StaticVSIn v) {
    VSOut o;
    float ow = (float)v.meta.y * (1.0 / 255.0);
    float3 sm = v.smooth_normal.xyz;
    float sm_len = dot(sm, sm);
    float3 n_local = (sm_len > 1e-4) ? sm * rsqrt(sm_len) : v.normal;

    float4 wp = mul(u_model, float4(v.pos, 1.0));
    float3 wn = normalize(mul((float3x3)u_model, n_local));
    float dist = length(u_cam_pos.xyz - wp.xyz);
    float thick = clamp(dist * 0.0014, 0.004, 0.024) * ow * u_extra.y;
    wp.xyz += wn * thick;

    o.world_pos = wp.xyz;
    o.pos = mul(u_view_proj, wp);
    float3 base_col = za_srgb_to_linear(v.color.rgb) * u_tint.rgb;
    o.ink_color = lerp(base_col * 0.32, ZA_INK_PLUM, 0.42);
    o.alpha = ow * (1.0 - smoothstep(26.0, 58.0, dist));
    return o;
}

VSOut vs_skinned(RigVSIn v) {
    VSOut o;
    uint part = v.meta.x;
    float ow = (float)v.meta.y * (1.0 / 255.0) * za_char_weight(part);
    float3x4 skin = za_skin_transform(v.bones, v.weights);
    float3 sp = mul(skin, float4(v.pos, 1.0));
    float3 sm = v.smooth_normal.xyz;
    float sm_len = dot(sm, sm);
    float3 n_local = (sm_len > 1e-4) ? sm * rsqrt(sm_len) : v.normal;
    float3 sn = za_skin_dir(skin, n_local);

    float4 wp = mul(u_model, float4(sp, 1.0));
    float3 wn = normalize(mul((float3x3)u_model, sn));
    float dist = length(u_cam_pos.xyz - wp.xyz);
    float thick = clamp(dist * 0.00145, 0.0024, 0.015) * ow * u_extra.y;
    wp.xyz += wn * thick;

    float3 base_col = za_srgb_to_linear(v.color.rgb);
    o.world_pos = wp.xyz;
    o.pos = mul(u_view_proj, wp);
    o.ink_color = za_char_ink(part, base_col, u_sky_zenith.w);
    o.alpha = (ow > 0.001) ? (1.0 - smoothstep(22.0, 42.0, dist)) : 0.0;
    return o;
}

float4 ps_outline(VSOut i) : SV_TARGET0 {
    if (i.alpha <= 0.01) discard;
    float3 v = normalize(u_cam_pos.xyz - i.world_pos);
    float3 col = za_apply_fog(i.ink_color, i.world_pos, -v);
    return float4(col, 1.0);
}
