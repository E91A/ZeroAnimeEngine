#include "za_anim.h"
#include <ctype.h>

#define ZA_ANIM_CACHE_SLOTS 6u

typedef struct za_bone_roles {
    i16 hips;
    i16 spine;
    i16 chest;
    i16 neck;
    i16 head;
    i16 shoulder_l;
    i16 shoulder_r;
    i16 upper_arm_l;
    i16 upper_arm_r;
    i16 lower_arm_l;
    i16 lower_arm_r;
    i16 hand_l;
    i16 hand_r;
    i16 thigh_l;
    i16 thigh_r;
    i16 calf_l;
    i16 calf_r;
    i16 foot_l;
    i16 foot_r;
} za_bone_roles;

typedef struct za_anim_map_cache {
    u32 anim_idx;
    i16 anim_for_rig[ZA_MAX_BONES];
} za_anim_map_cache;

typedef struct za_anim_char_state {
    bool              initialized;
    bool              bind_arms_horizontal;
    u32               bone_count;
    i16               topo[ZA_MAX_BONES];
    u16               subtree_begin[ZA_MAX_BONES];
    u16               subtree_end[ZA_MAX_BONES];
    za_vec3           bind_mpos[ZA_MAX_BONES];
    za_bone_roles     roles;
    za_anim_map_cache cache[ZA_ANIM_CACHE_SLOTS];
    u32               cache_next;

    u32 cur_anim_idx;
    u32 prev_anim_idx;
    f32 cur_time;
    f32 prev_time;
    f32 fade_t;
    f32 fade_dur;

    f32 blink_timer;
    f32 blink_elapsed;
    bool blinking;
    bool double_blink_pending;

    f32 saccade_timer;
    f32 eye_yaw_target;
    f32 eye_pitch_target;

    f32 breath_rate;
    f32 sway_rate;
    f32 contra_sign;
    f32 rest_smile;
    f32 rest_blush;
    f32 talk_blush;
    f32 clock;
    u32 rng;
} za_anim_char_state;

static za_anim_char_state g_anim_states[ZA_MAX_CHARS];

static u32 rng_next(u32 *state) {
    u32 x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x ? x : 0x9E3779B9u;
    return *state;
}

static f32 rng_01(u32 *state) {
    return (f32)(rng_next(state) & 0x00FFFFFFu) / (f32)0x01000000u;
}

static f32 rng_range(u32 *state, f32 lo, f32 hi) {
    return lo + (hi - lo) * rng_01(state);
}

static bool name_eq_ci32(const char *a, const char *b) {
    for (int i = 0; i < 32; ++i) {
        u8 ca = (u8)a[i];
        u8 cb = (u8)b[i];
        if (tolower(ca) != tolower(cb)) return false;
        if (ca == '\0') return true;
    }
    return true;
}

static void name_lower32(char out[33], const char *src) {
    int i = 0;
    for (; i < 32 && src[i] != '\0'; ++i) {
        out[i] = (char)tolower((u8)src[i]);
    }
    out[i] = '\0';
}

static bool contains(const char *s, const char *sub) {
    return strstr(s, sub) != NULL;
}

static int detect_side(const char *low, f32 bind_x) {
    size_t n = strlen(low);
    if (contains(low, "left") || contains(low, "_l_") || contains(low, ".l.")) return -1;
    if (contains(low, "right") || contains(low, "_r_") || contains(low, ".r.")) return 1;
    if (n >= 2) {
        if ((low[n - 2] == '_' || low[n - 2] == '.' || low[n - 2] == '-') && low[n - 1] == 'l') return -1;
        if ((low[n - 2] == '_' || low[n - 2] == '.' || low[n - 2] == '-') && low[n - 1] == 'r') return 1;
        if (low[0] == 'l' && (low[1] == '_' || low[1] == '.' || low[1] == '-')) return -1;
        if (low[0] == 'r' && (low[1] == '_' || low[1] == '.' || low[1] == '-')) return 1;
    }
    if (bind_x < -0.02f) return -1;
    if (bind_x > 0.02f) return 1;
    return 0;
}

static void clear_roles(za_bone_roles *r) {
    r->hips = -1;
    r->spine = -1;
    r->chest = -1;
    r->neck = -1;
    r->head = -1;
    r->shoulder_l = -1;
    r->shoulder_r = -1;
    r->upper_arm_l = -1;
    r->upper_arm_r = -1;
    r->lower_arm_l = -1;
    r->lower_arm_r = -1;
    r->hand_l = -1;
    r->hand_r = -1;
    r->thigh_l = -1;
    r->thigh_r = -1;
    r->calf_l = -1;
    r->calf_r = -1;
    r->foot_l = -1;
    r->foot_r = -1;
}

/* Parent-first preorder makes every subtree a contiguous range. Build it
   once so procedural arm adjustments only touch the affected bones. */
static void visit_bone(za_anim_char_state *st, const za_rig_data *rig, u32 bone, u16 *cursor) {
    st->subtree_begin[bone] = *cursor;
    st->topo[(*cursor)++] = (i16)bone;
    for (u32 child = 0; child < st->bone_count; ++child) {
        if (rig->bones[child].parent == (i32)bone && st->subtree_begin[child] == UINT16_MAX)
            visit_bone(st, rig, child, cursor);
    }
    st->subtree_end[bone] = *cursor;
}

