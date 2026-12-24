#ifndef ZA_COMMON_HLSLI
#define ZA_COMMON_HLSLI

#pragma pack_matrix(column_major)

#define ZA_MAT_DEFAULT  0u
#define ZA_MAT_WALL     1u
#define ZA_MAT_ROOF     2u
#define ZA_MAT_ROAD     3u
#define ZA_MAT_BRICK    4u
#define ZA_MAT_GLASS    5u
#define ZA_MAT_EMISSIVE 6u
#define ZA_MAT_FOLIAGE  7u
#define ZA_MAT_WATER    8u
#define ZA_MAT_SIGN     9u
#define ZA_MAT_METAL    10u
#define ZA_MAT_PROP     11u
#define ZA_MAT_TERRAIN  12u
#define ZA_MAT_FACADE   13u
#define ZA_MAT_ARC      14u
#define ZA_MAT_NEON     15u
#define ZA_MAT_CURTAIN  16u
#define ZA_SCENE_ASTERFALL 1u
#define ZA_SCENE_ROOMS 2u

#define ZA_PART_SKIN         0u
#define ZA_PART_FACE         1u
#define ZA_PART_EYE          2u
#define ZA_PART_BROW_LASH    3u
#define ZA_PART_MOUTH        4u
#define ZA_PART_HAIR         5u
#define ZA_PART_CLOTH_MAIN   6u
#define ZA_PART_CLOTH_TRIM   7u
#define ZA_PART_CLOTH_BOTTOM 8u
#define ZA_PART_SHOE         9u
#define ZA_PART_ACCESSORY    10u

#define ZA_INST_CAST_SHADOW 1u
#define ZA_INST_NO_OUTLINE  2u
#define ZA_INST_SWAY        4u
#define ZA_INST_WATER       8u
#define ZA_INST_INTERIOR    128u
#define ZA_INST_DOORS       256u
#define ZA_INST_LIFT        512u
#define ZA_INST_FRONTAGE    1024u

#define ZA_MAX_BONES 128
#define ZA_MAX_CHARS 32

static const float3 ZA_DAY_ZENITH     = float3(0.066, 0.276, 0.752);
static const float3 ZA_DAY_MID        = float3(0.208, 0.494, 0.891);
static const float3 ZA_DAY_HORIZON    = float3(0.828, 0.908, 0.966);
static const float3 ZA_DAY_SUN        = float3(1.000, 0.908, 0.737);
static const float3 ZA_DAY_AMBIENT    = float3(0.592, 0.701, 0.916);
static const float3 ZA_DAY_SHADOW     = float3(0.276, 0.349, 0.592);
static const float3 ZA_DAY_DEEP       = float3(0.111, 0.160, 0.374);
static const float3 ZA_DAY_BOUNCE     = float3(0.899, 0.737, 0.560);

static const float3 ZA_GOLD_ZENITH    = float3(0.111, 0.151, 0.399);
static const float3 ZA_GOLD_MID       = float3(0.687, 0.280, 0.374);
static const float3 ZA_GOLD_HORIZON   = float3(1.000, 0.494, 0.259);
static const float3 ZA_GOLD_SUN       = float3(1.000, 0.891, 0.666);
static const float3 ZA_GOLD_AMBIENT   = float3(0.470, 0.293, 0.488);
static const float3 ZA_GOLD_SHADOW    = float3(0.157, 0.111, 0.267);
static const float3 ZA_GOLD_DEEP      = float3(0.049, 0.036, 0.125);
static const float3 ZA_GOLD_BOUNCE    = float3(1.000, 0.482, 0.235);

static const float3 ZA_DUSK_ZENITH    = float3(0.033, 0.036, 0.148);
static const float3 ZA_DUSK_MID       = float3(0.157, 0.087, 0.239);
static const float3 ZA_DUSK_HORIZON   = float3(0.701, 0.235, 0.227);
static const float3 ZA_DUSK_SUN       = float3(1.000, 0.354, 0.157);
static const float3 ZA_DUSK_AMBIENT   = float3(0.198, 0.160, 0.349);
static const float3 ZA_DUSK_SHADOW    = float3(0.072, 0.056, 0.164);
static const float3 ZA_DUSK_DEEP      = float3(0.020, 0.017, 0.062);
static const float3 ZA_DUSK_LAMP      = float3(1.000, 0.652, 0.311);

static const float3 ZA_FOL_DEEP_DAY   = float3(0.019, 0.087, 0.099);
static const float3 ZA_FOL_MID_DAY    = float3(0.101, 0.276, 0.111);
static const float3 ZA_FOL_TIP_DAY    = float3(0.394, 0.592, 0.160);
static const float3 ZA_FOL_DEEP_DUSK  = float3(0.020, 0.019, 0.066);
static const float3 ZA_FOL_MID_DUSK   = float3(0.074, 0.058, 0.139);
static const float3 ZA_FOL_RIM_DUSK   = float3(0.891, 0.334, 0.173);

