#define ZA_ENVIRONMENT
#include "common.hlsli"

struct VSOut {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 world_nrm : TEXCOORD1;
    float2 uv        : TEXCOORD2;
    float4 color     : COLOR0;
    float  ao        : TEXCOORD3;
    float3 light_uv  : TEXCOORD4;
};

struct PrepassOut {
    float4 normal_id : SV_TARGET0;
};

VSOut vs_main(StaticVSIn v, uint instance : SV_InstanceID) {
    VSOut o;
    float4 wp = mul(u_model, float4(v.pos, 1.0));
    float3 normal = mul((float3x3)u_model, v.normal);
    if ((u_draw_flags.y & ZA_INST_FRONTAGE) != 0u) {
        float4 pose = u_frontage[(uint)u_extra.w + instance];
        float3 scale = float3(pose.w, 1, sign(pose.w));
        wp = float4(pose.xyz + scale * v.pos, 1);
        normal = scale * v.normal;
    } else if ((u_draw_flags.y & ZA_INST_DOORS) != 0u) {
        // One batch for both leaves of every door, including depth prepass.
        uint k = (uint)round(v.smooth_normal.w * 32767.0) & 1023u;
        uint word = u_doors[k >> 4][(k >> 2) & 3u];
        float open = float((word >> ((k & 3u) * 8u)) & 255u) * (1.0 / 255.0);
        wp.xyz += v.smooth_normal.xyz * (open * 8.0);
    } else if ((u_draw_flags.y & ZA_INST_LIFT) != 0u) {
        wp.xyz += mul((float3x3)u_model, v.smooth_normal.xyz) * (1.0 - u_extra.z);
    } else if (u_draw_flags.x == ZA_MAT_WATER || (u_draw_flags.y & ZA_INST_WATER) != 0u) {
        float t = u_cam_pos.w;
        wp.y += sin(wp.x * 0.22 + t * 1.1) * 0.045 + cos(wp.z * 0.19 - t * 0.9) * 0.035;
    } else {
        float weight = saturate(1.0 - v.uv.y * 0.65);
        wp.xyz = za_wind_sway(v.pos, wp.xyz, weight, u_draw_flags.y);
    }
    o.world_pos = wp.xyz;
    o.world_nrm = normalize(normal);
    o.pos = mul(u_view_proj, wp);
    o.uv = v.uv;
    o.color = v.color;
    o.light_uv = v.smooth_normal.xyz;
    o.ao = (float)v.meta.z * (1.0 / 255.0);
    return o;
}

