#include "common.hlsli"

struct VSOut {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 world_nrm : TEXCOORD1;
    float3 smooth_n  : TEXCOORD2;
    float2 uv        : TEXCOORD3;
    float4 color     : COLOR0;
    nointerpolation uint part_id : TEXCOORD4;
    float  ao        : TEXCOORD5;
    float3 local_pos : TEXCOORD6;
};

struct PrepassOut {
    float4 normal_id : SV_TARGET0;
};

VSOut vs_main(RigVSIn v) {
    VSOut o;
    float3x4 skin = za_skin_transform(v.bones, v.weights);
    float3 sp = mul(skin, float4(v.pos, 1.0));
    float3 sn = za_skin_dir(skin, v.normal);
    float3 sm = v.smooth_normal.xyz;
    float sm_len = dot(sm, sm);
    float3 ssm = za_skin_dir(skin, (sm_len > 1e-4) ? sm * rsqrt(sm_len) : v.normal);

    float4 wp = mul(u_model, float4(sp, 1.0));
    o.world_pos = wp.xyz;
    o.world_nrm = normalize(mul((float3x3)u_model, sn));
    o.smooth_n = normalize(mul((float3x3)u_model, ssm));
    o.pos = mul(u_view_proj, wp);
    o.uv = v.uv;
    o.color = v.color;
    o.part_id = v.meta.x;
    o.ao = (float)v.meta.z * (1.0 / 255.0);
    o.local_pos = sp;
    return o;
}

// Keep deformation identical while dropping color-only interpolators.
struct PrepassVertex {
    float4 pos : SV_POSITION;
    float3 smooth_n : TEXCOORD0;
    float2 uv : TEXCOORD1;
    nointerpolation uint part_id : TEXCOORD2;
};

PrepassVertex vs_prepass(RigVSIn v) {
    VSOut vertex = vs_main(v);
    PrepassVertex result = { vertex.pos, vertex.smooth_n, vertex.uv, vertex.part_id };
    return result;
}

PrepassOut ps_prepass(PrepassVertex i) {
    if (u_draw_flags.z != 0u) {
        if (i.part_id == ZA_PART_EYE || i.part_id == ZA_PART_BROW_LASH || i.part_id == ZA_PART_MOUTH || u_draw_flags.w != 0u) {
            float a = g_albedo.Sample(g_samp_clamp, i.uv).a;
            clip(a - 0.35);
        }
    }
    PrepassOut o;
    float mat_code = ZA_MATCODE_CHAR;
    if (i.part_id == ZA_PART_FACE || i.part_id == ZA_PART_EYE ||
        i.part_id == ZA_PART_BROW_LASH || i.part_id == ZA_PART_MOUTH) {
        mat_code = ZA_MATCODE_FACE;
    }
    o.normal_id = float4(normalize(i.smooth_n) * 0.5 + 0.5, mat_code);
    return o;
}

float3 za_part_palette(uint part) {
    if (part == ZA_PART_SKIN || part == ZA_PART_FACE) return u_skin_color.rgb;
    if (part == ZA_PART_EYE) return u_eye_color.rgb;
    if (part == ZA_PART_HAIR) return u_hair_color.rgb;
    if (part == ZA_PART_CLOTH_MAIN) return u_cloth_color.rgb;
    if (part == ZA_PART_CLOTH_TRIM) return u_trim_color.rgb;
    if (part == ZA_PART_CLOTH_BOTTOM) return u_cloth_color.rgb * 0.72 + float3(0.02, 0.03, 0.05);
    if (part == ZA_PART_SHOE) return u_shoe_color.rgb;
    if (part == ZA_PART_BROW_LASH) return lerp(u_hair_color.rgb * 0.42, ZA_INK_PLUM, 0.35);
    if (part == ZA_PART_MOUTH) return float3(0.68, 0.30, 0.30);
    return u_trim_color.rgb;
}