static const float3 ZA_SKIN_SHADE_DAY  = float3(0.752, 0.431, 0.415);
static const float3 ZA_SKIN_SHADE_DUSK = float3(0.517, 0.243, 0.307);
static const float3 ZA_BLUSH_PEACH     = float3(0.908, 0.354, 0.320);
static const float3 ZA_HAIR_HI_WARM    = float3(1.000, 0.745, 0.560);
static const float3 ZA_HAIR_HI_COOL    = float3(0.488, 0.612, 0.843);

static const float3 ZA_INK_PLUM       = float3(0.020, 0.012, 0.036);
static const float3 ZA_INK_MAHOGANY   = float3(0.111, 0.032, 0.029);
static const float3 ZA_INK_SLATE_NAVY = float3(0.023, 0.040, 0.099);
static const float3 ZA_INK_UMBER      = float3(0.076, 0.033, 0.020);
static const float3 ZA_INK_DUSTY_ROSE = float3(0.267, 0.078, 0.082);

static const float ZA_MATCODE_SKY      = 0.00;
static const float ZA_MATCODE_ENV      = 0.15;
static const float ZA_MATCODE_ROOM     = 0.225;
static const float ZA_MATCODE_WATER    = 0.35;
static const float ZA_MATCODE_FOLIAGE  = 0.50;
static const float ZA_MATCODE_GLASS    = 0.62;
static const float ZA_MATCODE_CHAR     = 0.85;
static const float ZA_MATCODE_FACE     = 1.00;

struct BvhNode {
    float3 bmin;
    uint   offset; /* first triangle for leaves, end of subtree otherwise */
    float3 bmax;
    uint   tri_count;
};

struct BvhTri {
    float3 v0;
    uint   color_pack;
    float3 e1;
    uint   mat_type;
    float3 e2;
    float  emissive;
};

cbuffer cbFrame : register(b0) {
    float4x4 u_view;
    float4x4 u_proj;
    float4x4 u_view_proj;
    float4x4 u_inv_view_proj;
    float4x4 u_shadow_vp;
    float4   u_cam_pos;      /* xyz = eye, w = time */
    float4   u_cam_params;   /* x = near, y = far, z = mood_f, w = aspect */
    float4   u_sun_dir;      /* xyz = toward sun, w = water_level */
    float4   u_viewport;     /* x = w, y = h, z = 1/w, w = 1/h */
    float4   u_sky_zenith;   /* w = dusk_factor */
    float4   u_sky_mid;      /* w = golden_factor */
    float4   u_sky_horizon;  /* w = shadow_texel */
    float4   u_sun_color;    /* w = fog_start */
    float4   u_ambient_tint; /* w = fog_density */
    float4   u_shadow_tint;  /* w = fog_max */
    float4   u_deep_tint;    /* w = bloom_threshold */
    float4   u_bounce_tint;  /* w = bloom_intensity */
    float4   u_fog_color;    /* w = vignette */
    float4   u_rt_params;    /* x = rt_active, yz = shadow dimensions, w = char_feet_count */
    float4   u_char_feet[ZA_MAX_CHARS]; /* xyz = world foot center, w = radius */
    uint4    u_shadow_rows[8]; /* 32 rows of conservative character coverage */
    float4   u_sun_grid;
    uint     u_scene_flags;
    uint     u_inside;
    uint2    u_gi_origin;   /* Absolute indirect pixel origin, aligned to 16. */
    uint2    u_gi_limit;    /* Exclusive upper bound of this frame's raw GI. */
    uint4    u_contact_tiles[64];
    uint4    u_doors[64];    /* Four packed opens per word, 1024 rooms. */
    float4   u_frontage[1024]; /* xyz translation, signed X scale. Visible entries only. */
};

cbuffer cbDraw : register(b1) {
    float4x4 u_model;
    float4   u_tint;
    uint4    u_draw_flags;   /* x = mat_type, y = inst_flags, z = has_tex, w = cutout */
    float4   u_extra;        /* x = pass_kind, y = outline_scale, z = cab doors, w = frontage base */
};

cbuffer cbBones : register(b2) {
    float4x4 u_bones[ZA_MAX_BONES];
};

cbuffer cbChar : register(b3) {
    float4 u_hair_color;
    float4 u_skin_color;
    float4 u_cloth_color;
    float4 u_trim_color;
    float4 u_eye_color;
    float4 u_shoe_color;
    float4 u_face_params;    /* x = blink, y = smile, z = mouth_open, w = blush */
    float4 u_eye_params;     /* x = eye_yaw, y = eye_pitch, z = eye_variant, w = hair_style */
    float4 u_char_fwd;       /* xyz = char world forward, w = char_height */
    float4 u_char_right;     /* xyz = char world right, w = head_y */
    uint4  u_costume;        /* x, y = optional hair and cloth in 0xRRGGBB */
};

