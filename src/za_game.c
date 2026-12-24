#include "za_game.h"
#include "za_audio.h"

#define ZA_MENU_COUNT 5u
#define ZA_MAX_DLG_LINES 8u

struct za_game {
    za_app_mode mode;
    za_app_mode help_return_mode;
    za_mood     mood;
    u32         menu_index;
    za_directory directory;
    bool        show_perf;
    bool        free_cam;
    bool        first_person;
    bool        camera_close;
    bool        cam_override;
    u32         photo_view; /* One-based camera index, zero for normal orbit. */

    za_vec3 player_vel;
    f32     player_vy;
    bool    grounded;
    f32     stride_phase;
    f32     prev_yaw;

    f32     cam_yaw;
    f32     cam_pitch;
    f32     cam_dist;
    za_vec3 cam_eye_cur;
    za_vec3 cam_aim_cur;
    f32     cam_fov_cur;
    bool    cam_initialized;

    za_vec3 free_eye;
    f32     free_yaw;
    f32     free_pitch;

    za_vec3 ov_eye;
    za_vec3 ov_aim;
    f32     ov_fov;

    u32  near_npc_idx;
    u32  talking_npc_idx;
    char dlg_lines[ZA_MAX_DLG_LINES][128];
    u32  dlg_count;
    u32  dlg_index;

    f32  inj_fwd;
    f32  inj_right;
    bool inj_run;
    bool inj_interact;
    f32  inj_yaw_delta;
    f32  inj_timer;
    f32  time_sec;
};

static const char *g_fallback_lines[] = {
    "The sea breeze feels really gentle today.|Let's walk up toward the promenade before sunset.",
    "Nagisa's courtyard always looks calm after class.|Try pressing 2 or 3 to watch the light shift.",
    "I grabbed a cold cider from the vending machine.|The harbor lamps glow nicely once dusk rolls in."
};

static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1u;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void parse_dialogue(za_game *g, const za_char_runtime *npc, u32 idx) {
    const char *src = npc && npc->dialogue[0] ? npc->dialogue : g_fallback_lines[idx % ZA_ARRAY_LEN(g_fallback_lines)];
    g->dlg_count = 0u;
    g->dlg_index = 0u;
    const char *p = src;
    while (*p && g->dlg_count < ZA_MAX_DLG_LINES) {
        const char *bar = strchr(p, '|');
        size_t len = bar ? (size_t)(bar - p) : strlen(p);
        if (len >= sizeof(g->dlg_lines[0])) len = sizeof(g->dlg_lines[0]) - 1u;
        memcpy(g->dlg_lines[g->dlg_count], p, len);
        g->dlg_lines[g->dlg_count][len] = '\0';
        if (len > 0u) g->dlg_count++;
        if (!bar) break;
        p = bar + 1;
    }
    if (g->dlg_count == 0u) {
        copy_cstr(g->dlg_lines[0], sizeof(g->dlg_lines[0]), "Nice weather today, isn't it?");
        g->dlg_count = 1u;
    }
}

static bool has_title_cam(const za_scene *scene, za_mood mood, za_vec3 *eye, za_vec3 *aim, f32 *fov) {
    if (!scene || !scene->asset.header || !scene->asset.cameras) return false;
    u32 n = scene->asset.header->camera_count;
    i32 best = -1;
    for (u32 i = 0; i < n; ++i) {
        if (scene->asset.cameras[i].mood == (u32)mood) {
            best = (i32)i;
            break;
        }
    }
    if (best < 0 && n > 0u) best = 0;
    if (best < 0) return false;
    const za_scene_camera_desc *c = &scene->asset.cameras[best];
    *eye = za_v3(c->eye[0], c->eye[1], c->eye[2]);
    *aim = za_v3(c->aim[0], c->aim[1], c->aim[2]);
    *fov = c->fov_deg > 10.0f ? c->fov_deg : 34.0f;
    return true;
}

static za_vec3 yaw_forward(f32 yaw) {
    return za_v3(-sinf(yaw), 0.0f, -cosf(yaw));
}

static za_vec3 yaw_right(f32 yaw) {
    return za_v3(cosf(yaw), 0.0f, -sinf(yaw));
}

static za_vec3 camera_boom(const za_scene *scene, za_vec3 pivot, za_vec3 eye);