static void build_topo(za_anim_char_state *st, const za_rig_data *rig) {
    memset(st->subtree_begin, 0xFF, sizeof(st->subtree_begin));
    u16 cursor = 0;
    for (u32 i = 0; i < st->bone_count; ++i) {
        i32 p = rig->bones[i].parent;
        if (p < 0 || (u32)p >= st->bone_count || (u32)p == i) visit_bone(st, rig, i, &cursor);
    }
    for (u32 i = 0; i < st->bone_count; ++i) {
        if (st->subtree_begin[i] == UINT16_MAX) visit_bone(st, rig, i, &cursor);
    }
}

static void compute_bind_model_pos(const za_rig_data *rig, const i16 topo[ZA_MAX_BONES],
                                   za_vec3 bind_mpos[ZA_MAX_BONES]) {
    u32 n = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
    bool done[ZA_MAX_BONES] = { false };
    za_quat mrot[ZA_MAX_BONES];
    za_vec3 mscale[ZA_MAX_BONES];
    for (u32 t = 0; t < n; ++t) {
        u32 i = (u32)topo[t];
        const za_rig_bone *b = &rig->bones[i];
        za_vec3 lp = za_v3(b->bind_pos[0], b->bind_pos[1], b->bind_pos[2]);
        za_quat lr = za_quat_norm((za_quat){ b->bind_rot[0], b->bind_rot[1], b->bind_rot[2], b->bind_rot[3] });
        za_vec3 ls = za_v3(b->bind_scale[0], b->bind_scale[1], b->bind_scale[2]);
        i32 p = b->parent;
        if (p >= 0 && (u32)p < n && done[p]) {
            bind_mpos[i] = za_v3_add(bind_mpos[p], za_quat_rotate(mrot[p], za_v3_mul(mscale[p], lp)));
            mrot[i] = za_quat_norm(za_quat_mul(mrot[p], lr));
            mscale[i] = za_v3_mul(mscale[p], ls);
        } else {
            bind_mpos[i] = lp;
            mrot[i] = lr;
            mscale[i] = ls;
        }
        done[i] = true;
    }
}

static void detect_roles(const za_rig_data *rig, const za_vec3 bind_mpos[ZA_MAX_BONES], za_bone_roles *r) {
    clear_roles(r);
    u32 n = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
    for (u32 i = 0; i < n; ++i) {
        char low[33];
        name_lower32(low, rig->bones[i].name);
        int side = detect_side(low, bind_mpos[i].x);
        i16 idx = (i16)i;

        if (r->hips < 0 && (contains(low, "hips") || contains(low, "pelvis"))) {
            r->hips = idx;
        } else if (r->head < 0 && contains(low, "head") && !contains(low, "top") && !contains(low, "end")) {
            r->head = idx;
        } else if (r->neck < 0 && contains(low, "neck")) {
            r->neck = idx;
        } else if (contains(low, "upper_chest") || contains(low, "upperchest") ||
                   contains(low, "chest") || contains(low, "spine2") || contains(low, "spine_02")) {
            if (r->chest < 0) r->chest = idx;
        } else if (r->spine < 0 && contains(low, "spine")) {
            r->spine = idx;
        } else if (contains(low, "clavicle") || contains(low, "shoulder")) {
            if (side < 0 && r->shoulder_l < 0) r->shoulder_l = idx;
            else if (side > 0 && r->shoulder_r < 0) r->shoulder_r = idx;
        } else if (contains(low, "upper_arm") || contains(low, "upperarm") || contains(low, "arm_upper")) {
            if (side < 0 && r->upper_arm_l < 0) r->upper_arm_l = idx;
            else if (side > 0 && r->upper_arm_r < 0) r->upper_arm_r = idx;
        } else if (contains(low, "lower_arm") || contains(low, "lowerarm") || contains(low, "forearm")) {
            if (side < 0 && r->lower_arm_l < 0) r->lower_arm_l = idx;
            else if (side > 0 && r->lower_arm_r < 0) r->lower_arm_r = idx;
        } else if (contains(low, "hand") || contains(low, "wrist")) {
            if (!contains(low, "finger") && !contains(low, "thumb") && !contains(low, "index") &&
                !contains(low, "middle") && !contains(low, "ring") && !contains(low, "pinky")) {
                if (side < 0 && r->hand_l < 0) r->hand_l = idx;
                else if (side > 0 && r->hand_r < 0) r->hand_r = idx;
            }
        } else if (contains(low, "thigh") || contains(low, "upper_leg") || contains(low, "upperleg") || contains(low, "upleg")) {
            if (side < 0 && r->thigh_l < 0) r->thigh_l = idx;
            else if (side > 0 && r->thigh_r < 0) r->thigh_r = idx;
        } else if (contains(low, "calf") || contains(low, "shin") || contains(low, "lower_leg") || contains(low, "lowerleg")) {
            if (side < 0 && r->calf_l < 0) r->calf_l = idx;
            else if (side > 0 && r->calf_r < 0) r->calf_r = idx;
        } else if (contains(low, "foot") || contains(low, "ankle")) {
            if (!contains(low, "toe")) {
                if (side < 0 && r->foot_l < 0) r->foot_l = idx;
                else if (side > 0 && r->foot_r < 0) r->foot_r = idx;
            }
        }
    }
}