Texture2D<float4> g_albedo    : register(t0);
Texture2D<float>  g_shadow    : register(t1);
Texture2D<float4> g_normal_id : register(t2);
Texture2D<float>  g_depth_tex : register(t3);
Texture2D<float4> g_scene_hdr : register(t4);
#ifdef ZA_ENVIRONMENT
Texture2D<float4> g_street_light : register(t5);
#else
Texture2D<float4> g_bloom_tex : register(t5);
#endif
Texture2D<float>  g_rt_shadow : register(t6);
Texture2D<float4> g_rt_gi_ao  : register(t7);
Texture2D<float4> g_rt_refl   : register(t8);

SamplerState           g_samp_wrap   : register(s0);
SamplerState           g_samp_clamp  : register(s1);
SamplerComparisonState g_samp_shadow : register(s2);

struct StaticVSIn {
    float3 pos           : POSITION;
    float3 normal        : NORMAL;
    float4 smooth_normal : TANGENT;
    float2 uv            : TEXCOORD0;
    float4 color         : COLOR0;
    uint4  meta          : TEXCOORD1;
};

struct RigVSIn {
    float3 pos           : POSITION;
    float3 normal        : NORMAL;
    float4 smooth_normal : TANGENT;
    float2 uv            : TEXCOORD0;
    float4 color         : COLOR0;
    uint4  bones         : BLENDINDICES;
    float4 weights       : BLENDWEIGHT;
    uint4  meta          : TEXCOORD1;
};

float3 za_srgb_to_linear(float3 c) {
    return pow(max(c, 0.0), 2.2);
}