static u32 find_near_npc(const za_scene *scene, za_vec3 ppos, f32 max_dist) {
    u32 best = ZA_INVALID_INDEX;
    f32 best_d2 = max_dist * max_dist;
    for (u32 actor = 0; actor < scene->active_count; ++actor) {
        u32 i = scene->active_chars[actor];
        if (i == scene->player_idx) continue;
        const za_char_runtime *c = &scene->chars[i];
        if (c->role_flags != 0u && (c->role_flags & ZA_CHAR_NPC) == 0u) continue;
        f32 dx = c->pos.x - ppos.x;
        f32 dz = c->pos.z - ppos.z;
        f32 d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            if (fabsf(c->pos.y-ppos.y) > 1.42f ||
                za_scene_room_at(scene, ppos) != za_scene_room_at(scene, c->pos)) continue;
            if (c->role_flags & ZA_CHAR_HOST) {
                /* A low counter is fine. A full-height shelf blocks speech. */
                za_vec3 a = za_v3_add(ppos,za_v3(0,1.51f,0));
                za_vec3 b = za_v3_add(c->pos,za_v3(0,1.51f,0));
                if (za_v3_len_sq(za_v3_sub(camera_boom(scene,a,b),b))>.02f) continue;
            }
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

/* Walk an authored, unobstructed segment. A short wait at each end lets
   the turn finish before the next step. Conversation freezes the route clock. */
static void walk_segment(za_scene *scene, za_char_runtime *npc, u32 index, f32 dt) {
    const za_scene_char_desc *route = &scene->asset.chars[index];
    const f32 pause = 0.88f;
    if (!(route->walk_m > 0.0f && route->walk_m <= 500.0f &&
          route->walk_mps >= 0.1f && route->walk_mps <= 6.0f)) return;
    f32 leg = route->walk_m / route->walk_mps;
    f32 half_cycle = leg + pause;
    npc->route_time = fmodf(npc->route_time + dt, 2.0f * half_cycle);
    bool inbound = npc->route_time >= half_cycle;
    f32 t = npc->route_time - (inbound ? half_cycle : 0.0f);
    f32 travel = ZA_MIN(t * route->walk_mps, route->walk_m);
    if (inbound) travel = route->walk_m - travel;
    za_vec3 heading = yaw_forward(route->yaw);
    npc->pos.x = route->pos[0] + heading.x * travel;
    npc->pos.z = route->pos[2] + heading.z * travel;
    npc->pos.y = za_scene_sample_ground(scene, npc->pos.x, npc->pos.z, route->pos[1]);
    f32 turn = za_clampf((t - leg) / pause, 0.0f, 1.0f);
    f32 yaw = route->yaw + ZA_PI * ((inbound ? 1.0f : 0.0f) + turn * turn * (3.0f - 2.0f * turn));
    npc->yaw = za_lerp_angle(npc->yaw, yaw, 1.0f - expf(-13.0f * dt));
    if (t < leg && npc->walk_anim_idx < scene->anim_count) {
        npc->speed = route->walk_mps;
        npc->active_anim_idx = npc->walk_anim_idx;
    }
}

static void update_npc_behavior(za_game *g, za_scene *scene, za_vec3 ppos, f32 dt) {
    for (u32 actor = 0; actor < scene->active_count; ++actor) {
        u32 i = scene->active_chars[actor];
        if (i == scene->player_idx) continue;
        za_char_runtime *npc = &scene->chars[i];
        if ((npc->role_flags & ZA_CHAR_POSE_LOCK) != 0u) continue;
        f32 dx = ppos.x - npc->pos.x;
        f32 dz = ppos.z - npc->pos.z;
        f32 d = sqrtf(dx * dx + dz * dz);

        bool resident = (npc->role_flags & ZA_CHAR_RESIDENT) != 0u;
        if (resident) npc->speed = 0.0f;
        if (i == g->talking_npc_idx) {
            if (npc->talk_anim_idx < scene->anim_count) npc->active_anim_idx = npc->talk_anim_idx;
            else npc->active_anim_idx = npc->idle_anim_idx;
            f32 tyaw = atan2f(-dx, -dz);
            npc->yaw = za_lerp_angle(npc->yaw, tyaw, 1.0f - expf(-8.0f * dt));
        } else if (npc->role_flags & ZA_CHAR_HOST) {
            npc->active_anim_idx = npc->idle_anim_idx;
            f32 yaw = scene->asset.chars[i].yaw;
            if (d < 3.3f && fabsf(ppos.y-npc->pos.y)<1.24f && d>.2f)
                yaw = atan2f(-dx,-dz);
            npc->yaw = za_lerp_angle(npc->yaw, yaw, 1-expf(-5.4f*dt));
        } else if (d < (resident ? 2.15f : 3.9f) && npc->wave_anim_idx < scene->anim_count) {
            npc->active_anim_idx = npc->wave_anim_idx;
            f32 tyaw = atan2f(-dx, -dz);
            npc->yaw = za_lerp_angle(npc->yaw, tyaw, 1.0f - expf(-3.5f * dt));
        } else {
            npc->active_anim_idx = npc->idle_anim_idx;
            if (resident) walk_segment(scene, npc, i, dt);
        }
    }
}

/* Slide an orbiting camera in front of solid architecture. Use a short
   swept segment so a thin balcony or wall can't pop behind the eye. */
static za_vec3 camera_boom(const za_scene *scene, za_vec3 pivot, za_vec3 eye) {
    za_vec3 delta = za_v3_sub(eye, pivot);
    const f32 p[3] = { pivot.x, pivot.y, pivot.z };
    const f32 d[3] = { delta.x, delta.y, delta.z };
    f32 reach = 1.0f;
    f32 clearance = -1e6f;
    za_vec3 mid = za_v3_add(pivot, za_v3_scale(delta, .5f));
    za_neighbors nearby = za_scene_neighbors(scene, mid, .5f*za_v3_len(delta)+1.65f);
    for (u32 j = 0; j < nearby.count; ++j) {
        u32 i = nearby.ids ? nearby.ids[j] : j;
        const za_scene_collider *b = &scene->asset.colliders[i];
        if (b->flags & ZA_COLLIDER_PLAYER_ONLY) continue;
        if (b->flags & ZA_COLLIDER_RAILING) {
            /* Ease the camera above a parapet instead of pushing the eye
               into the player. Use the horizontal extent of the boom so
               the view stays clear as the eye moves over the water. */
            f32 gap = 0.0f;
            for (u32 k = 0; k < 3; k += 2) {
                f32 a = p[k] + .18f * d[k], z = p[k] + d[k];
                gap = ZA_MAX(gap, b->min[k] - ZA_MAX(a, z));
                gap = ZA_MAX(gap, ZA_MIN(a, z) - b->max[k]);
            }
            if (gap < 1.65f) {
                f32 w = 1.0f - za_smoothstep(.15f, 1.65f, gap);
                f32 floor = za_lerp(b->min[1] + .68f, b->max[1] + .41f, w);
                clearance = ZA_MAX(clearance, floor);
            }
            continue;
        }
        f32 lo = 0.0f, hi = reach;
        for (u32 k = 0; k < 3; ++k) {
            f32 a = b->min[k] - p[k] - 0.18f;
            f32 z = b->max[k] - p[k] + 0.18f;
            if (fabsf(d[k]) < 1e-6f) {
                if (a > 0.0f || z < 0.0f) hi = -1.0f;
            } else {
                a /= d[k];
                z /= d[k];
                lo = ZA_MAX(lo, ZA_MIN(a, z));
                hi = ZA_MIN(hi, ZA_MAX(a, z));
            }
            if (hi < lo) break;
        }
        if (hi >= lo && lo > 0.0f) reach = lo;
    }
    za_vec3 clipped = za_v3_add(pivot, za_v3_scale(delta, reach));
    f32 ground = za_scene_floor_at(scene, clipped);
    clipped.y = ZA_MAX(clipped.y, ZA_MAX(ground + .38f, clearance));
    return clipped;
}

static void compute_target_camera(const za_game *g, const za_scene *scene,
                                  za_vec3 *out_eye, za_vec3 *out_aim, f32 *out_fov) {
    za_vec3 ppos = scene->char_count > 0u ? scene->chars[scene->player_idx].pos : za_v3(0.0f, 0.0f, 0.0f);
    f32 pyaw = scene->char_count > 0u ? scene->chars[scene->player_idx].yaw : 0.0f;

    if (g->mode == ZA_MODE_TITLE) {
        za_vec3 be, ba;
        f32 bf;
        if (!has_title_cam(scene, g->mood, &be, &ba, &bf)) {
            za_vec3 fwd = yaw_forward(pyaw);
            za_vec3 rgt = yaw_right(pyaw);
            be = za_v3_add(ppos, za_v3_add(za_v3_scale(fwd, -7.2f), za_v3_scale(rgt, 2.8f)));
            be.y += 2.65f;
            ba = za_v3_add(ppos, za_v3(0.0f, 1.45f, 0.0f));
            bf = 34.0f;
        }
        be.x += sinf(g->time_sec * 0.28f) * 0.16f;
        be.y += sinf(g->time_sec * 0.19f + 0.7f) * 0.06f;
        *out_eye = be;
        *out_aim = ba;
        *out_fov = bf;
        return;
    }

    if (g->mode == ZA_MODE_DIALOGUE && g->talking_npc_idx < scene->char_count) {
        const za_char_runtime *npc = &scene->chars[g->talking_npc_idx];
        f32 head_y = npc->pos.y + 1.44f;
        if (npc->rig_idx < scene->rig_count && scene->rigs[npc->rig_idx].header->height > 0.5f) {
            head_y = npc->pos.y + scene->rigs[npc->rig_idx].header->height * 0.84f;
        }
        if (npc->role_flags & ZA_CHAR_HOST) {
            /* The player's side of the counter always has a clear sightline.
               Keep both ends of a conversation inside the current room. */
            za_vec3 head = za_v3(ppos.x,ppos.y+1.54f,ppos.z);
            *out_aim = za_v3(npc->pos.x, head_y-.117f, npc->pos.z);
            *out_eye = head;
            *out_fov = za_clampf(67.f-za_v3_len(za_v3_sub(head,*out_aim))*14.f,34.f,66.f);
            return;
        }
        za_vec3 fwd = yaw_forward(npc->yaw);
        za_vec3 rgt = yaw_right(npc->yaw);
        f32 dp = sqrtf((ppos.x - npc->pos.x) * (ppos.x - npc->pos.x) +
                       (ppos.z - npc->pos.z) * (ppos.z - npc->pos.z));
        f32 cam_d = dp > 0.5f ? za_clampf(dp * 0.72f, 1.25f, 1.85f) : 1.75f;
        f32 side_off = dp < 2.2f ? 0.56f : 0.44f;
        za_vec3 eye = za_v3_add(npc->pos, za_v3_add(za_v3_scale(fwd, cam_d), za_v3_scale(rgt, side_off)));
        eye.y = head_y - 0.05f;
        za_vec3 aim = za_v3_add(npc->pos, za_v3_scale(rgt, -0.14f));
        aim.y = head_y - 0.12f;
        *out_eye = eye;
        *out_aim = aim;
        *out_fov = 34.0f;
        return;
    }

    const za_scene_room *room = za_scene_room_at(scene, ppos);
    bool tight = room && room->max[1]-room->min[1] < 6.7f && g->mode == ZA_MODE_PLAY;
    f32 pitch = g->cam_pitch + (tight ? .18f : 0.f);
    f32 cp = cosf(pitch);
    f32 sp = sinf(pitch);
    za_vec3 fwd = yaw_forward(g->cam_yaw);
    za_vec3 rgt = yaw_right(g->cam_yaw);
    za_vec3 dir = za_v3(fwd.x * cp, -sp, fwd.z * cp);
    za_vec3 pivot = za_v3_add(ppos, za_v3_add(za_v3(0.0f, 1.38f, 0.0f), za_v3_scale(rgt, tight ? .12f : .24f)));
    f32 distance = tight ? ZA_MIN(2.46f, g->cam_dist) : g->cam_dist;
    za_vec3 eye = za_v3_sub(pivot, za_v3_scale(dir, distance));
    f32 gy = za_scene_sample_ground(scene, eye.x, eye.z, za_is_asterfall(scene) ? 0.0f : -100.0f);
    if (gy > -99.0f && eye.y < gy + 0.38f) eye.y = gy + 0.38f;
    *out_eye = eye;
    *out_aim = pivot;
    *out_fov = (g->mode == ZA_MODE_PHOTO) ? 38.0f : (tight ? 68.0f : (za_is_asterfall(scene) ? 56.0f : 44.0f));
}

static bool start_at_door(za_game *g, za_scene *s, u32 number) {
    if (!number || !s->asset.rooms || number>s->asset.header->room_count || !s->char_count)
        return false;
    const za_scene_room *r = s->asset.rooms+number-1;
    za_vec3 curb = za_v3(r->door[0]+1.86f*r->nx, r->door[1], r->door[2]+1.86f*r->nz);
    curb.y = za_scene_sample_ground(s,curb.x,curb.z,0.f);
    za_game_teleport(g,s,curb,atan2f(r->nx,r->nz));
    g->directory.selection = number;
    g->directory.pin = 0;
    g->cam_pitch = .078f;
    g->cam_dist = 4.1f;
    g->free_cam = g->first_person = false;
    return true;
}

/* Arrival views mark a ground position and a facing direction in the scene.
   Keep the title menu independent of coordinates in the authored district. */
static bool enter_district(za_game *g, za_scene *scene, const char *name) {
    if (!scene->asset.header || !scene->char_count) return false;
    if (name && *name >= '0' && *name <= '9') {
        u32 n = 0;
        for (const char *p = name; *p; ++p) {
            if (*p < '0' || *p > '9' || n > ZA_MAX_ROOMS) return false;
            n = n*10u+(u32)(*p-'0');
        }
        return start_at_door(g,scene,n);
    }
    for (u32 i = 0; i < scene->asset.header->camera_count; ++i) {
        const za_scene_camera_desc *c = &scene->asset.cameras[i];
        if (c->mood >= ZA_MOOD_COUNT || strncmp(c->name, "arrival_", 8)) continue;
        if (name ? strncmp(c->name + 8, name, sizeof(c->name) - 8) != 0 : c->mood != g->menu_index)
            continue;
        f32 y = za_scene_sample_ground(scene, c->eye[0], c->eye[2], 0);
        f32 yaw = atan2f(c->eye[0] - c->aim[0], c->eye[2] - c->aim[2]);
        za_game_teleport(g, scene, za_v3(c->eye[0], y, c->eye[2]), yaw);
        /* Level targets mark walk-in approaches. The long district vistas
           retain the upward orbit specified by their original mood. */
        bool level = fabsf(c->aim[1] - c->eye[1]) < .1f;
        g->cam_pitch = level ? .078f : c->mood == ZA_MOOD_DUSK ? -0.216f : -0.088f;
        g->cam_dist = 4.1f;
        g->grounded = true;
        g->free_cam = false;
        za_game_set_mood(g, scene, (za_mood)c->mood);
        return true;
    }
    return false;
}

za_result za_game_create(za_game **out, za_arena *arena, za_scene *scene, const za_config *cfg) {
    if (!out || !arena || !scene || !cfg) return ZA_ERR_INVALID;
    za_game *g = ZA_PUSH_STRUCT(arena, za_game);
    if (!g) return ZA_ERR_MEMORY;

    g->mode = cfg->start_in_play ? ZA_MODE_PLAY : ZA_MODE_TITLE;
    g->help_return_mode = g->mode;
    g->mood = cfg->initial_mood < ZA_MOOD_COUNT ? cfg->initial_mood : scene->mood;
    scene->mood = g->mood;
    g->show_perf = !za_is_asterfall(scene);
    if (za_is_asterfall(scene)) g->menu_index = (u32)g->mood;
    g->near_npc_idx = ZA_INVALID_INDEX;
    g->talking_npc_idx = ZA_INVALID_INDEX;
    g->grounded = true;

    za_vec3 sp = za_v3(0.0f, 0.0f, 0.0f);
    f32 syaw = 0.0f;
    if (scene->char_count > 0u) {
        sp = scene->chars[scene->player_idx].pos;
        syaw = scene->chars[scene->player_idx].yaw;
    } else if (scene->asset.header) {
        sp = za_v3(scene->asset.header->spawn_pos[0], scene->asset.header->spawn_pos[1], scene->asset.header->spawn_pos[2]);
        syaw = scene->asset.header->spawn_yaw;
    }
    g->prev_yaw = syaw;
    g->cam_yaw = syaw;
    g->cam_pitch = za_is_asterfall(scene) ? -0.088f : 0.16f;
    g->cam_dist = za_is_asterfall(scene) ? 4.1f : 4.5f;
    g->free_eye = za_v3(sp.x, sp.y + 3.0f, sp.z + 6.0f);
    g->free_yaw = syaw;
    g->free_pitch = -0.15f;

    if (cfg->arrival[0]) {
        if (cfg->view_name[0] || !enter_district(g, scene, cfg->arrival)) {
            za_log("[za] --arrival requires a scene entry name and cannot be combined with --view\n");
            return ZA_ERR_INVALID;
        }
        if (cfg->mood_explicit) za_game_set_mood(g, scene, cfg->initial_mood);
        za_log("[za] arrival=%s\n", cfg->arrival);
    }
    if (cfg->directory) {
        if (!scene->asset.rooms || cfg->view_name[0]) return ZA_ERR_INVALID;
        za_directory_open(&g->directory, scene, g->mode == ZA_MODE_TITLE);
    }
    *out = g;
    return ZA_OK;
}

void za_game_set_mode(za_game *g, za_app_mode mode) {
    if (!g) return;
    if (g->mode != mode) {
        g->directory.open = false;
        g->mode = mode;
        g->cam_initialized = false;
    }
    if (mode != ZA_MODE_DIALOGUE) {
        g->talking_npc_idx = ZA_INVALID_INDEX;
    }
}

void za_game_set_mood(za_game *g, za_scene *scene, za_mood mood) {
    if (!g || mood >= ZA_MOOD_COUNT) return;
    g->mood = mood;
    if (scene) scene->mood = mood;
    if (g->mode == ZA_MODE_TITLE && za_is_asterfall(scene)) {
        g->menu_index = (u32)mood;
        g->cam_initialized = false;
    }
}

void za_game_teleport(za_game *g, za_scene *scene, za_vec3 pos, f32 yaw) {
    if (!g || !scene || scene->char_count == 0u) return;
    za_char_runtime *pl = &scene->chars[scene->player_idx];
    scene->lift = (za_lift){ 0 };
    g->camera_close = false;
    g->directory.pin = 0;
    pl->pos = pos;
    pl->yaw = yaw;
    pl->lean = 0.0f;
    pl->speed = 0.0f;
    g->player_vel = za_v3(0.0f, 0.0f, 0.0f);
    g->player_vy = 0.0f;
    g->grounded = true;
    g->prev_yaw = yaw;
    g->cam_yaw = yaw;
    g->cam_initialized = false;
}

bool za_game_set_photo_view(za_game *g, za_scene *scene, u32 index, bool use_view_mood) {
    if (!g || !scene || index >= scene->asset.header->camera_count) return false;
    const za_scene_camera_desc *view = &scene->asset.cameras[index];
    za_game_set_mode(g, ZA_MODE_PHOTO);
    g->free_cam = false;
    g->photo_view = index + 1;
    if (use_view_mood && view->mood < ZA_MOOD_COUNT)
        za_game_set_mood(g, scene, (za_mood)view->mood);
    return true;
}

static void cycle_photo_view(za_game *g, za_scene *scene, bool reverse) {
    const u32 n = scene->asset.header->camera_count;
    if (!n) return;
    u32 i = g->photo_view ? g->photo_view - 1 : (reverse ? 0 : n - 1);
    for (u32 j = 0; j < n; ++j) {
        i = (i + (reverse ? n - 1 : 1)) % n;
        /* Entry markers carry spawn coordinates, not composed views. */
        if (!strncmp(scene->asset.cameras[i].name, "arrival_", 8)) continue;
        za_game_set_photo_view(g, scene, i, true);
        break;
    }
}

void za_game_set_camera_override(za_game *g, bool enable, za_vec3 eye, za_vec3 aim, f32 fov_deg) {
    if (!g) return;
    g->cam_override = enable;
    if (enable) {
        g->ov_eye = eye;
        g->ov_aim = aim;
        g->ov_fov = fov_deg > 5.0f ? fov_deg : 42.0f;
    } else {
        g->cam_initialized = false;
    }
}

void za_game_inject_input(za_game *g, f32 fwd, f32 right, bool run, bool interact,
                          f32 yaw_delta, f32 dur) {
    if (!g) return;
    g->inj_fwd = za_clampf(fwd, -1.0f, 1.0f);
    g->inj_right = za_clampf(right, -1.0f, 1.0f);
    g->inj_run = run;
    g->inj_interact = interact;
    g->inj_yaw_delta = yaw_delta;
    g->inj_timer = dur > 0.0f ? dur : 0.1f;
}

/* E defaults to a round trip between the lobby and penthouse. R/F cycle
   destinations. During motion we keep the normal simulation and look input,
   but the cabin floor owns player height until the doors reopen. */
static bool update_lift(za_game *g, za_scene *scene, za_vec3 *pos, const za_input *in,
                        bool interact, f32 dt, za_audio *audio) {
    za_lift *lift = &scene->lift;
    if (!scene->asset.rooms) return false;
    if (!lift->moving) {
        const za_scene_room *r = za_scene_room_at(scene, *pos);
        if (!g->grounded || g->mode != ZA_MODE_PLAY || g->free_cam || !za_room_in_cabin(scene, r, *pos)) {
            lift->room = NULL;
            return false;
        }
        u32 level = za_room_level_at(scene, r, pos->y);
        u32 count = r->instance_count-1;
        if (lift->room != r || lift->start != level) {
            lift->room = r;
            lift->start = level;
            lift->target = level ? 0 : count-1;
            lift->y = za_room_level_y(scene, r, level);
        }
        if (in->keys_pressed[ZA_KEY_R] || in->keys_pressed[ZA_KEY_F]) {
            u32 step = in->keys_pressed[ZA_KEY_R] ? 1 : count-1;
            do lift->target = (lift->target+step)%count; while (lift->target == level);
            za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
        }
        if (!interact) return false;
        lift->moving = true;
        lift->elapsed = 0;
        lift->duration = .87f + .04875f*fabsf(za_room_level_y(scene,r,lift->target) - pos->y);
        g->player_vel = za_v3(0,0,0);
        g->player_vy = 0;
        za_audio_play_ui(audio, ZA_SFX_UI_CONFIRM);
    }
    /* Hold the seals through a whole simulation tick on both sides of
       travel, even when the frame crossing an endpoint lasts 50 ms. */
    const f32 door_time = .64f, hold = .085f;
    lift->elapsed += dt;
    f32 left = lift->duration + (door_time+hold)*2.f - lift->elapsed;
    bool sealed = lift->closed >= 1.f;
    lift->closed = za_smoothstep(0.f, door_time, ZA_MIN(lift->elapsed, left));
    if (sealed && lift->closed < 1.f) za_audio_play_ui(audio, ZA_SFX_LIFT);
    f32 t = za_smoothstep(door_time+hold, door_time+hold+lift->duration, lift->elapsed);
    f32 from = za_room_level_y(scene, lift->room, lift->start);
    f32 to = za_room_level_y(scene, lift->room, lift->target);
    pos->y = lift->y = za_lerp(from, to, t);
    if (left <= 0) {
        lift->moving = false;
        lift->start = lift->target;
        lift->target = lift->start ? 0u : lift->room->instance_count-2;
        za_audio_play_ui(audio, ZA_SFX_UI_MOOD);
    }
    return true;
}

static void update_controls(za_game *g, za_scene *scene, za_camera_state *cam,
                            const za_input *in, f32 dt, za_audio *audio, za_game_snapshot *out_snap) {
    if (scene->asset.rooms && (g->mode == ZA_MODE_PLAY || g->mode == ZA_MODE_TITLE)) {
        za_directory *d = &g->directory;
        bool title = g->mode == ZA_MODE_TITLE;
        if (d->open) {
            switch (za_directory_update(d, scene, in, dt)) {
            case ZA_DIRECTORY_PICK:
                d->open = false;
                if (title) {
                    if (start_at_door(g,scene,d->selection)) g->mode = ZA_MODE_PLAY;
                } else {
                    d->pin = d->pin == d->selection ? 0u : d->selection;
                }
                za_audio_play_ui(audio, ZA_SFX_UI_CONFIRM);
                break;
            case ZA_DIRECTORY_CANCEL:
                d->open = false;
                za_audio_play_ui(audio, ZA_SFX_UI_BACK);
                break;
            case ZA_DIRECTORY_MOVE:
                za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
                break;
            default:
                break;
            }
            return;
        }
        if (in->keys_pressed[ZA_KEY_M]) {
            za_directory_open(d,scene,title);
            za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
            return;
        }
    }

    if (in->keys_pressed[ZA_KEY_F3]) {
        g->show_perf = !g->show_perf;
        za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
    }
    if (in->keys_pressed[ZA_KEY_F5]) {
        out_snap->request_reload = true;
        za_audio_play_ui(audio, ZA_SFX_UI_CONFIRM);
    }
    if (in->keys_pressed[ZA_KEY_1]) {
        za_game_set_mood(g, scene, ZA_MOOD_DAY);
        za_audio_play_ui(audio, ZA_SFX_UI_MOOD);
    }
    if (in->keys_pressed[ZA_KEY_2]) {
        za_game_set_mood(g, scene, ZA_MOOD_GOLDEN);
        za_audio_play_ui(audio, ZA_SFX_UI_MOOD);
    }
    if (in->keys_pressed[ZA_KEY_3]) {
        za_game_set_mood(g, scene, ZA_MOOD_DUSK);
        za_audio_play_ui(audio, ZA_SFX_UI_MOOD);
    }
    if (in->keys_pressed[ZA_KEY_F1]) {
        if (g->mode == ZA_MODE_HELP) {
            g->mode = g->help_return_mode;
        } else {
            g->help_return_mode = g->mode;
            g->mode = ZA_MODE_HELP;
        }
        za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
    }
    if (in->keys_pressed[ZA_KEY_F2]) {
        if (g->mode == ZA_MODE_PHOTO) {
            g->mode = ZA_MODE_PLAY;
            za_audio_play_ui(audio, ZA_SFX_UI_BACK);
        } else {
            g->talking_npc_idx = ZA_INVALID_INDEX;
            g->mode = ZA_MODE_PHOTO;
            za_audio_play_ui(audio, ZA_SFX_UI_PHOTO);
        }
    }
    if (g->mode == ZA_MODE_PHOTO) {
        if (in->keys_pressed[ZA_KEY_LEFT] || in->keys_pressed[ZA_KEY_RIGHT])
            cycle_photo_view(g, scene, in->keys_pressed[ZA_KEY_LEFT]);
        if (in->keys_pressed[ZA_KEY_C]) {
            g->free_cam = false;
            g->photo_view = 0;
            g->cam_initialized = false;
        }
    }
    if (in->keys_pressed[ZA_KEY_TAB]) {
        g->photo_view = 0;
        g->free_cam = !g->free_cam;
        if (g->free_cam) {
            g->free_eye = cam->eye;
            za_vec3 d = za_v3_norm(za_v3_sub(cam->aim, cam->eye));
            g->free_yaw = atan2f(-d.x, -d.z);
            g->free_pitch = asinf(za_clampf(d.y, -0.95f, 0.95f));
        }
        za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
    }

    bool inj_active = g->inj_timer > 0.0f;
    f32 move_fwd = 0.0f;
    f32 move_rgt = 0.0f;
    bool sprint = in->keys[ZA_KEY_SHIFT];
    bool interact = in->keys_pressed[ZA_KEY_E];

    if (in->keys[ZA_KEY_W] || in->keys[ZA_KEY_Z] || in->keys[ZA_KEY_UP]) move_fwd += 1.0f;
    if (in->keys[ZA_KEY_S] || in->keys[ZA_KEY_DOWN]) move_fwd -= 1.0f;
    if (in->keys[ZA_KEY_D] || in->keys[ZA_KEY_RIGHT]) move_rgt += 1.0f;
    if (in->keys[ZA_KEY_A] || in->keys[ZA_KEY_Q] || in->keys[ZA_KEY_LEFT]) move_rgt -= 1.0f;

    if (inj_active) {
        move_fwd += g->inj_fwd;
        move_rgt += g->inj_right;
        if (g->inj_run) sprint = true;
        if (g->inj_interact) {
            interact = true;
            g->inj_interact = false;
        }
        g->cam_yaw += g->inj_yaw_delta * dt;
        g->inj_timer -= dt;
        if (g->inj_timer <= 0.0f) {
            g->inj_fwd = 0.0f;
            g->inj_right = 0.0f;
            g->inj_run = false;
            g->inj_yaw_delta = 0.0f;
        }
    }

    if (in->keys_pressed[ZA_KEY_ESC]) {
        if (g->mode == ZA_MODE_DIALOGUE || g->mode == ZA_MODE_PHOTO) {
            g->mode = ZA_MODE_PLAY;
            g->talking_npc_idx = ZA_INVALID_INDEX;
            za_audio_play_ui(audio, ZA_SFX_UI_BACK);
        } else if (g->mode == ZA_MODE_HELP) {
            g->mode = g->help_return_mode;
            za_audio_play_ui(audio, ZA_SFX_UI_BACK);
        } else if (g->mode == ZA_MODE_PLAY) {
            g->mode = ZA_MODE_TITLE;
            if (za_is_asterfall(scene)) {
                g->free_cam = false;
                g->cam_initialized = false;
                g->menu_index = (u32)g->mood;
            }
            za_audio_play_ui(audio, ZA_SFX_UI_BACK);
        }
    }

    if (g->mode != ZA_MODE_PHOTO && g->mode != ZA_MODE_HELP && g->photo_view) {
        g->photo_view = 0;
        g->cam_initialized = false;
    }
    if (g->mode == ZA_MODE_TITLE) {
        u32 menu_count = ZA_MENU_COUNT + (scene->asset.rooms ? 1u : 0u);
        if (in->keys_pressed[ZA_KEY_W] || in->keys_pressed[ZA_KEY_Z] || in->keys_pressed[ZA_KEY_UP]) {
            g->menu_index = (g->menu_index + menu_count - 1u) % menu_count;
            za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
        }
        if (in->keys_pressed[ZA_KEY_S] || in->keys_pressed[ZA_KEY_DOWN]) {
            g->menu_index = (g->menu_index + 1u) % menu_count;
            za_audio_play_ui(audio, ZA_SFX_UI_MOVE);
        }
        if (za_is_asterfall(scene) && g->menu_index < ZA_MOOD_COUNT && g->menu_index != (u32)g->mood)
            za_game_set_mood(g, scene, (za_mood)g->menu_index);
        if (in->keys_pressed[ZA_KEY_ENTER] || in->keys_pressed[ZA_KEY_SPACE] || interact) {
            za_audio_play_ui(audio, ZA_SFX_UI_CONFIRM);
            if (scene->asset.rooms && g->menu_index == 3u) {
                za_directory_open(&g->directory, scene, true);
                return;
            }
            u32 action = g->menu_index - (scene->asset.rooms && g->menu_index>3u ? 1u : 0u);
            switch (action) {
            case 0u:
            case 1u:
            case 2u:
                if (!za_is_asterfall(scene) || !enter_district(g, scene, NULL))
                    za_game_set_mood(g, scene, (za_mood)g->menu_index);
                g->mode = ZA_MODE_PLAY;
                break;
            case 3u:
                g->help_return_mode = ZA_MODE_TITLE;
                g->mode = ZA_MODE_HELP;
                break;
            case 4u:
                out_snap->request_quit = true;
                break;
            default:
                break;
            }
        }
    } else if (g->mode == ZA_MODE_DIALOGUE) {
        if (interact || in->keys_pressed[ZA_KEY_SPACE] || in->keys_pressed[ZA_KEY_ENTER]) {
            /* The final E closes the line. Do not spend it twice when
               control returns to the player below in the same tick. */
            interact = false;
            if (g->dlg_index + 1u < g->dlg_count) {
                g->dlg_index++;
                za_audio_play_ui(audio, ZA_SFX_UI_TALK);
            } else {
                g->talking_npc_idx = ZA_INVALID_INDEX;
                g->mode = ZA_MODE_PLAY;
                za_audio_play_ui(audio, ZA_SFX_UI_BACK);
            }
        }
    } else if (g->mode == ZA_MODE_PLAY && !g->free_cam) {
        if (in->keys_pressed[ZA_KEY_V]) {
            g->first_person = !g->first_person;
            g->cam_initialized = false;
        }
        if (in->mouse_right || in->mouse_left) {
            g->cam_yaw -= in->mouse_dx * 0.0045f;
            g->cam_pitch = za_clampf(g->cam_pitch + in->mouse_dy * 0.0038f, -0.35f, 0.72f);
        }
        if (fabsf(in->wheel_delta) > 0.001f) {
            g->cam_dist = za_clampf(g->cam_dist - in->wheel_delta * 0.35f, 2.4f, 9.5f);
        }
        if (in->keys_pressed[ZA_KEY_C] && scene->char_count > 0u) {
            g->cam_yaw = scene->chars[scene->player_idx].yaw;
            g->cam_pitch = za_is_asterfall(scene) ? -0.088f : 0.16f;
        }
    } else if (g->mode == ZA_MODE_PHOTO && !g->free_cam && !g->photo_view) {
        if (in->mouse_right || in->mouse_left) {
            g->cam_yaw -= in->mouse_dx * 0.0045f;
            g->cam_pitch = za_clampf(g->cam_pitch + in->mouse_dy * 0.0038f, -0.45f, 0.80f);
        }
        if (fabsf(in->wheel_delta) > 0.001f) {
            g->cam_dist = za_clampf(g->cam_dist - in->wheel_delta * 0.35f, 1.8f, 12.0f);
        }
    }

    if (g->free_cam) {
        if (in->mouse_right || in->mouse_left) {
            g->free_yaw -= in->mouse_dx * 0.0042f;
            g->free_pitch = za_clampf(g->free_pitch - in->mouse_dy * 0.0038f, -1.35f, 1.35f);
        }
        f32 sp = sprint ? 14.0f : 5.5f;
        f32 cp = cosf(g->free_pitch);
        za_vec3 fwd = za_v3(-sinf(g->free_yaw) * cp, sinf(g->free_pitch), -cosf(g->free_yaw) * cp);
        za_vec3 rgt = yaw_right(g->free_yaw);
        za_vec3 delta = za_v3_add(za_v3_scale(fwd, move_fwd), za_v3_scale(rgt, move_rgt));
        if (in->keys[ZA_KEY_SPACE]) delta.y += 1.0f;
        g->free_eye = za_v3_add(g->free_eye, za_v3_scale(delta, sp * dt));
    }

    if (scene->char_count > 0u) {
        za_char_runtime *pl = &scene->chars[scene->player_idx];
        bool riding = update_lift(g, scene, &pl->pos, in, interact, dt, audio);
        bool can_move = (g->mode == ZA_MODE_PLAY && !g->free_cam && !riding);
        if (can_move) {
            za_vec3 fwd = yaw_forward(g->cam_yaw);
            za_vec3 rgt = yaw_right(g->cam_yaw);
            za_vec3 wish = za_v3_add(za_v3_scale(fwd, move_fwd), za_v3_scale(rgt, move_rgt));
            f32 wlen = za_v3_len(wish);
            if (wlen > 1.0f) wish = za_v3_scale(wish, 1.0f / wlen);
            f32 max_spd = sprint ? 5.6f : 2.9f;
            za_vec3 target_vel = za_v3_scale(wish, max_spd);
            f32 accel = wlen > 0.05f ? 14.0f : 12.0f;
            g->player_vel.x = za_damp(g->player_vel.x, target_vel.x, accel, dt);
            g->player_vel.z = za_damp(g->player_vel.z, target_vel.z, accel, dt);

            if (g->grounded && in->keys_pressed[ZA_KEY_SPACE]) {
                za_audio_play_ui(audio, ZA_SFX_JUMP);
                g->player_vy = 5.4f;
                g->grounded = false;
            }
        } else if (g->mode == ZA_MODE_PHOTO) {
            g->player_vel = za_v3(0, 0, 0);
        } else {
            g->player_vel.x = za_damp(g->player_vel.x, 0.0f, 12.0f, dt);
            g->player_vel.z = za_damp(g->player_vel.z, 0.0f, 12.0f, dt);
        }

        if (!riding) {
            pl->pos.x += g->player_vel.x * dt;
            pl->pos.z += g->player_vel.z * dt;
            pl->pos = za_scene_resolve_collisions(scene, pl->pos, 0.30f, 1.65f);

            f32 ground_y = za_scene_floor_at(scene, pl->pos);
            if (g->grounded && pl->pos.y > ground_y - 0.35f && pl->pos.y <= ground_y + 0.35f) {
                pl->pos.y = za_damp(pl->pos.y, ground_y, fabsf(pl->pos.y-ground_y)>.13f ? 38.f : 20.f, dt);
                g->player_vy = 0.0f;
            } else {
                g->player_vy -= 18.0f * dt;
                pl->pos.y += g->player_vy * dt;
                if (scene->asset.rooms) {
                    f32 limit = za_scene_jump_ceiling(scene, pl->pos, .30f, 1.71f);
                    if (pl->pos.y > limit) {
                        pl->pos.y = limit;
                        g->player_vy = ZA_MIN(0.f, g->player_vy);
                    }
                }
                if (pl->pos.y <= ground_y) {
                    if (g->player_vy < -2.f) za_audio_play_ui(audio, ZA_SFX_LAND);
                    pl->pos.y = ground_y;
                    g->player_vy = 0.0f;
                    g->grounded = true;
                }
            }
        }

        f32 spd = sqrtf(g->player_vel.x * g->player_vel.x + g->player_vel.z * g->player_vel.z);
        pl->speed = spd;
        if (riding && scene->lift.closed >= .91f) {
            /* The cabin has switched to eye level. Turn the avatar with the view. */
            pl->yaw = g->cam_yaw;
        } else if (spd > 0.2f) {
            f32 tyaw = atan2f(-g->player_vel.x, -g->player_vel.z);
            pl->yaw = za_lerp_angle(pl->yaw, tyaw, 1.0f - expf(-11.0f * dt));
        }
        f32 yaw_rate = dt > 1e-5f ? za_wrap_angle(pl->yaw - g->prev_yaw) / dt : 0.0f;
        g->prev_yaw = pl->yaw;
        pl->lean = za_damp(pl->lean, za_clampf(-yaw_rate * spd * 0.014f, -0.13f, 0.13f), 10.0f, dt);

        if ((pl->role_flags & ZA_CHAR_POSE_LOCK) == 0u) {
            if (spd < 0.25f) {
                pl->active_anim_idx = pl->idle_anim_idx;
            } else if (spd < 4.1f || pl->run_anim_idx >= scene->anim_count) {
                pl->active_anim_idx = pl->walk_anim_idx < scene->anim_count ? pl->walk_anim_idx : pl->idle_anim_idx;
            } else {
                pl->active_anim_idx = pl->run_anim_idx;
            }
        }

        if (g->grounded && spd > 0.45f) {
            f32 step_dist = spd > 4.0f ? 1.32f : 1.05f;
            g->stride_phase += dt * (spd / step_dist);
            if (g->stride_phase >= 1.0f) {
                g->stride_phase -= floorf(g->stride_phase);
                out_snap->step_triggered = true;
                out_snap->step_speed_norm = za_clampf(spd / 5.6f, 0.25f, 1.0f);
            }
        } else {
            g->stride_phase = 0.25f;
        }

        g->near_npc_idx = scene->lift.room ? ZA_INVALID_INDEX : find_near_npc(scene, pl->pos, 2.65f);
        if (g->mode == ZA_MODE_PLAY && interact && g->near_npc_idx < scene->char_count) {
            g->talking_npc_idx = g->near_npc_idx;
            g->mode = ZA_MODE_DIALOGUE;
            parse_dialogue(g, &scene->chars[g->talking_npc_idx], g->talking_npc_idx);
            za_audio_play_ui(audio, ZA_SFX_UI_TALK);
        }
        update_npc_behavior(g, scene, pl->pos, dt);
    }

}

void za_game_update(za_game *g, za_scene *scene, za_camera_state *cam,
                    const za_input *in, f32 dt, za_audio *audio,
                    za_game_snapshot *out_snap) {
    if (!g || !scene || !cam || !in || !out_snap) return;
    memset(out_snap, 0, sizeof(*out_snap));
    out_snap->near_npc_idx = ZA_INVALID_INDEX;
    out_snap->talking_npc_idx = ZA_INVALID_INDEX;

    cam->hide_player = false;
    g->time_sec += dt;

    update_controls(g, scene, cam, in, dt, audio, out_snap);
    if (!g->cam_override && g->photo_view) {
        const za_scene_camera_desc *view = &scene->asset.cameras[g->photo_view - 1];
        cam->eye = za_v3(view->eye[0], view->eye[1], view->eye[2]);
        cam->aim = za_v3(view->aim[0], view->aim[1], view->aim[2]);
        cam->fov_deg = view->fov_deg;
        out_snap->photo_view = view->name;
    } else if (g->cam_override) {
        cam->eye = g->ov_eye;
        cam->aim = g->ov_aim;
        cam->fov_deg = g->ov_fov;
        g->cam_eye_cur = g->ov_eye;
        g->cam_aim_cur = g->ov_aim;
        g->cam_fov_cur = g->ov_fov;
        g->cam_initialized = true;
    } else if (g->free_cam) {
        f32 cp = cosf(g->free_pitch);
        za_vec3 fwd = za_v3(-sinf(g->free_yaw) * cp, sinf(g->free_pitch), -cosf(g->free_yaw) * cp);
        cam->eye = g->free_eye;
        cam->aim = za_v3_add(g->free_eye, fwd);
        cam->fov_deg = 46.0f;
        g->cam_eye_cur = cam->eye;
        g->cam_aim_cur = cam->aim;
        g->cam_fov_cur = cam->fov_deg;
    } else if (g->first_person && g->mode == ZA_MODE_PLAY && scene->char_count) {
        const za_char_runtime *player = &scene->chars[scene->player_idx];
        cam->eye = za_v3_add(player->pos, za_v3(0, 1.53f, 0));
        za_vec3 dir = za_v3_scale(yaw_forward(g->cam_yaw), cosf(g->cam_pitch));
        dir.y = -sinf(g->cam_pitch);
        cam->aim = za_v3_add(cam->eye, dir);
        cam->fov_deg = 72.f;
        cam->hide_player = true;
        g->cam_initialized = false;
    } else {
        za_vec3 teye, taim;
        f32 tfov;
        compute_target_camera(g, scene, &teye, &taim, &tfov);
        if (!g->cam_initialized) {
            g->cam_eye_cur = teye;
            g->cam_aim_cur = taim;
            g->cam_fov_cur = tfov;
            g->cam_initialized = true;
        } else {
            f32 lam = g->mode == ZA_MODE_TITLE ? 4.5f : (g->mode == ZA_MODE_DIALOGUE ? 7.0f : 9.5f);
            g->cam_eye_cur.x = za_damp(g->cam_eye_cur.x, teye.x, lam, dt);
            g->cam_eye_cur.y = za_damp(g->cam_eye_cur.y, teye.y, lam, dt);
            g->cam_eye_cur.z = za_damp(g->cam_eye_cur.z, teye.z, lam, dt);
            g->cam_aim_cur.x = za_damp(g->cam_aim_cur.x, taim.x, lam * 1.25f, dt);
            g->cam_aim_cur.y = za_damp(g->cam_aim_cur.y, taim.y, lam * 1.25f, dt);
            g->cam_aim_cur.z = za_damp(g->cam_aim_cur.z, taim.z, lam * 1.25f, dt);
            g->cam_fov_cur = za_damp(g->cam_fov_cur, tfov, 6.0f, dt);
        }
        /* Help and the orbiting photo camera can stay attached in transit.
           Free and fixed cameras have independent positions above. */
        bool follow_cab = scene->lift.moving && g->mode != ZA_MODE_TITLE;
        if (za_is_asterfall(scene) && (g->mode == ZA_MODE_PLAY || g->mode == ZA_MODE_PHOTO || follow_cab))
            g->cam_eye_cur = camera_boom(scene, g->cam_aim_cur, g->cam_eye_cur);
        cam->eye = g->cam_eye_cur;
        cam->aim = g->cam_aim_cur;
        cam->fov_deg = g->cam_fov_cur;
        if (follow_cab) {
            /* Ease the orbit inside the cab before its doors meet. */
            f32 blend = za_smoothstep(0, .91f, scene->lift.closed);
            za_vec3 eye = za_v3_add(scene->chars[scene->player_idx].pos, za_v3(0,1.53f,0));
            za_vec3 dir = za_v3_scale(yaw_forward(g->cam_yaw), cosf(g->cam_pitch));
            dir.y = -sinf(g->cam_pitch);
            cam->eye = za_v3_lerp(cam->eye, eye, blend);
            cam->aim = za_v3_lerp(cam->aim, za_v3_add(eye,dir), blend);
            cam->fov_deg = za_lerp(cam->fov_deg, 72.f, blend);
        }
        if (scene->asset.rooms && (g->mode == ZA_MODE_PLAY || follow_cab) && scene->char_count) {
            za_vec3 head = za_v3_add(scene->chars[scene->player_idx].pos, za_v3(0,1.42f,0));
            /* Walls and planters can squeeze the boom against the avatar
               on either side of a door. Hysteresis prevents flicker as the
               shoulder passes the near plane while the player is moving. */
            f32 threshold = g->camera_close ? .79f : .61f;
            g->camera_close = za_v3_len_sq(za_v3_sub(cam->eye, head)) < threshold*threshold;
            cam->hide_player = g->camera_close;
            if (za_v3_len_sq(za_v3_sub(cam->eye, cam->aim)) < 1e-10f)
                cam->aim = za_v3_add(cam->eye, yaw_forward(g->cam_yaw));
        }
    }

    if (g->mode==ZA_MODE_DIALOGUE && g->talking_npc_idx<scene->char_count &&
        (scene->chars[g->talking_npc_idx].role_flags & ZA_CHAR_HOST)) cam->hide_player = true;
    out_snap->mode = g->mode;
    out_snap->mood = g->mood;
    out_snap->menu_index = g->menu_index;
    if (scene->asset.rooms) {
        if (g->mode == ZA_MODE_PLAY && scene->char_count)
            za_directory_track(&g->directory,scene,cam);
        out_snap->directory = &g->directory;
    }
    out_snap->near_npc_idx = g->near_npc_idx;
    out_snap->talking_npc_idx = g->talking_npc_idx;
    if (g->mode == ZA_MODE_DIALOGUE && g->talking_npc_idx < scene->char_count) {
        out_snap->speaker = scene->chars[g->talking_npc_idx].name;
        out_snap->dialogue_line = g->dlg_lines[g->dlg_index];
    }
    scene->voiced = za_audio_dialogue(audio, out_snap->talking_npc_idx,
                                      out_snap->speaker, out_snap->dialogue_line);
    scene->speech_level = za_audio_mouth(audio);
    out_snap->show_perf = g->show_perf;
    out_snap->free_cam = g->free_cam;
}