static void build_anim_map(const za_rig_data *rig, const za_anim_data *anim, i16 out_map[ZA_MAX_BONES]) {
    u32 rcount = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
    u32 acount = anim->header->bone_count;
    for (u32 r = 0; r < rcount; ++r) {
        out_map[r] = -1;
        for (u32 a = 0; a < acount; ++a) {
            if (name_eq_ci32(rig->bones[r].name, anim->bone_names[a])) {
                out_map[r] = (i16)a;
                break;
            }
        }
    }
}

static const i16 *get_or_build_map(za_anim_char_state *st, const za_scene *scene,
                                   const za_rig_data *rig, u32 anim_idx) {
    if (anim_idx >= scene->anim_count) return NULL;
    for (u32 i = 0; i < ZA_ANIM_CACHE_SLOTS; ++i) {
        if (st->cache[i].anim_idx == anim_idx) return st->cache[i].anim_for_rig;
    }
    u32 slot = st->cache_next % ZA_ANIM_CACHE_SLOTS;
    st->cache_next = (slot + 1u) % ZA_ANIM_CACHE_SLOTS;
    st->cache[slot].anim_idx = anim_idx;
    build_anim_map(rig, &scene->anims[anim_idx], st->cache[slot].anim_for_rig);
    return st->cache[slot].anim_for_rig;
}

static void sample_clip_pose(const za_rig_data *rig, const za_anim_data *anim, const i16 *map,
                             f32 time_sec, za_vec3 out_pos[ZA_MAX_BONES],
                             za_quat out_rot[ZA_MAX_BONES], za_vec3 out_scale[ZA_MAX_BONES],
                             za_face_frame *out_face, bool *out_has_face) {
    /* A null rig advances the face channel only. */
    u32 rcount = rig ? ZA_MIN(rig->header->bone_count, ZA_MAX_BONES) : 0;
    u32 fc = anim->header->frame_count;
    u32 bc = anim->header->bone_count;
    bool loop = (anim->header->flags & ZA_ANIM_FLAG_LOOP) != 0u;
    f32 fps = anim->header->fps > 1e-3f ? anim->header->fps : 30.0f;

    u32 f0 = 0, f1 = 0;
    f32 alpha = 0.0f;
    if (fc > 1u) {
        f32 fpos = time_sec * fps;
        if (loop) {
            f32 span = (f32)fc;
            fpos = fmodf(fpos, span);
            if (fpos < 0.0f) fpos += span;
            f0 = (u32)fpos % fc;
            f1 = (f0 + 1u) % fc;
            alpha = fpos - floorf(fpos);
        } else {
            f32 maxf = (f32)(fc - 1u);
            fpos = za_clampf(fpos, 0.0f, maxf);
            f0 = (u32)fpos;
            f1 = f0 + 1u < fc ? f0 + 1u : f0;
            alpha = fpos - (f32)f0;
        }
    }

    const za_trs *row0 = anim->frames + (size_t)f0 * bc;
    const za_trs *row1 = anim->frames + (size_t)f1 * bc;
    for (u32 r = 0; r < rcount; ++r) {
        i16 ai = map ? map[r] : -1;
        if (ai >= 0 && (u32)ai < bc && fc > 0u) {
            const za_trs *k0 = &row0[ai];
            const za_trs *k1 = &row1[ai];
            za_vec3 p0 = za_v3(k0->pos[0], k0->pos[1], k0->pos[2]);
            za_vec3 p1 = za_v3(k1->pos[0], k1->pos[1], k1->pos[2]);
            za_quat q0 = za_quat_norm((za_quat){ k0->rot[0], k0->rot[1], k0->rot[2], k0->rot[3] });
            za_quat q1 = za_quat_norm((za_quat){ k1->rot[0], k1->rot[1], k1->rot[2], k1->rot[3] });
            za_vec3 s0 = za_v3(k0->scale[0], k0->scale[1], k0->scale[2]);
            za_vec3 s1 = za_v3(k1->scale[0], k1->scale[1], k1->scale[2]);
            out_pos[r] = za_v3_lerp(p0, p1, alpha);
            out_rot[r] = za_quat_slerp(q0, q1, alpha);
            out_scale[r] = za_v3_lerp(s0, s1, alpha);
        } else {
            const za_rig_bone *b = &rig->bones[r];
            out_pos[r] = za_v3(b->bind_pos[0], b->bind_pos[1], b->bind_pos[2]);
            out_rot[r] = za_quat_norm((za_quat){ b->bind_rot[0], b->bind_rot[1], b->bind_rot[2], b->bind_rot[3] });
            out_scale[r] = za_v3(b->bind_scale[0], b->bind_scale[1], b->bind_scale[2]);
        }
    }

    if ((anim->header->flags & ZA_ANIM_FLAG_HAS_FACE) && anim->face_frames && fc > 0u) {
        const za_face_frame *ff0 = &anim->face_frames[f0];
        const za_face_frame *ff1 = &anim->face_frames[f1];
        out_face->blink = za_lerp(ff0->blink, ff1->blink, alpha);
        out_face->smile = za_lerp(ff0->smile, ff1->smile, alpha);
        out_face->mouth_open = za_lerp(ff0->mouth_open, ff1->mouth_open, alpha);
        out_face->blush = za_lerp(ff0->blush, ff1->blush, alpha);
        *out_has_face = true;
    } else {
        *out_has_face = false;
    }
}