float3 za_linear_to_srgb(float3 c) {
    c = max(c, 0.0);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(c, 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

float za_luma(float3 c) {
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

float za_linearize_depth(float d) {
    float zn = u_cam_params.x;
    float zf = u_cam_params.y;
    return (zf * zn) / max(zf - d * (zf - zn), 1e-4);
}

/* The CPU floors each level when allocating. Match it for odd window sizes. */
uint2 za_ray_size(bool indirect) {
    uint2 size = (uint2)u_rt_params.yz;
    return indirect ? size / 2u : size;
}

int2 za_guide_pixel(float2 uv) {
    return int2(min(uv * u_viewport.xy, u_viewport.xy - 1.0));
}

float za_hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float za_noise2(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = za_hash21(i);
    float b = za_hash21(i + float2(1.0, 0.0));
    float c = za_hash21(i + float2(0.0, 1.0));
    float d = za_hash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float za_fbm(float2 p) {
    float v = 0.0;
    float a = 0.52;
    float2x2 rot = float2x2(0.80, -0.60, 0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += a * za_noise2(p);
        p = mul(rot, p) * 2.04 + float2(17.1, 31.7);
        a *= 0.5;
    }
    return v;
}

/* Blend a single affine transform for the position and both normals.
   Most vertices in the town's rigs use only the first influence. */
float3x4 za_skin_transform(uint4 bones, float4 w) {
    uint4 b = min(bones, ZA_MAX_BONES - 1u);
    [branch] if (w.x == 1.0 && !any(w.yzw)) return (float3x4)u_bones[b.x];
    float sum = w.x + w.y + w.z + w.w;
    if (sum < 1e-4) return float3x4(1,0,0,0, 0,1,0,0, 0,0,1,0);
    w /= sum;
    return (float3x4)u_bones[b.x] * w.x + (float3x4)u_bones[b.y] * w.y
         + (float3x4)u_bones[b.z] * w.z + (float3x4)u_bones[b.w] * w.w;
}

float3 za_skin_dir(float3x4 skin, float3 v) {
    float3 r = mul((float3x3)skin, v);
    float len2 = dot(r, r);
    return len2 > 1e-8 ? r * rsqrt(len2) : v;
}

float za_sample_shadow(float3 world_pos, float3 world_nrm) {
    float3 l = normalize(u_sun_dir.xyz);
    bool rt_on = u_rt_params.x > 0.5;
    float bias_n = rt_on ? (0.008 + 0.012 * (1.0 - saturate(dot(world_nrm, l))))
                         : (0.020 + 0.030 * (1.0 - saturate(dot(world_nrm, l))));
    float3 bias_pos = world_pos + world_nrm * bias_n;
    float4 sp = mul(u_shadow_vp, float4(bias_pos, 1.0));
    if (sp.w <= 1e-4) return 1.0;
    float3 ndc = sp.xyz / sp.w;
    float2 uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (uv.x <= 0.002 || uv.x >= 0.998 || uv.y <= 0.002 || uv.y >= 0.998 || ndc.z <= 0.0 || ndc.z >= 1.0) {
        return 1.0;
    }
    if (rt_on) {
        uint2 tile = uint2(uv * 32.0);
        uint row = u_shadow_rows[tile.y >> 2u][tile.y & 3u];
        [branch] if ((row & (1u << tile.x)) == 0u) return 1.0;
    }
    float texel = u_sky_horizon.w * (rt_on ? 0.65 : 0.85);
    float z = ndc.z - (rt_on ? 0.00018 : 0.00042);
    float sum = 0.0;
    [unroll]
    for (int y = 0; y < 4; ++y) {
        float oy = ((float)y - 1.5) * texel;
        [unroll]
        for (int x = 0; x < 4; ++x) {
            float ox = ((float)x - 1.5) * texel;
            sum += g_shadow.SampleCmpLevelZero(g_samp_shadow, uv + float2(ox, oy), z);
        }
    }
    float fade_edge = smoothstep(0.0, 0.14, min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)));
    return lerp(1.0, sum * (1.0 / 16.0), fade_edge);
}

float za_contact_disc_ao(float3 world_pos, float3 world_nrm, float2 pixel) {
    if (world_nrm.y < 0.45) return 1.0;
    uint2 tile = min((uint2)(pixel * u_viewport.zw * 16.0), 15u);
    uint mask = u_contact_tiles[tile.y * 4 + (tile.x >> 2u)][tile.x & 3u];
    float occ = 1.0;
    while (mask) {
        uint i = firstbitlow(mask);
        mask &= mask - 1u;
        float4 cf = u_char_feet[i];
        float dy = abs(world_pos.y - cf.y);
        if (dy < 0.30) {
            float2 d = world_pos.xz - cf.xz;
            float r = max(cf.w, 0.15);
            float dist = length(d) / r;
            float disc = smoothstep(1.0, 0.15, dist) * smoothstep(0.30, 0.02, dy);
            occ = min(occ, 1.0 - disc * 0.54);
        }
    }
    return occ;
}

float3 za_unpack_rgba8_lin(uint packed) {
    float3 srgb = float3(
        (float)(packed & 255u),
        (float)((packed >> 8) & 255u),
        (float)((packed >> 16) & 255u)
    ) * (1.0 / 255.0);
    return za_srgb_to_linear(srgb);
}

float3 za_apply_fog(float3 col, float3 world_pos, float3 view_dir) {
    float dist = length(world_pos - u_cam_pos.xyz);
    float fog_start = u_sun_color.w;
    float fog_density = u_ambient_tint.w;
    float fog_max = u_shadow_tint.w;
    float d = max(dist - fog_start, 0.0);
    float f = 1.0 - exp(-d * fog_density);
    f = clamp(f, 0.0, fog_max);
    float sun_align = pow(saturate(dot(view_dir, normalize(u_sun_dir.xyz))), 4.0);
    float3 warm_glow = lerp(float3(1.0, 0.95, 0.87), float3(1.0, 0.678, 0.518), u_sky_mid.w + u_sky_zenith.w * 0.5);
    float3 fc = lerp(u_fog_color.rgb, warm_glow, sun_align * (0.35 + 0.45 * u_sky_mid.w));
    return lerp(col, fc, f);
}

float3 za_wind_sway(float3 local_pos, float3 world_pos, float weight, uint flags) {
    if ((flags & ZA_INST_SWAY) == 0u) return world_pos;
    float t = u_cam_pos.w;
    float h = saturate(local_pos.y * 0.35);
    float sway_amp = (0.045 + 0.055 * h) * weight;
    float phase = t * 1.65 + world_pos.x * 0.37 + world_pos.z * 0.29;
    world_pos.x += sin(phase) * sway_amp;
    world_pos.z += cos(phase * 0.78 + local_pos.y * 0.9) * sway_amp * 0.55;
    world_pos.y += sin(phase * 1.3 + local_pos.x) * sway_amp * 0.14;
    return world_pos;
}

float3 za_sky_gradient(float3 dir) {
    float h = saturate(dir.y);
    float horizon_band = pow(1.0 - h, 2.35);
    float mid_band = smoothstep(0.0, 0.42, h);
    float3 col = lerp(u_sky_horizon.rgb, u_sky_mid.rgb, pow(mid_band, 0.72));
    col = lerp(col, u_sky_zenith.rgb, smoothstep(0.28, 0.96, h));
    float3 sun_dir = normalize(u_sun_dir.xyz);
    float sdot = saturate(dot(dir, sun_dir));
    float mie = pow(sdot, 6.0) * (0.28 + 0.42 * u_sky_mid.w + 0.20 * u_sky_zenith.w);
    col += u_sun_color.rgb * mie * horizon_band;
    return col;
}

#endif
