#include "common.hlsli"

struct VSOut {
    float4 pos   : SV_POSITION;
    float2 uv    : TEXCOORD0;
    uint   flags : TEXCOORD1;
};

VSOut vs_static(StaticVSIn v) {
    VSOut o;
    float4 wp = mul(u_model, float4(v.pos, 1.0));
    float weight = saturate(1.0 - v.uv.y * 0.7);
    wp.xyz = za_wind_sway(v.pos, wp.xyz, weight, u_draw_flags.y);
    o.pos = mul(u_shadow_vp, wp);
    o.uv = v.uv;
    o.flags = u_draw_flags.w;
    return o;
}

VSOut vs_skinned(RigVSIn v) {
    VSOut o;
    float3 sp = mul(za_skin_transform(v.bones, v.weights), float4(v.pos, 1.0));
    float4 wp = mul(u_model, float4(sp, 1.0));
    o.pos = mul(u_shadow_vp, wp);
    o.uv = v.uv;
    o.flags = 0u;
    return o;
}

void ps_cutout(VSOut i) {
    if (i.flags != 0u) {
        float a = g_albedo.Sample(g_samp_wrap, i.uv).a;
        clip(a - 0.40);
    }
}