static void fill_bind_pose(const za_rig_data *rig, za_vec3 out_pos[ZA_MAX_BONES],
                           za_quat out_rot[ZA_MAX_BONES], za_vec3 out_scale[ZA_MAX_BONES]) {
    u32 rcount = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
    for (u32 r = 0; r < rcount; ++r) {
        const za_rig_bone *b = &rig->bones[r];
        out_pos[r] = za_v3(b->bind_pos[0], b->bind_pos[1], b->bind_pos[2]);
        out_rot[r] = za_quat_norm((za_quat){ b->bind_rot[0], b->bind_rot[1], b->bind_rot[2], b->bind_rot[3] });
        out_scale[r] = za_v3(b->bind_scale[0], b->bind_scale[1], b->bind_scale[2]);
    }
}

static void rotate_subtree(const za_anim_char_state *st, u32 root, za_quat dq,
                           za_vec3 mpos[ZA_MAX_BONES], za_quat mrot[ZA_MAX_BONES]) {
    za_vec3 pivot = mpos[root];
    for (u32 t = st->subtree_begin[root]; t < st->subtree_end[root]; ++t) {
        u32 i = (u32)st->topo[t];
        if (i != root) {
            mpos[i] = za_v3_add(pivot, za_quat_rotate(dq, za_v3_sub(mpos[i], pivot)));
        }
        mrot[i] = za_quat_norm(za_quat_mul(dq, mrot[i]));
    }
}

static void relax_idle_arm_flare(const za_anim_char_state *st, i16 upper_arm, i16 lower_arm, i16 hand,
                                 f32 hip_x, f32 target_flare, f32 weight,
                                 za_vec3 mpos[ZA_MAX_BONES], za_quat mrot[ZA_MAX_BONES]) {
    if (upper_arm < 0 || weight <= 0.01f) return;
    i16 tip = lower_arm >= 0 ? lower_arm : hand;
    if (tip < 0) return;

    za_vec3 sh = mpos[upper_arm];
    za_vec3 d = za_v3_sub(mpos[tip], sh);
    if (d.y > -0.10f || fabsf(d.z) > 0.22f) return;

    f32 side = sh.x >= hip_x ? 1.0f : -1.0f;
    f32 flare = atan2f(d.x * side, -d.y);
    if (flare <= target_flare) return;

    f32 pull = ZA_MIN(flare - target_flare, 0.26f) * weight;
    if (pull > 0.002f) {
        za_quat dq = za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), -pull * side);
        rotate_subtree(st, (u32)upper_arm, dq, mpos, mrot);
    }
}

static void enforce_arm_clearance(const za_anim_char_state *st, i16 upper_arm, i16 hand,
                                  f32 hip_x, f32 hip_y, f32 hip_z, f32 garment_hw,
                                  za_vec3 mpos[ZA_MAX_BONES], za_quat mrot[ZA_MAX_BONES]) {
    if (upper_arm < 0 || hand < 0) return;
    za_vec3 sh = mpos[upper_arm];
    za_vec3 p = mpos[hand];
    if (p.y > hip_y + 0.14f || p.y < hip_y - 0.28f) return;
    if (fabsf(p.z - hip_z) > 0.16f) return;

    f32 side = sh.x >= hip_x ? 1.0f : -1.0f;
    f32 eff_hw = za_clampf(garment_hw, 0.12f, 0.185f);
    f32 lat = (p.x - hip_x) * side;
    f32 target = eff_hw + 0.008f;
    if (lat >= target) return;

    f32 dy = sh.y - p.y;
    if (dy <= 0.12f) return;

    f32 need_push = za_clampf(atan2f(target - lat, dy), 0.0f, 0.13f);
    if (need_push > 0.002f) {
        za_quat dq = za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), need_push * side);
        rotate_subtree(st, (u32)upper_arm, dq, mpos, mrot);
    }
}

static f32 advance_clip_time(const za_anim_data *anim, f32 t, f32 dt) {
    f32 fps = anim->header->fps > 1e-3f ? anim->header->fps : 30.0f;
    f32 dur = anim->header->frame_count > 1u ? (f32)(anim->header->frame_count) / fps : 0.0f;
    t += dt;
    if (dur > 1e-4f) {
        if (anim->header->flags & ZA_ANIM_FLAG_LOOP) {
            t = fmodf(t, dur);
            if (t < 0.0f) t += dur;
        } else {
            f32 max_t = (f32)(anim->header->frame_count - 1u) / fps;
            if (t > max_t) t = max_t;
        }
    }
    return t;
}

