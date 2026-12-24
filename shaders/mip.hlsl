struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

Texture2D<float4> src : register(t0);
SamplerState linear_clamp : register(s1);

float4 ps_mip(VSOut i) : SV_TARGET0 {
    return src.SampleLevel(linear_clamp, i.uv, 0);
}