[earlydepthstencil]
float4 ps_main(VSOut i) : SV_TARGET0 {
    uint part = i.part_id;
    float3 n = normalize(i.world_nrm);
    float3 sn = normalize(i.smooth_n);
    float3 v = normalize(u_cam_pos.xyz - i.world_pos);
    float3 l = normalize(u_sun_dir.xyz);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;
    float ao = lerp(0.72, 1.0, i.ao);
    float2 suv = i.pos.xy * u_viewport.zw;
    bool rt_on = u_rt_params.x > 0.5;
    float char_sh = za_sample_shadow(i.world_pos, n);
    float rt_sh = rt_on && !u_costume.z ? g_rt_shadow.SampleLevel(g_samp_clamp, suv, 0).r : 1.0;
    float sh = min(char_sh, rt_sh);
    if (u_costume.z) {
        // The key moves indoors with the player. Keep animated self-shadow.
        sh = lerp(.48, .96, char_sh);
        l = normalize(float3(.39, .87, .31));
        dusk *= .26;
        gold = .34 + .23 * gold;
    }
    float3 rt_gi = rt_on ? g_rt_gi_ao.SampleLevel(g_samp_clamp, suv, 0).rgb : float3(0.0, 0.0, 0.0);

    float3 vcol = za_srgb_to_linear(i.color.rgb);
    float3 base = part == ZA_PART_ACCESSORY && u_costume.z ? vcol : lerp(za_part_palette(part), vcol, 0.45);
    float4 tex = float4(1.0, 1.0, 1.0, 1.0);
    if (u_draw_flags.z != 0u) {
        tex = g_albedo.Sample(g_samp_clamp, i.uv);
        if (part == ZA_PART_EYE || part == ZA_PART_BROW_LASH || part == ZA_PART_MOUTH || u_draw_flags.w != 0u) {
            clip(tex.a - 0.35);
        }
        base = tex.rgb * lerp(float3(1.0, 1.0, 1.0), u_tint.rgb, 0.5);
    }

    uint dyed = (part == ZA_PART_HAIR) ? u_costume.x :
                ((part == ZA_PART_CLOTH_MAIN || part == ZA_PART_CLOTH_BOTTOM) ? u_costume.y : 0u);
    if (dyed != 0) {
        float3 rgb = float3(dyed >> 16, (dyed >> 8) & 255, dyed & 255) * (1.0 / 255.0);
        float3 color = za_srgb_to_linear(saturate(rgb));
        base = lerp(base, color * (0.73 + 0.75 * za_luma(base)), 0.88);
        if (part == ZA_PART_CLOTH_BOTTOM) base *= 0.58;
    }
    float3 fwd = normalize(u_char_fwd.xyz);
    float3 rgt = normalize(u_char_right.xyz);
    float3 sun_lit = lerp(ZA_DAY_SUN, ZA_GOLD_SUN, gold);
    sun_lit = lerp(sun_lit, lerp(ZA_DUSK_SUN, float3(0.85, 0.72, 0.90), 0.55), dusk);

    if (part == ZA_PART_EYE) {
        float blink = saturate(u_face_params.x);
        float3 eye_col;
        bool mapped_lid = (u_scene_flags & ZA_SCENE_ROOMS) && i.color.a < .5;
        if (mapped_lid && i.color.b < .5) {
            eye_col = float3(.94,.93,.97);
        } else if (u_draw_flags.z != 0u) {
            float3 tcol = tex.rgb;
            float hi = smoothstep(0.65, 0.92, za_luma(tcol));
            eye_col = tcol * lerp(0.95, 1.18, hi);
        } else {
            float2 euv = i.uv + float2(u_eye_params.x * 0.04, -u_eye_params.y * 0.03);
            float3 iris_base = u_eye_color.rgb;
            float2 q = (frac(euv) - 0.5) * 2.0;
            float r = length(q * float2(1.08, 0.96));
            float angle = atan2(q.y, q.x);
            float top_lid_shade = lerp(0.42, 1.0, smoothstep(-0.62, 0.16, q.y));
            float striations = 0.90 + 0.12 * sin(angle * 22.0) * smoothstep(0.18, 0.78, r);
            float lower_crescent = smoothstep(0.20, 0.74, q.y) * smoothstep(0.85, 0.35, r);
            float3 jewel_tint = lerp(iris_base, float3(0.65, 0.92, 1.0), 0.28) * 1.42;
            float pupil = smoothstep(0.24, 0.16, r);
            float c_pill = smoothstep(0.18, 0.09, length((q - float2(-0.34, -0.30)) * float2(1.15, 0.72)));
            float c_dot  = smoothstep(0.09, 0.035, length(q - float2(0.32, 0.28)));
            eye_col = iris_base * top_lid_shade * striations;
            eye_col = lerp(eye_col, jewel_tint, lower_crescent * 0.58);
            eye_col = lerp(eye_col, ZA_INK_PLUM * 0.65, pupil * 0.78);
            eye_col = lerp(eye_col, float3(1.0, 0.98, 0.96) * 1.18, saturate(c_pill + c_dot));
        }
        if (mapped_lid) {
            // The iris and sclera share this coordinate system in bind pose.
            // Two lids meet along one curve without sliding as the head turns.
            float2 q = i.color.rg;
            float x = 2.0*q.x - 1.0;
            float arc = .373 + .15*x*x;
            float close = smoothstep(.015,.94,blink);
            float width = max(.028, fwidth(q.y)*.65);
            float opening = 1.0-close;
            float upper = lerp(arc,1.08,opening);
            float lower = lerp(arc,-.06,opening);
            float exposed = smoothstep(-width,width,min(upper-q.y,q.y-lower));
            float3 skin = u_skin_color.rgb * float3(.97,.90,.92);
            eye_col = lerp(skin,eye_col,exposed);
            float edge = 1.0-smoothstep(.046,.046+width,abs(q.y-upper));
            float lash = edge*smoothstep(.06,.37,close)*(1.0-smoothstep(.8,1,abs(x)));
            eye_col = lerp(eye_col,ZA_INK_PLUM,lash);
        } else {
            float3 lid_skin = lerp(u_skin_color.rgb, ZA_SKIN_SHADE_DAY, 0.35);
            eye_col = lerp(eye_col, lid_skin, smoothstep(0.65, 0.95, blink));
        }
        eye_col *= lerp(0.88, 1.06, saturate(dot(fwd, l) * 0.5 + 0.5));
        eye_col = za_apply_fog(eye_col, i.world_pos, -v);
        return float4(eye_col, 1.0);
    }

    if (part == ZA_PART_BROW_LASH) {
        float3 col = (u_draw_flags.z != 0u) ? base : lerp(base, ZA_INK_PLUM, 0.4);
        col *= lerp(0.88, 1.05, saturate(sh));
        return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
    }

    if (part == ZA_PART_MOUTH) {
        float3 col = (u_draw_flags.z != 0u) ? base : lerp(ZA_INK_DUSTY_ROSE, float3(0.75, 0.26, 0.30), saturate(u_face_params.z));
        return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
    }

    if (part == ZA_PART_FACE) {
        /* Dampen self-shadow map chunks so hair bangs/nose never slash across cheeks. */
        float face_sh = lerp(0.86, 1.0, sh);
        float3 face_n = normalize(lerp(sn, fwd * 0.88 + rgt * dot(sn, rgt) * 0.30, 0.65));
        float side_key = dot(face_n, l);
        float lit_band = smoothstep(-0.34, 0.28, side_key) * face_sh;
        float sss_edge = exp(-pow((side_key + 0.06) / 0.24, 2.0)) * 0.35;

        float3 shade_mult = lerp(float3(0.91, 0.78, 0.80), float3(0.82, 0.68, 0.80), saturate(gold * 0.45 + dusk));
        float3 lit_c = base * lerp(float3(1.02, 1.00, 0.98), sun_lit * 1.06, 0.28);
        float3 shade_c = max(base * shade_mult, base * float3(0.76, 0.66, 0.70));
        float3 col = lerp(shade_c, lit_c, lit_band);
        col = lerp(col, col * float3(1.04, 0.92, 0.90), sss_edge * 0.45);

        float blush = saturate(u_face_params.w);
        float rel_y = (i.local_pos.y - u_char_right.w);
        float cheek_x = abs(dot(i.world_pos - float3(u_model._14, i.world_pos.y, u_model._34), rgt));
        float cheek_oval = smoothstep(0.072, 0.018, abs(cheek_x - 0.042))
                         * smoothstep(0.036, 0.004, abs(rel_y + 0.018))
                         * step(0.28, dot(sn, fwd));
        float hatch = smoothstep(0.50, 0.88, blush) * step(0.78, frac(i.local_pos.x * 95.0 + i.local_pos.y * 65.0));
        col = lerp(col, lerp(col * ZA_BLUSH_PEACH * 1.18, ZA_BLUSH_PEACH, 0.24), cheek_oval * (0.10 + 0.46 * blush + 0.14 * hatch));

        float rim = smoothstep(0.70, 0.88, 1.0 - abs(dot(sn, v))) * smoothstep(-0.1, 0.55, dot(-v, l));
        col += sun_lit * rim * 0.14;
        if (rt_on) col += base * rt_gi * 0.24;
        return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
    }

    if (part == ZA_PART_SKIN) {
        float skin_sh = lerp(0.74, 1.0, sh);
        float ndl = dot(sn, l);
        float lit_band = smoothstep(-0.24, 0.22, ndl) * skin_sh;
        float3 shade_mult = lerp(float3(0.89, 0.76, 0.79), float3(0.80, 0.65, 0.78), saturate(gold * 0.45 + dusk));
        float3 col = lerp(base * shade_mult, base * lerp(float3(1.01, 0.99, 0.98), sun_lit * 1.05, 0.28), lit_band);
        float neck_occ = smoothstep(u_char_right.w - 0.14, u_char_right.w - 0.02, i.local_pos.y) * smoothstep(0.92, 0.55, ao);
        col = lerp(col, col * float3(0.88, 0.76, 0.79), neck_occ * 0.35);
        col += u_bounce_tint.rgb * saturate(-n.y) * base * 0.08;
        if (rt_on) col += base * rt_gi * 0.26;
        return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
    }

    if (part == ZA_PART_HAIR) {
        float luma = za_luma(base);
        float is_cool = 1.0 - smoothstep(0.05, 0.16, luma);
        float3 lifted = max(base, lerp(float3(0.024, 0.025, 0.048), float3(0.036, 0.030, 0.062), dusk));
        float ndl = dot(sn, l);
        float fw = clamp(0.04 + fwidth(ndl) * 0.65, 0.04, 0.11);
        float lit_band = smoothstep(-0.14 - fw, -0.14 + fw, ndl) * lerp(0.68, 1.0, sh);

        float3 hi_tint = lerp(ZA_HAIR_HI_WARM, ZA_HAIR_HI_COOL, is_cool);
        hi_tint = lerp(hi_tint, ZA_GOLD_SUN, gold * 0.42);
        float3 shade_tint = lerp(float3(0.66, 0.56, 0.70), float3(0.54, 0.56, 0.78), is_cool);
        float3 col = lerp(lifted * shade_tint, lifted * lerp(float3(1.0, 0.99, 0.97), sun_lit, 0.28), lit_band);

        /* Soft horizontal CloverWorks crown angel-ring without vertical strand streaks. */
        float front_face = smoothstep(0.22, 0.62, abs(dot(sn, v)));
        float band_y = (i.local_pos.y - (u_char_right.w + 0.072));
        float scallop = 0.008 * sin(atan2(i.local_pos.x, i.local_pos.z) * 10.0);
        float crown_window = smoothstep(-0.08, -0.02, band_y) * smoothstep(0.11, 0.03, band_y);
        float ring_broad = smoothstep(0.055, 0.014, abs(band_y + scallop * 0.5)) * crown_window * front_face;
        float ring_crisp = smoothstep(0.015, 0.004, abs(band_y - 0.006 + scallop)) * crown_window * front_face;
        col += hi_tint * (ring_broad * 0.11 + ring_crisp * 0.22) * lerp(0.65, 1.0, lit_band);

        float rim = smoothstep(0.78, 0.94, 1.0 - abs(dot(sn, v))) * smoothstep(-0.1, 0.6, dot(-v, l));
        col += lerp(hi_tint, sun_lit, 0.45) * rim * 0.14;
        if (rt_on) col += lifted * rt_gi * 0.28;
        return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
    }

    /* Cloth, trim, bottom, shoe, accessory: crisp 2-band anime cel + stepped rim. */
    float ndl = dot(n, l);
    float fw = clamp(0.018 + fwidth(ndl) * 0.65, 0.018, 0.075);
    float lit_band = smoothstep(-0.08 - fw, -0.08 + fw, ndl) * lerp(0.48, 1.0, sh);
    float is_warm = smoothstep(0.08, 0.28, base.r - base.b);
    float3 cloth_shade = lerp(float3(0.52, 0.56, 0.76), float3(0.62, 0.46, 0.54), is_warm);
    cloth_shade = lerp(cloth_shade, lerp(ZA_GOLD_SHADOW * 1.45, ZA_DUSK_SHADOW * 1.75, dusk), saturate(gold * 0.55 + dusk * 0.7));

    float3 col = lerp(base * cloth_shade * ao, base * lerp(float3(1.0, 0.99, 0.97), sun_lit * 1.05, 0.35), lit_band);
    col += base * u_bounce_tint.rgb * 0.10 * saturate(-n.y);

    float rim = smoothstep(0.68, 0.74, 1.0 - saturate(dot(sn, v))) * smoothstep(-0.25, 0.55, dot(-v, l));
    col += lerp(ZA_DAY_HORIZON, sun_lit, 0.55 + 0.45 * gold) * rim * (0.28 + 0.22 * gold);
    if (rt_on) col += base * rt_gi * 0.42;

    col = max(col, base * lerp(0.05, 0.07, dusk));
    return float4(za_apply_fog(col, i.world_pos, -v), 1.0);
}