static void update_blink(za_anim_char_state *st, f32 dt, f32 *out_blink) {
    f32 b = 0.0f;
    if (!st->blinking) {
        st->blink_timer -= dt;
        if (st->blink_timer <= 0.0f) {
            st->blinking = true;
            st->blink_elapsed = 0.0f;
            st->double_blink_pending = !st->double_blink_pending && (rng_01(&st->rng) < 0.18f);
        }
    } else {
        st->blink_elapsed += dt;
        const f32 t_close = 0.055f;
        const f32 t_hold = 0.080f;
        const f32 t_open = 0.165f;
        if (st->blink_elapsed < t_close) {
            b = za_smoothstep(0.0f, t_close, st->blink_elapsed);
        } else if (st->blink_elapsed < t_hold) {
            b = 1.0f;
        } else if (st->blink_elapsed < t_open) {
            b = 1.0f - za_smoothstep(t_hold, t_open, st->blink_elapsed);
        } else {
            st->blinking = false;
            if (st->double_blink_pending) {
                st->double_blink_pending = false;
                st->blink_timer = 0.13f;
            } else {
                st->blink_timer = rng_range(&st->rng, 2.5f, 5.5f);
            }
        }
    }
    *out_blink = b;
}

static void update_saccades(za_anim_char_state *st, za_char_runtime *ch, bool talking, f32 dt) {
    st->saccade_timer -= dt;
    if (st->saccade_timer <= 0.0f) {
        if (talking) {
            st->eye_yaw_target = rng_range(&st->rng, -0.05f, 0.05f);
            st->eye_pitch_target = rng_range(&st->rng, -0.03f, 0.04f);
            st->saccade_timer = rng_range(&st->rng, 1.2f, 2.4f);
        } else if (rng_01(&st->rng) < 0.35f) {
            st->eye_yaw_target = 0.0f;
            st->eye_pitch_target = 0.0f;
            st->saccade_timer = rng_range(&st->rng, 1.6f, 3.4f);
        } else {
            st->eye_yaw_target = rng_range(&st->rng, -0.18f, 0.18f);
            st->eye_pitch_target = rng_range(&st->rng, -0.08f, 0.08f);
            st->saccade_timer = rng_range(&st->rng, 1.4f, 3.2f);
        }
    }
    ch->eye_yaw = za_damp(ch->eye_yaw, st->eye_yaw_target, 26.0f, dt);
    ch->eye_pitch = za_damp(ch->eye_pitch, st->eye_pitch_target, 26.0f, dt);
}

void za_anim_init_scene(za_scene *scene) {
    if (!scene || !scene->chars) return;

    u32 count = ZA_MIN(scene->char_count, ZA_MAX_CHARS);
    for (u32 ci = 0; ci < count; ++ci) {
        za_char_runtime *ch = &scene->chars[ci];
        za_anim_char_state *st = &g_anim_states[ci];
        memset(st, 0, sizeof(*st));
        st->rng = (ci + 1u) * 0x85EBCA6Bu ^ (ch->archetype + 1u) * 0xC2B2AE35u;
        rng_next(&st->rng);
        st->contra_sign = ((ch->archetype + ci) & 1u) ? -1.0f : 1.0f;
        st->breath_rate = rng_range(&st->rng, 0.21f, 0.27f);
        st->sway_rate = rng_range(&st->rng, 0.14f, 0.20f);
        st->blink_timer = rng_range(&st->rng, 1.0f, 4.4f);
        st->saccade_timer = rng_range(&st->rng, 0.7f, 2.5f);
        st->rest_smile = 0.14f + 0.06f * (f32)(ch->archetype % 3u);
        st->rest_blush = 0.08f + 0.04f * (f32)(ch->archetype % 3u);
        st->talk_blush = 0.34f + 0.05f * (f32)(ch->archetype % 2u);
        st->cur_anim_idx = ch->active_anim_idx;
        st->prev_anim_idx = ZA_INVALID_INDEX;
        st->fade_t = 1.0f;
        st->fade_dur = 0.22f;
        st->clock = ch->phase_offset;

        for (u32 s = 0; s < ZA_ANIM_CACHE_SLOTS; ++s) st->cache[s].anim_idx = ZA_INVALID_INDEX;
        clear_roles(&st->roles);

        if (ch->rig_idx < scene->rig_count) {
            const za_rig_data *rig = &scene->rigs[ch->rig_idx];
            st->bone_count = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
            ch->bone_count = st->bone_count;
            build_topo(st, rig);
            compute_bind_model_pos(rig, st->topo, st->bind_mpos);
            detect_roles(rig, st->bind_mpos, &st->roles);

            if (st->roles.upper_arm_l >= 0 && st->roles.hand_l >= 0) {
                za_vec3 d = za_v3_sub(st->bind_mpos[st->roles.hand_l], st->bind_mpos[st->roles.upper_arm_l]);
                if (fabsf(d.x) > 0.24f && fabsf(d.y) < 0.22f) st->bind_arms_horizontal = true;
            } else if (st->roles.upper_arm_r >= 0 && st->roles.hand_r >= 0) {
                za_vec3 d = za_v3_sub(st->bind_mpos[st->roles.hand_r], st->bind_mpos[st->roles.upper_arm_r]);
                if (fabsf(d.x) > 0.24f && fabsf(d.y) < 0.22f) st->bind_arms_horizontal = true;
            }

            u32 slots[5] = {
                ch->idle_anim_idx, ch->walk_anim_idx, ch->run_anim_idx,
                ch->wave_anim_idx, ch->talk_anim_idx
            };
            for (u32 k = 0; k < 5u; ++k) {
                if (slots[k] < scene->anim_count) (void)get_or_build_map(st, scene, rig, slots[k]);
            }
        }
        st->initialized = true;
    }

    za_anim_update_scene(scene, 0.0f, ZA_INVALID_INDEX);
}

