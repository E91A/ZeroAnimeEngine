#include "common.hlsli"

struct VSOut {
    float4 pos   : SV_POSITION;
    float2 uv    : TEXCOORD0;
    float  alpha : TEXCOORD1;
    float  tint  : TEXCOORD2;
};

VSOut vs_main(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    VSOut o;
    float t = u_cam_pos.w;
    float fi = (float)iid;
    float r1 = za_hash21(float2(fi * 1.13, 3.7));
    float r2 = za_hash21(float2(fi * 2.41, 9.2));
    float r3 = za_hash21(float2(fi * 3.77, 1.9));
    float r4 = za_hash21(float2(fi * 5.09, 6.4));

    float3 box = float3(44.0, 18.0, 44.0);
    float3 origin = float3(
        r1 * box.x + t * (0.9 + 0.55 * r2) + sin(t * (0.65 + r3) + fi) * 1.1,
        r2 * box.y - t * (0.55 + 0.45 * r3),
        r3 * box.z + t * (0.35 + 0.30 * r4) + cos(t * (0.55 + r1) + fi * 1.7) * 0.9
    );

    float3 rel = frac((origin - u_cam_pos.xyz + box * 0.5) / box) * box - box * 0.5;
    float3 world_c = u_cam_pos.xyz + rel;

    float2 quad = float2((vid == 1u || vid == 3u) ? 1.0 : -1.0, (vid >= 2u) ? 1.0 : -1.0);
    float a1 = t * (1.8 + 1.4 * r4) + fi * 2.1;
    float a2 = t * (1.1 + 0.9 * r1) + fi * 1.3;
    float ca = cos(a1), sa = sin(a1);
    float cb = cos(a2), sb = sin(a2);

    float sz = 0.042 + 0.038 * r4;
    float3 local = float3(quad.x * sz, quad.y * sz * 1.32, 0.0);
    float3 rot1 = float3(local.x * ca - local.y * sa, local.x * sa + local.y * ca, local.z);
    float3 rot2 = float3(rot1.x * cb + rot1.z * sb, rot1.y, -rot1.x * sb + rot1.z * cb);

    float3 wp = world_c + rot2;
    o.pos = mul(u_view_proj, float4(wp, 1.0));
    o.uv = quad * 0.5 + 0.5;

    float dist = length(rel);
    float near_fade = smoothstep(1.2, 3.2, dist);
    float far_fade = smoothstep(23.0, 14.0, dist);
    o.alpha = near_fade * far_fade * (0.72 + 0.25 * r2);
    o.tint = r4;
    return o;
}

float4 ps_main(VSOut i) : SV_TARGET0 {
    float2 q = (i.uv - 0.5) * float2(2.2, 1.75);
    float d = length(q) + 0.22 * q.y * q.y;
    float notch = smoothstep(0.14, 0.02, abs(q.x)) * smoothstep(0.32, 0.65, q.y);
    float mask = smoothstep(0.98, 0.72, d + notch * 0.55);
    float a = mask * i.alpha;
    if (a < 0.02) discard;

    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;
    float3 petal_day = lerp(float3(0.957, 0.715, 0.774), float3(1.000, 0.916, 0.932), i.tint);
    float3 petal_warm = lerp(petal_day, float3(1.000, 0.780, 0.690), gold * 0.65);
    float3 col = lerp(petal_warm, float3(0.84, 0.56, 0.66), dusk * 0.55) * 1.12;
    return float4(col, a);
}
