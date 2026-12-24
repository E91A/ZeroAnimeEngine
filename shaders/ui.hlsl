cbuffer UiCb : register(b0) {
    float2 u_screen;
    float  u_is_srgb;
    float  u_time;
};
Texture2D<float> g_font : register(t0);
SamplerState g_samp : register(s1);
struct VsIn {
    float2 pos    : POSITION;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 rect   : TEXCOORD1;
    float4 params : TEXCOORD2;
};
struct PsIn {
    float4 pos    : SV_POSITION;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 rect   : TEXCOORD1;
    float4 params : TEXCOORD2;
};
float3 srgb_to_lin(float3 c) {
    return pow(max(c, 0.0), 2.2);
}
PsIn vs_main(VsIn v) {
    PsIn o;
    float2 ndc = float2((v.pos.x / u_screen.x) * 2.0 - 1.0, 1.0 - (v.pos.y / u_screen.y) * 2.0);
    o.pos = float4(ndc, 0.0, 1.0);
    o.uv = v.uv;
    o.color = v.color;
    o.rect = v.rect;
    o.params = v.params;
    return o;
}
float sd_round_box(float2 p, float2 b, float r) {
    float2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
float4 ps_main(PsIn i) : SV_TARGET {
    float mode = i.params.x;
    float a = i.color.a;
    if (mode < 0.5) {
        float d = sd_round_box(i.uv, i.rect.xy, i.rect.z);
        float aa = max(fwidth(d), 0.7);
        a *= saturate(0.5 - d / aa);
    } else if (mode < 1.5) {
        float d = sd_round_box(i.uv, i.rect.xy, i.rect.z);
        float bw = max(i.rect.w, 0.8);
        float ring = abs(d + bw * 0.5) - bw * 0.5;
        float aa = max(fwidth(d), 0.65);
        a *= saturate(0.5 - ring / aa);
    } else if (mode < 2.5) {
        float d = sd_round_box(i.uv, i.rect.xy, i.rect.z);
        float feather = max(i.params.y, 1.0);
        float s = 1.0 - smoothstep(-feather * 0.15, feather, d);
        a *= s * s;
    } else if (mode < 3.5) {
        float dist = g_font.Sample(g_samp, i.uv);
        float edge = i.params.y;
        float w = max(fwidth(dist) * 0.85, 0.035);
        a *= smoothstep(edge - w, edge + w, dist);
    } else {
        float t = saturate(i.uv.x);
        float f = pow(1.0 - t, i.params.y);
        a *= f;
    }
    if (a <= 0.002) discard;
    float3 rgb = (u_is_srgb > 0.5) ? srgb_to_lin(i.color.rgb) : i.color.rgb;
    return float4(rgb, a);
}