// Keep deformation identical while dropping color-only interpolators.
struct PrepassVertex {
    float4 pos : SV_POSITION;
    float3 world_nrm : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

PrepassVertex vs_prepass(StaticVSIn v, uint instance : SV_InstanceID) {
    VSOut vertex = vs_main(v, instance);
    PrepassVertex result = { vertex.pos, vertex.world_nrm, vertex.uv };
    return result;
}

// Static rooms use four independent short indices per vertex. Table entries
// preserve the original float and integer fields. The IA conversions for
// SNORM16/UNORM8 are performed here, without quantizing position or UV.
ByteAddressBuffer room_vertices : register(t12);
// R8G8B8A8_UNORM rounds each byte divided by 255 to nearest. Multiplying
// by the rounded float reciprocal differs for 126 out of 256 inputs.
// Repeating the byte three times gives the preceding 24-bit value, exactly
// one float below the required result for any nonzero byte.
float4 unpack_rgba8(uint value) {
    uint4 b = (value >> uint4(0,8,16,24)) & 255u;
    float4 below = (float4)(b * 65793u) * (1.0 / 16777216.0);
    return asfloat(asuint(below) + min(b,1u));
}

VSOut vs_room(uint4 key : POSITION) {
    uint n = (uint)u_extra.x + key.y*20;
    float3 pos = asfloat(room_vertices.Load3(key.x*12));
    float3 normal = asfloat(room_vertices.Load3(n));
    uint2 light = room_vertices.Load2(n+12);
    int3 xyz = int3(light.x<<16,light.x,light.y<<16)>>16;
    uint2 paint = room_vertices.Load2((uint)u_extra.w + key.w*8);
    float4 wp = mul(u_model,float4(pos,1));
    VSOut o;
    o.world_pos = wp.xyz;
    o.pos = mul(u_view_proj,wp);
    o.world_nrm = normalize(mul((float3x3)u_model,normal));
    o.uv = asfloat(room_vertices.Load2((uint)u_extra.y + key.z*8));
    o.light_uv = max(-1.0, float3(xyz)*(1.0/32767.0));
    o.color = unpack_rgba8(paint.x);
    o.ao = (float)((paint.y>>16) & 255u) * (1.0/255.0);
    return o;
}

PrepassVertex vs_pre_room(uint4 key : POSITION) {
    VSOut vertex = vs_room(key);
    PrepassVertex result = { vertex.pos, vertex.world_nrm, vertex.uv };
    return result;
}

VSOut vs_packed_world(uint4 key : POSITION) {
    VSOut o;
    o.world_pos = asfloat(room_vertices.Load3(key.x*12));
    o.world_nrm = normalize(asfloat(room_vertices.Load3((uint)u_extra.x+key.y*20)));
    o.pos = mul(u_view_proj,float4(o.world_pos,1));
    o.uv = asfloat(room_vertices.Load2((uint)u_extra.y+key.z*8));
    o.light_uv = 0;
    uint2 paint = room_vertices.Load2((uint)u_extra.w+key.w*8);
    o.color = unpack_rgba8(paint.x);
    o.ao = (float)((paint.y>>16) & 255u) * (1.0/255.0);
    return o;
}

PrepassVertex vs_pre_packed_world(uint4 key : POSITION) {
    VSOut v = vs_packed_world(key);
    PrepassVertex result = { v.pos, v.world_nrm, float2(0,0) };
    return result;
}

// Most district batches are already in world space. Keep the two passes
// identical while excluding doors, the cabin and vegetation from this path.
VSOut vs_world(StaticVSIn v) {
    VSOut o;
    o.world_pos = v.pos;
    o.world_nrm = normalize(v.normal);
    o.pos = mul(u_view_proj, float4(v.pos, 1));
    o.uv = v.uv;
    o.color = v.color;
    o.light_uv = 0;
    o.ao = (float)v.meta.z * (1.0 / 255.0);
    return o;
}

PrepassVertex vs_pre_world(StaticVSIn v) {
    VSOut vertex = vs_world(v);
    PrepassVertex result = { vertex.pos, vertex.world_nrm, float2(0,0) };
    return result;
}

PrepassOut material_normal(PrepassVertex i) {
    PrepassOut o;
    float3 n = normalize(i.world_nrm);
    float mat_code = ZA_MATCODE_ENV;
    if (u_draw_flags.x == ZA_MAT_FOLIAGE) mat_code = ZA_MATCODE_FOLIAGE;
    else if (u_draw_flags.x == ZA_MAT_WATER) mat_code = ZA_MATCODE_WATER;
    else if (u_draw_flags.x == ZA_MAT_GLASS) mat_code = ZA_MATCODE_GLASS;
    else if (u_draw_flags.x == ZA_MAT_EMISSIVE) mat_code = ZA_MATCODE_WATER;
    if ((u_draw_flags.y & ZA_INST_INTERIOR) != 0u) mat_code = ZA_MATCODE_ROOM;
    o.normal_id = float4(n * 0.5 + 0.5, mat_code);
    return o;
}

[earlydepthstencil]
PrepassOut ps_pre_opaque(PrepassVertex i) {
    return material_normal(i);
}

PrepassOut ps_prepass(PrepassVertex i) {
    clip(g_albedo.Sample(g_samp_wrap, i.uv).a - 0.40);
    return material_normal(i);
}

// Layered alpine backdrop. Snow gathers on upward faces and breaks into
// narrow streaks along the ridges. No screen-space terms, so the marks stay put.
float3 alpine_terrain(float3 p, float3 n, float3 l, float gold, float dusk) {
    float2 uv = float2(p.x + p.z * 0.67, p.z - p.x * 0.34 + p.y * 0.63);
    float striation = za_noise2(uv * float2(0.35, 0.074) + p.y * 0.038);
    float crag = za_noise2(uv * 0.131) * 0.63 + za_noise2(uv * 0.34) * 0.37;
    float height = p.y + crag * 23.0 + n.y * 16.0 - 20.0;
    float slope = dot(n, l) + (crag - 0.5) * 0.68;
    float key = smoothstep(0.13, 0.26, slope);
    float snow = smoothstep(71.0, 75.0, height + 12.0 * striation);
    snow *= smoothstep(0.088, 0.124, n.y + crag * 0.33 - 0.083);
    float pine = 1.0 - smoothstep(14.0, 24.0, height);
    float3 stone = lerp(float3(0.104, 0.203, 0.392), float3(0.318, 0.437, 0.601), key);
    stone *= 0.72 + 0.24 * striation + 0.25 * crag;
    float3 cap = lerp(float3(0.359, 0.593, 1.02), float3(1.43, 1.52, 1.68), key);
    cap *= 0.77 + 0.16 * key + 0.15 * crag;
    float3 forest = lerp(float3(0.014, 0.124, 0.16), float3(0.083, 0.271, 0.203), key);
    float3 lit = lerp(lerp(stone, cap, snow), forest, pine);
    lit *= lerp(1, float3(1.37, 0.58, 0.47), gold);
    lit *= lerp(1, float3(0.19, 0.18, 0.41), dusk);
    float fog = lerp(0.55, 0.28, smoothstep(0, 125, p.y));
    return lerp(lit, u_fog_color.rgb, fog);
}

// The room bake encodes architectural bounce and occlusion in the vertex
// colors and AO channel. Local light stays anchored to the room when the
// sun sets. The window mask is independent of the warm lamp emission.
float3 room_light(VSOut i, float4 base, float3 n, float3 v, float gold, float dusk) {
    uint type = u_draw_flags.x;
    if (type == ZA_MAT_ARC) return base.rgb * (3.15 + .35 * dusk);
    if (type == ZA_MAT_EMISSIVE) return base.rgb * float3(2.42, 2.08, 1.73);
    if (type == ZA_MAT_NEON) return base.rgb * (1.36 + .63 * base.a);
    float3 key = normalize(float3(.39, .87, .31));
    float face = dot(n, key);
    float band = smoothstep(-.12, .06, face) * .32 + smoothstep(.60, .75, face) * .25;
    float3 tint = lerp(float3(.56, .55, .68), float3(1.19, 1.075, .99), band * 1.75);
    float3 evening = float3(1,1,1) + float3(.146,-.036,-.104)*gold
                                       + float3(-.081,-.142,-.117)*dusk;
    float3 light = tint * evening * (.47 + .86 * i.ao);
    float3 col = base.rgb * light;
    if (type == ZA_MAT_FACADE) {
        float3 window = lerp(float3(1.25, 1.41, 1.61), float3(1.86, .98, .51), gold);
        window = lerp(window, float3(.33, .55, 1.24), dusk);
        col += base.rgb * window * base.a;
    }
    if (type == ZA_MAT_METAL || type == ZA_MAT_GLASS) {
        float3 reflect_dir = reflect(-v, n);
        float glint = smoothstep(.69, .78, dot(reflect_dir, key));
        col += (.053 + base.rgb) * glint * .72;
    }
    float rim = 1.0 - saturate(dot(n,v));
    col += (.018 + .13 * base.rgb) * rim * rim;
    [branch] if ((u_draw_flags.y & ZA_INST_INTERIOR) && abs(i.light_uv.z) > .5) {
        float4 illumination = g_street_light.SampleLevel(g_samp_clamp, i.light_uv.xy, 0);
        float2 masks = i.light_uv.z > 0 ? illumination.rg : illumination.ba;
        float3 shadow = float3(.28,.29,.43);
        float3 daylight = lerp(float3(1.05,.90,.63), float3(1.37,.60,.24), gold);
        daylight = lerp(daylight, float3(.14,.28,.66), dusk);
        col *= lerp(1, shadow, masks.x) + masks.y * daylight;
    }
    if (n.y > .45) {
        col *= za_contact_disc_ao(i.world_pos, n, i.pos.xy);
        col *= lerp(.75, 1.0, za_sample_shadow(i.world_pos, n));
    }
    return col;
}

float4 shade_environment(VSOut i, bool world) {
    uint mat_type = u_draw_flags.x;
    float3 n = normalize(i.world_nrm);
    float3 v = normalize(u_cam_pos.xyz - i.world_pos);
    float3 l = normalize(u_sun_dir.xyz);
    float dusk = u_sky_zenith.w;
    float gold = u_sky_mid.w;

    [branch] if (mat_type == ZA_MAT_TERRAIN && (u_scene_flags & ZA_SCENE_ASTERFALL) != 0u)
        return float4(alpine_terrain(i.world_pos, n, l, gold, dusk), 1.0);

    float4 base = float4(za_srgb_to_linear(i.color.rgb), i.color.a) * u_tint;
    if (u_draw_flags.z != 0u) {
        float4 tex = (mat_type == ZA_MAT_SIGN) ? g_albedo.Sample(g_samp_clamp, i.uv) : g_albedo.Sample(g_samp_wrap, i.uv);
        if (!world && u_draw_flags.w != 0u) clip(tex.a - 0.40);
        base.rgb *= tex.rgb;
        base.a *= tex.a;
    }

    [branch] if (!world && ((u_draw_flags.y & ZA_INST_INTERIOR) != 0u ||
                ((u_draw_flags.y & ZA_INST_DOORS) != 0u && u_inside)))
        return float4(room_light(i, base, n, v, gold, dusk), 1.0);

    float3 albedo = base.rgb;
    float ao = lerp(0.58, 1.0, i.ao);

    if (mat_type == ZA_MAT_ROAD) {
        float grain = za_noise2(i.world_pos.xz * 3.8);
        float detail_fade = 1.0 - smoothstep(18.0, 58.0, length(i.world_pos - u_cam_pos.xyz));
        albedo *= 1.0 + (grain - 0.5) * 0.025 * detail_fade;
        if ((u_scene_flags & ZA_SCENE_ASTERFALL) != 0u) {
            // The broad road tiles share a smaller periodic texture. Modulate
            // them in world space so the repeats break up across the street.
            float patch = za_noise2(i.world_pos.xz * 0.61);
            float fleck = za_noise2(i.world_pos.xz * 15.0);
            float wear = 0.144 * (patch - 0.45) + 0.12 * (fleck - 0.46) * detail_fade;
            albedo *= float3(1.0 + wear, 1.0 + wear * 0.85, 1.0 + wear * 0.65);
        }
    }

    float2 suv = i.pos.xy * u_viewport.zw;
    bool rt_on = u_rt_params.x > 0.5;
    // Glass and lamps replace the diffuse result completely. Keep these
    // material-uniform branches ahead of shadow, contact and GI sampling.
    float3 col;
    [branch] if (mat_type == ZA_MAT_ARC) {
        // Direction follows the UVs around the three-dimensional gate.
        float run = frac(i.uv.x * 2.0 - u_cam_pos.w * 0.24);
        float flare = pow(saturate(1.0 - abs(run * 2.0 - 1.0)), 4.0);
        col = albedo * (2.9 + flare * 4.1 + 1.4 * dusk);
    } else if (mat_type == ZA_MAT_NEON) {
        col = albedo * (1.0 + base.a * (0.25 + 1.35 * gold + 3.5 * dusk));
    } else if (mat_type == ZA_MAT_GLASS) {
        float3 refl = reflect(-v, n);
        refl.y = max(refl.y, 0.04);
        float3 sky_r = za_sky_gradient(refl);
        if (rt_on) {
            float4 rt_r = g_rt_refl.SampleLevel(g_samp_clamp, suv, 0);
            sky_r = lerp(sky_r, rt_r.rgb, rt_r.a * 0.85);
        }
        float gfres = lerp(0.32, 0.90, pow(1.0 - saturate(dot(n, v)), 2.5));
        float3 base_glass = lerp(float3(0.42, 0.62, 0.82), float3(0.46, 0.38, 0.56), dusk);
        float3 pane = lerp(base_glass, sky_r * 1.12, gfres);

        float diag = frac((i.world_pos.x + i.world_pos.z) * 0.22 + i.world_pos.y * 0.35);
        float sheen = smoothstep(0.18, 0.22, diag) * smoothstep(0.34, 0.30, diag) * 0.20
                    + smoothstep(0.40, 0.43, diag) * smoothstep(0.48, 0.45, diag) * 0.12;
        pane += lerp(float3(0.92, 0.97, 1.00), ZA_GOLD_SUN, gold * 0.7) * sheen * (1.0 - dusk * 0.65);

        float evening = saturate(gold * 0.55 + dusk * 1.0);
        float ground_shop = smoothstep(5.4, 3.6, i.world_pos.y);
        float upper_cell = za_hash21(float2(floor((i.world_pos.x + i.world_pos.z) * 0.32), floor(i.world_pos.y * 0.30)));
        float warm_lit = max(ground_shop * 0.92, step(0.42, upper_cell) * 0.80) * evening;
        // In Asterfall only upright panes look into lit rooms. The sloped
        // vehicle glazing picks up the sky and its own dark blue tint.
        if ((u_scene_flags & ZA_SCENE_ASTERFALL) && abs(n.y) > 0.15) {
            warm_lit = 0.0;
            pane *= lerp(albedo, 1.0, 0.23 + 0.24 * gfres);
        }
        float vertical_glow = lerp(0.75, 1.18, smoothstep(0.0, 1.0, frac(i.world_pos.y * 0.34)));
        pane = lerp(pane, ZA_DUSK_LAMP * vertical_glow * 1.28, warm_lit * 0.85);
        col = pane;
    } else if (mat_type == ZA_MAT_EMISSIVE) {
        float evening = lerp(0.58, 1.62, saturate(gold * 0.55 + dusk * 1.0));
        float3 glow_c = lerp(albedo, max(albedo, ZA_DUSK_LAMP), 0.45 * saturate(gold + dusk));
        col = glow_c * evening;
    } else {
        float ndl = dot(n, l);
        float char_sh = za_sample_shadow(i.world_pos, n);
        float rt_sh = rt_on ? g_rt_shadow.SampleLevel(g_samp_clamp, suv, 0).r : 1.0;
        float sh = min(char_sh, rt_sh);
        float key_band = smoothstep(-0.12, 0.18, ndl) * sh;
        [branch] if (mat_type == ZA_MAT_SIGN) {
            float sign_lit = lerp(0.85, 1.08, key_band);
            col = albedo * sign_lit + albedo * 0.18 * dusk;
        } else {
            float4 rt_ga = rt_on ? g_rt_gi_ao.SampleLevel(g_samp_clamp, suv, 0) : float4(0.0, 0.0, 0.0, 1.0);
            float contact = za_contact_disc_ao(i.world_pos, n, i.pos.xy);
            float occ = lerp(0.56, 1.0, min(rt_ga.a, contact));

            float3 lit_tint = u_sun_color.rgb * 1.12 + u_ambient_tint.rgb * 0.14;
            float3 shade_tint = lerp(u_shadow_tint.rgb, u_deep_tint.rgb, (1.0 - ao * occ) * 0.62);
            float hemi = n.y * 0.5 + 0.5;
            shade_tint += u_ambient_tint.rgb * hemi * (0.24 + 0.10 * dusk) * occ;

            [branch] if ((u_scene_flags & ZA_SCENE_ASTERFALL) != 0u) {
                // A second value step gives perpendicular walls distinct light
                // planes even when both face the sun. Warm eaves bounce upward.
                float face_gain = 0.61 + 0.35 * smoothstep(0.14, 0.53, ndl)
                                       + 0.20 * smoothstep(0.59, 0.94, ndl);
                lit_tint *= face_gain;
                shade_tint *= lerp(float3(0.82, 0.87, 0.97), float3(1,1,1), dusk);
                float eaves = smoothstep(0.1, 4.65, i.world_pos.y);
                ao *= lerp(0.91, 1.034, eaves + (1 - eaves) * saturate(n.y));
            }
            col = albedo * lerp(shade_tint, lit_tint, key_band) * ao * lerp(0.68, 1.0, occ);
            if (rt_on) col += albedo * rt_ga.rgb * (0.72 + 0.25 * dusk) * ao;

            float down_bounce = saturate(-n.y);
            col += albedo * u_bounce_tint.rgb * 0.14 * down_bounce;

            float fres = pow(1.0 - abs(dot(n, v)), 3.2);
            float3 rim_col = lerp(ZA_DAY_HORIZON, ZA_GOLD_BOUNCE, saturate(gold + dusk * 0.7));
            float rim_str = (mat_type == ZA_MAT_METAL) ? 0.28 : 0.11;
            col += rim_col * fres * rim_str * lerp(0.45, 1.0, key_band);

            if (mat_type == ZA_MAT_METAL) {
                float3 h = normalize(l + v);
                float spec = smoothstep(0.92, 0.96, dot(n, h)) * sh;
                col += u_sun_color.rgb * spec * 0.45;
            }
        }
    }

    [branch] if (mat_type == ZA_MAT_CURTAIN) {
        // The facade texture stores a per-room intensity. Keep the signs and
        // lighting variation attached to the building as the camera moves.
        float3 r = reflect(-v, n);
        float sky = saturate(r.y * 1.7 + 0.56);
        float w = i.world_pos.x + i.world_pos.z;
        float window = smoothstep(0.038, 0.11, base.a);
        float stripe = frac((w * 0.34 + i.world_pos.y + 2.4 * r.y) * 0.105);
        float streak = smoothstep(0.19, 0.21, stripe) * (1 - smoothstep(0.218, 0.38, stripe));
        float3 cool = lerp(u_sky_mid.rgb, u_sky_horizon.rgb, 1 - sky);
        float night = saturate(dusk + gold * 0.52);
        col *= 0.8 - night * 0.25;
        col += window * cool * (0.06 + sky * 0.29 + streak * 0.32) * (1 - dusk * 0.74);
        float3 room = lerp(float3(0.36, 0.81, 1.33), float3(1.55, 0.75, 0.22),
                           step(0.50, frac(base.a * 4.9)));
        col += room * pow(saturate(base.a), 2) * night * 1.47;
    }

    // The alpha channel is a lamp mask on opaque city facades. Lit rooms
    // retain the painted mullions, awnings and curtains in the atlas.
    [branch] if (mat_type == ZA_MAT_FACADE) {
        float2 bay = floor(i.uv * 4.0);
        float warmth = 0.38 + za_hash21(bay) * 0.40;
        float3 lamp = lerp(float3(0.31, 0.65, 1.0), float3(1.0, 0.51, 0.115), step(0.22, base.a));
        float strength = saturate(base.a) * saturate(gold * 0.48 + dusk);
        col += lamp * strength * (0.30 + 1.00 * warmth) * (0.45 + albedo.b);
    }

    [branch] if ((u_scene_flags & ZA_SCENE_ASTERFALL) && mat_type == ZA_MAT_ROAD && dusk > 0) {
        // Indirect light from the circular inlay on the granite platform.
        float2 delta = i.world_pos.xz - float2(0, 36.32);
        float radius = length(delta);
        float rim = saturate(1.0 - abs(radius - 7.3) * .55);
        float foot = saturate(1.0 - length(float2(abs(delta.x) - 4.65, delta.y)) * .205);
        col += float3(0.027, 0.36, 0.73) * (rim * rim * .43 + foot * foot) * albedo * dusk;
    }

    [branch] if ((u_scene_flags & ZA_SCENE_ASTERFALL) && i.world_pos.y < 26.5 &&
                 mat_type != ZA_MAT_ARC && mat_type != ZA_MAT_NEON && mat_type != ZA_MAT_EMISSIVE) {
        float2 uv = (i.world_pos.xz + float2(48, 64)) / float2(96, 160);
        float level = saturate((-18.0 - i.world_pos.z) * 0.0625) * 4.0;
        float inside = all(uv > 0) && all(uv < 1) ? 1.0 : 0.0;
        if (u_scene_flags & ZA_SCENE_ROOMS) {
            // The city core uses the original 8 texels/m. The next 768
            // rows cover all other streets, including the stepped terraces.
            if (inside) {
                uv.y = min(uv.y * .625, 1279.5 / 2048.0);
            } else {
                uv = (i.world_pos.xz + float2(192, 184)) / 384.0;
                inside = all(uv > 0) && all(uv < 1) ? 1.0 : 0.0;
                uv.y = max(.625 + .375 * uv.y, 1280.5 / 2048.0);
            }
            if (abs(i.world_pos.x) > 48 && i.world_pos.z <= -18) level = 4;
            if (abs(i.world_pos.x) >= 61 && i.world_pos.z < -42.28) {
                float row = (-42.28 - i.world_pos.z) / 12.8;
                level += 1.61 * min(11.0, floor(row) + saturate(frac(row) * (12.8 / 3.14)));
            }
        }
        float4 lighting = g_street_light.SampleLevel(g_samp_clamp, uv, 0);
        float height = max(0.0, i.world_pos.y - level);
        float up = saturate(n.y);
        float indirect = lerp(0.62, 0.96, up) * (1.0 - smoothstep(0.0, 1.7, height));
        float spill = (0.024 + 0.44 * gold + 1.23 * dusk) * (1.0 - smoothstep(1.0, 4.46, height));
        col *= 1.0 - (1.0 - lighting.a) * indirect * inside;
        col += lighting.rgb * (0.062 + albedo * .83) * spill * inside;
    }

    float min_floor = lerp(0.025, 0.036, dusk);
    col = max(col, albedo * min_floor * ao + u_deep_tint.rgb * 0.06 * dusk);

    col = za_apply_fog(col, i.world_pos, -v);
    return float4(col, 1.0);
}

[earlydepthstencil]
float4 ps_main(VSOut i) : SV_TARGET0 {
    return shade_environment(i, false);
}

[earlydepthstencil]
float4 ps_world(VSOut i) : SV_TARGET0 {
    return shade_environment(i, true);
}