void za_anim_force_pose(za_scene *scene, u32 char_idx, u32 anim_idx, f32 time_sec) {
    if (!scene || !scene->chars || char_idx >= ZA_MIN(scene->char_count, ZA_MAX_CHARS)) return;
    za_char_runtime *ch = &scene->chars[char_idx];
    if (anim_idx == ZA_INVALID_INDEX) {
        ch->role_flags &= ~ZA_CHAR_POSE_LOCK;
        return;
    }
    if (anim_idx >= scene->anim_count) return;
    ch->role_flags |= ZA_CHAR_POSE_LOCK;
    ch->active_anim_idx = anim_idx;
    ch->anim_time = time_sec < 0.0f ? 0.0f : time_sec;
    za_anim_update_scene(scene, 0.0f, ZA_INVALID_INDEX);
}

void za_anim_update_scene(za_scene *scene, f32 dt, u32 talking_char_idx) {
    if (!scene || !scene->chars) return;
    if (dt < 0.0f) dt = 0.0f;

    for (u32 j = 0; j < scene->active_count; ++j) {
        u32 ci = scene->active_chars[j];
        za_char_runtime *ch = &scene->chars[ci];
        za_anim_char_state *st = &g_anim_states[ci];
        if (!st->initialized) continue;

        st->clock += dt;
        bool talking = (ci == talking_char_idx);

        za_quat w_yaw = za_quat_axis_angle(za_v3(0.0f, 1.0f, 0.0f), ch->yaw);
        za_quat w_lean = za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), ch->lean);
        ch->world = za_mat4_from_trs(ch->pos, za_quat_mul(w_yaw, w_lean), za_v3(1.0f, 1.0f, 1.0f));

        f32 proc_blink = 0.0f;
        update_blink(st, dt, &proc_blink);
        update_saccades(st, ch, talking, dt);

        if (ch->rig_idx >= scene->rig_count) continue;
        const za_rig_data *rig = &scene->rigs[ch->rig_idx];
        u32 bc = ZA_MIN(rig->header->bone_count, ZA_MAX_BONES);
        if (bc == 0u) continue;
        ch->bone_count = bc;

        bool pose_locked = (ch->role_flags & ZA_CHAR_POSE_LOCK) != 0u;
        if (pose_locked) {
            st->cur_anim_idx = ch->active_anim_idx;
            st->prev_anim_idx = ZA_INVALID_INDEX;
            st->cur_time = ch->anim_time < 0.0f ? 0.0f : ch->anim_time;
            st->fade_t = st->fade_dur;
        } else if (ch->active_anim_idx != st->cur_anim_idx) {
            st->prev_anim_idx = st->cur_anim_idx;
            st->prev_time = st->cur_time;
            st->cur_anim_idx = ch->active_anim_idx;
            st->cur_time = 0.0f;
            st->fade_t = 0.0f;
        }

        f32 rate = 1.0f;
        if (ch->active_anim_idx == ch->walk_anim_idx && ch->walk_anim_idx < scene->anim_count) {
            rate = za_clampf(ch->speed / 2.6f, 0.75f, 1.35f);
        } else if (ch->active_anim_idx == ch->run_anim_idx && ch->run_anim_idx < scene->anim_count) {
            rate = za_clampf(ch->speed / 5.2f, 0.80f, 1.30f);
        }

        if (!pose_locked && st->cur_anim_idx < scene->anim_count) {
            st->cur_time = advance_clip_time(&scene->anims[st->cur_anim_idx], st->cur_time, dt * rate);
        }
        if (st->prev_anim_idx < scene->anim_count && st->fade_t < st->fade_dur) {
            st->prev_time = advance_clip_time(&scene->anims[st->prev_anim_idx], st->prev_time, dt);
        }
        if (st->fade_t < st->fade_dur) {
            st->fade_t = ZA_MIN(st->fade_t + dt, st->fade_dur);
        }
        ch->anim_time = st->cur_time;

        za_vec3 lpos[ZA_MAX_BONES];
        za_quat lrot[ZA_MAX_BONES];
        za_vec3 lscale[ZA_MAX_BONES];
        za_face_frame face = { 0.0f, st->rest_smile, 0.0f, st->rest_blush };
        bool has_face = false;
        bool has_cur_clip = (st->cur_anim_idx < scene->anim_count);

        const za_rig_data *pose = dt == 0.f || za_scene_needs_pose(scene, ci) ? rig : NULL;
        if (has_cur_clip) {
            const i16 *map = get_or_build_map(st, scene, rig, st->cur_anim_idx);
            sample_clip_pose(pose, &scene->anims[st->cur_anim_idx], map, st->cur_time,
                             lpos, lrot, lscale, &face, &has_face);
        } else if (pose) {
            fill_bind_pose(rig, lpos, lrot, lscale);
        }

        if (st->prev_anim_idx < scene->anim_count && st->fade_t < st->fade_dur) {
            za_vec3 ppos[ZA_MAX_BONES];
            za_quat prot[ZA_MAX_BONES];
            za_vec3 pscale[ZA_MAX_BONES];
            za_face_frame pface = { 0.0f, st->rest_smile, 0.0f, st->rest_blush };
            bool phf = false;
            const i16 *pmap = get_or_build_map(st, scene, rig, st->prev_anim_idx);
            sample_clip_pose(pose, &scene->anims[st->prev_anim_idx], pmap, st->prev_time,
                             ppos, prot, pscale, &pface, &phf);
            f32 w = za_smoothstep(0.0f, 1.0f, st->fade_t / st->fade_dur);
            for (u32 b = 0; pose && b < bc; ++b) {
                lpos[b] = za_v3_lerp(ppos[b], lpos[b], w);
                lrot[b] = za_quat_slerp(prot[b], lrot[b], w);
                lscale[b] = za_v3_lerp(pscale[b], lscale[b], w);
            }
            if (phf && has_face) {
                face.blink = za_lerp(pface.blink, face.blink, w);
                face.smile = za_lerp(pface.smile, face.smile, w);
                face.mouth_open = za_lerp(pface.mouth_open, face.mouth_open, w);
                face.blush = za_lerp(pface.blush, face.blush, w);
            }
        }

        f32 idle_w = 1.0f;
        if (has_cur_clip) {
            if (st->cur_anim_idx == ch->walk_anim_idx || st->cur_anim_idx == ch->run_anim_idx) idle_w = 0.08f;
            else if (st->cur_anim_idx == ch->wave_anim_idx) idle_w = 0.25f;
            else if (st->cur_anim_idx == ch->talk_anim_idx) idle_w = 0.45f;
        }

        f32 breath = sinf(st->clock * ZA_TAU * st->breath_rate);
        f32 sway = sinf(st->clock * ZA_TAU * st->sway_rate);
        f32 sign = st->contra_sign;

        f32 talk_nod = talking ? sinf(st->clock * 5.2f) * 0.045f + sinf(st->clock * 2.1f) * 0.025f : 0.0f;
        f32 talk_turn = talking ? sinf(st->clock * 1.45f) * 0.055f : 0.0f;
        f32 mouth_wave = 0.0f;
        if (talking) {
            f32 s1 = sinf(st->clock * 11.3f) * 0.5f + 0.5f;
            f32 s2 = sinf(st->clock * 6.7f + 0.9f) * 0.5f + 0.5f;
            f32 gate = za_smoothstep(0.18f, 0.55f, sinf(st->clock * 2.0f) * 0.5f + 0.5f);
            mouth_wave = za_clampf((s1 * 0.65f + s2 * 0.35f) * gate * 0.88f, 0.0f, 1.0f);
        }

        ch->blink = za_clampf(ZA_MAX(has_face ? face.blink : 0.0f, proc_blink), 0.0f, 1.0f);
        f32 smile_t = talking ? ZA_MAX(st->rest_smile + 0.28f, has_face ? face.smile : 0.0f)
                              : (has_face ? face.smile : st->rest_smile);
        ch->smile = za_damp(ch->smile, za_clampf(smile_t, 0.0f, 1.0f), 8.0f, dt);
        f32 mouth_t = talking ? ZA_MAX(mouth_wave, has_face ? face.mouth_open : 0.0f)
                              : (has_face ? face.mouth_open : 0.0f);
        if (talking && scene->voiced) mouth_t=scene->speech_level;
        ch->mouth_open = za_damp(ch->mouth_open, za_clampf(mouth_t, 0.0f, 1.0f), 18.0f, dt);
        f32 blush_t = talking ? ZA_MAX(st->talk_blush, has_face ? face.blush : 0.0f)
                              : (has_face ? face.blush : st->rest_blush);
        ch->blush = za_damp(ch->blush, za_clampf(blush_t, 0.0f, 1.0f), 3.5f, dt);

        if (!pose) continue;
        za_quat q_hips = za_quat_mul(
            za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), idle_w * (0.016f * sign + sway * 0.005f)),
            za_quat_axis_angle(za_v3(0.0f, 1.0f, 0.0f), idle_w * (-0.022f * sign)));
        za_quat q_spine = za_quat_mul(
            za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), idle_w * (-0.012f * sign - sway * 0.004f)),
            za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), breath * 0.014f * (0.35f + 0.65f * idle_w)));
        za_quat q_chest = za_quat_mul(
            za_quat_axis_angle(za_v3(0.0f, 1.0f, 0.0f), idle_w * (0.028f * sign) + (talking ? talk_turn * 0.35f : 0.0f)),
            za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), breath * 0.018f));
        za_quat q_neck = za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), idle_w * -0.012f + breath * -0.008f);
        za_quat q_head = za_quat_mul(
            za_quat_axis_angle(za_v3(0.0f, 1.0f, 0.0f), idle_w * sway * 0.022f + talk_turn),
            za_quat_mul(
                za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), idle_w * (0.042f * sign + sway * 0.010f)),
                za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), talk_nod)));
        za_quat q_sh_l = za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), breath * -0.014f);
        za_quat q_sh_r = za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), breath * 0.014f);

        za_vec3 mpos[ZA_MAX_BONES];
        za_quat mrot[ZA_MAX_BONES];
        za_vec3 mscale[ZA_MAX_BONES];
        bool    done[ZA_MAX_BONES];
        memset(done, 0, sizeof(done));
        const za_bone_roles *ro = &st->roles;

        for (u32 t = 0; t < bc; ++t) {
            u32 b = (u32)st->topo[t];
            i32 p = rig->bones[b].parent;
            if (p >= 0 && (u32)p < bc && (u32)p != b && done[p]) {
                mpos[b] = za_v3_add(mpos[p], za_quat_rotate(mrot[p], za_v3_mul(mscale[p], lpos[b])));
                mrot[b] = za_quat_norm(za_quat_mul(mrot[p], lrot[b]));
                mscale[b] = za_v3_mul(mscale[p], lscale[b]);
            } else {
                mpos[b] = lpos[b];
                mrot[b] = lrot[b];
                mscale[b] = lscale[b];
            }
            done[b] = true;

            if ((i16)b == ro->hips) {
                mpos[b].x += idle_w * (0.008f * sign + sway * 0.003f);
                mpos[b].y += idle_w * (breath * 0.004f);
                mrot[b] = za_quat_norm(za_quat_mul(q_hips, mrot[b]));
            } else if ((i16)b == ro->spine) {
                mrot[b] = za_quat_norm(za_quat_mul(q_spine, mrot[b]));
            } else if ((i16)b == ro->chest) {
                mrot[b] = za_quat_norm(za_quat_mul(q_chest, mrot[b]));
            } else if ((i16)b == ro->neck) {
                mrot[b] = za_quat_norm(za_quat_mul(q_neck, mrot[b]));
            } else if ((i16)b == ro->head) {
                mrot[b] = za_quat_norm(za_quat_mul(q_head, mrot[b]));
            } else if ((i16)b == ro->shoulder_l) {
                mrot[b] = za_quat_norm(za_quat_mul(q_sh_l, mrot[b]));
            } else if ((i16)b == ro->shoulder_r) {
                mrot[b] = za_quat_norm(za_quat_mul(q_sh_r, mrot[b]));
            }
        }

        f32 hip_x = ro->hips >= 0 ? mpos[ro->hips].x : 0.0f;
        f32 hip_y = ro->hips >= 0 ? mpos[ro->hips].y : (rig->header->height * 0.52f);
        f32 hip_z = ro->hips >= 0 ? mpos[ro->hips].z : 0.0f;
        f32 garment_hw = rig->header->garment_half_width > 0.02f ? rig->header->garment_half_width : 0.155f;

        if (!has_cur_clip && st->bind_arms_horizontal) {
            if (ro->upper_arm_l >= 0) {
                f32 side = mpos[ro->upper_arm_l].x >= hip_x ? 1.0f : -1.0f;
                rotate_subtree(st, (u32)ro->upper_arm_l,
                               za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), -1.42f * side), mpos, mrot);
            }
            if (ro->upper_arm_r >= 0) {
                f32 side = mpos[ro->upper_arm_r].x >= hip_x ? 1.0f : -1.0f;
                rotate_subtree(st, (u32)ro->upper_arm_r,
                               za_quat_axis_angle(za_v3(0.0f, 0.0f, 1.0f), -1.42f * side), mpos, mrot);
            }
            if (ro->lower_arm_l >= 0) {
                rotate_subtree(st, (u32)ro->lower_arm_l,
                               za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), 0.26f), mpos, mrot);
            }
            if (ro->lower_arm_r >= 0) {
                rotate_subtree(st, (u32)ro->lower_arm_r,
                               za_quat_axis_angle(za_v3(1.0f, 0.0f, 0.0f), 0.26f), mpos, mrot);
            }
        }

        f32 flare_w = za_smoothstep(0.25f, 0.90f, idle_w);
        f32 target_l = sign > 0.0f ? 0.10f : 0.13f;
        f32 target_r = sign > 0.0f ? 0.13f : 0.10f;
        relax_idle_arm_flare(st, ro->upper_arm_l, ro->lower_arm_l, ro->hand_l,
                             hip_x, target_l, flare_w, mpos, mrot);
        relax_idle_arm_flare(st, ro->upper_arm_r, ro->lower_arm_r, ro->hand_r,
                             hip_x, target_r, flare_w, mpos, mrot);

        enforce_arm_clearance(st, ro->upper_arm_l, ro->hand_l,
                              hip_x, hip_y, hip_z, garment_hw, mpos, mrot);
        enforce_arm_clearance(st, ro->upper_arm_r, ro->hand_r,
                              hip_x, hip_y, hip_z, garment_hw, mpos, mrot);

        for (u32 b = 0; b < bc; ++b) {
            za_mat4 m_model = za_mat4_from_trs(mpos[b], mrot[b], mscale[b]);
            za_mat4 inv_bind;
            memcpy(inv_bind.m, rig->bones[b].inv_bind, sizeof(inv_bind.m));
            ch->bone_mats[b] = za_mat4_mul(m_model, inv_bind);
        }
    }
}
