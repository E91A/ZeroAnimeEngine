#include "za_scene.h"
#include "za_platform.h"

static void copy_fixed(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static u32 pack_rgba8(const u8 c[4]) {
    return (u32)c[0] | ((u32)c[1] << 8) | ((u32)c[2] << 16) | ((u32)c[3] << 24);
}

/* One bucket query covers a swept character or the entire camera boom.
   The overlap makes the candidates conservative and keeps their original
   order, including at a grid seam. Unusual scenes fall back to a full scan. */
#define CELL_SIZE 8.0f
#define CELL_MARGIN 8.0f

static void index_colliders(za_arena *arena, za_scene *s) {
    u32 count = s->asset.header->collider_count;
    if (count < 128 || count > 65535) return;
    f32 x0 = 1e6f, z0 = 1e6f, x1 = -1e6f, z1 = -1e6f;
    for (u32 i = 0; i < count; ++i) {
        const za_scene_collider *b = &s->asset.colliders[i];
        if (!(b->min[0] <= b->max[0] && b->min[2] <= b->max[2])) return;
        x0 = ZA_MIN(x0, b->min[0]);
        z0 = ZA_MIN(z0, b->min[2]);
        x1 = ZA_MAX(x1, b->max[0]);
        z1 = ZA_MAX(z1, b->max[2]);
    }
    if (!(x1-x0 < 2048.0f && z1-z0 < 2048.0f)) return;
    x0 -= CELL_MARGIN;
    z0 -= CELL_MARGIN;
    u32 nx = (u32)((x1 + CELL_MARGIN - x0)/CELL_SIZE)+1;
    u32 nz = (u32)((z1 + CELL_MARGIN - z0)/CELL_SIZE)+1;
    u32 cells = nx*nz;
    u32 *offset = ZA_PUSH_ARRAY(arena, u32, cells+1);
    if (!offset) return;
    memset(offset, 0, (cells+1)*sizeof(*offset));
    u16 *ids = NULL;
    for (u32 pass = 0; pass < 2; ++pass) {
        for (u32 j = count; j != 0; --j) {
            const za_scene_collider *b = &s->asset.colliders[j-1];
            u32 xa = (u32)((b->min[0] - CELL_MARGIN - x0)/CELL_SIZE);
            u32 za = (u32)((b->min[2] - CELL_MARGIN - z0)/CELL_SIZE);
            u32 xb = (u32)((b->max[0] + CELL_MARGIN - x0)/CELL_SIZE);
            u32 zb = (u32)((b->max[2] + CELL_MARGIN - z0)/CELL_SIZE);
            if (!pass && (xb-xa+1)*(zb-za+1) > 4096) return;
            for (u32 z = za; z <= zb; ++z) {
                for (u32 x = xa; x <= xb; ++x) {
                    u32 cell = z*nx+x;
                    if (pass) ids[--offset[cell]] = (u16)(j-1);
                    else ++offset[cell];
                }
            }
        }
        if (!pass) {
            for (u32 i = 1; i <= cells; ++i) offset[i] += offset[i-1];
            if (offset[cells] > count*64u) return;
            ids = ZA_PUSH_ARRAY(arena, u16, offset[cells]);
            if (!ids) return;
        }
    }
    s->grid = (za_collision_grid){ x0, z0, nx, nz, offset, ids };
}

za_neighbors za_scene_neighbors(const za_scene *scene, za_vec3 point, f32 reach) {
    const za_collision_grid *g = &scene->grid;
    if (!g->offset || reach > CELL_MARGIN)
        return (za_neighbors){ NULL, scene->asset.header->collider_count };
    f32 x = (point.x-g->x)/CELL_SIZE, z = (point.z-g->z)/CELL_SIZE;
    if (!(x >= 0 && z >= 0 && x < (f32)g->nx && z < (f32)g->nz))
        return (za_neighbors){ NULL, 0 };
    u32 cell = (u32)z*g->nx + (u32)x;
    return (za_neighbors){ g->ids + g->offset[cell], g->offset[cell+1]-g->offset[cell] };
}

za_result za_scene_load(za_arena *arena, za_arena *upload, za_scene *scene, const char *scene_path) {
    if (!arena || !upload || arena == upload || !scene || !scene_path) return ZA_ERR_INVALID;
    memset(scene, 0, sizeof(*scene));

    za_result res = za_asset_load_scene(arena, scene_path, &scene->asset);
    if (res != ZA_OK) {
        za_log("[za] failed to load scene '%s' (%d)\n", scene_path, (int)res);
        return res;
    }

    const za_scene_header *h = scene->asset.header;
    scene->mesh_count = h->mesh_count;
    scene->tex_count = h->tex_count;
    scene->rig_count = h->rig_count;
    scene->anim_count = h->anim_count;
    scene->mood = h->mood_default < ZA_MOOD_COUNT ? (za_mood)h->mood_default : ZA_MOOD_DAY;
    scene->water_level = h->water_level;
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m) {
        za_vec3 d = za_v3(h->sun_dir[m][0], h->sun_dir[m][1], h->sun_dir[m][2]);
        scene->sun_dir[m] = za_v3_len_sq(d) > 1e-6f ? za_v3_norm(d) : za_v3_norm(za_v3(0.45f, 0.72f, 0.52f));
    }

    if (scene->mesh_count > 0) {
        scene->meshes = ZA_PUSH_ARRAY(upload, za_mesh_data, scene->mesh_count);
        /* Keep only the meshes the ray builder will actually read. Decorative
           geometry is validated here and mapped individually at GPU upload. */
        za_mesh_header *headers = ZA_PUSH_ARRAY(upload, za_mesh_header, scene->mesh_count);
        u8 *trace = ZA_PUSH_ARRAY(upload, u8, scene->mesh_count);
        if (!scene->meshes || !headers || !trace) return ZA_ERR_MEMORY;
        if (h->room_count) {
            scene->level_names = za_arena_push(arena, scene->mesh_count * sizeof(*scene->level_names), 1);
            if (!scene->level_names) return ZA_ERR_MEMORY;
        }
        memset(trace, 0, scene->mesh_count);
        for (u32 i = 0; i < h->instance_count; ++i) {
            const za_scene_instance_desc *d = &scene->asset.instances[i];
            if (d->mesh_idx < scene->mesh_count && za_instance_in_bvh(d->flags)) trace[d->mesh_idx] = 1;
        }
        for (u32 i = 0; i < scene->mesh_count; ++i) {
            za_mesh_data *m = &scene->meshes[i];
            const char *path = scene->asset.mesh_refs[i].path;
            if (trace[i]) {
                res = za_asset_load_mesh(upload, path, m);
            } else {
                za_mesh_data mapped;
                res = za_asset_map_mesh(path, &mapped);
                if (res == ZA_OK) {
                    headers[i] = *mapped.header;
                    *m = (za_mesh_data){ .header = &headers[i], .bounds = mapped.bounds, .gpu_id = ZA_INVALID_INDEX };
                    za_asset_unmap_mesh(&mapped);
                }
            }
            if (res != ZA_OK) {
                za_log("[za] failed mesh '%s'\n", scene->asset.mesh_refs[i].path);
                return res;
            }
            if (scene->level_names) {
                memcpy(scene->level_names[i], m->header->level_name, 15);
                scene->level_names[i][15] = '\0';
            }
        }
    }

    if (scene->tex_count > 0) {
        scene->textures = ZA_PUSH_ARRAY(upload, za_tex_data, scene->tex_count);
        if (!scene->textures) return ZA_ERR_MEMORY;
    }

    if (scene->rig_count > 0) {
        scene->rigs = ZA_PUSH_ARRAY(arena, za_rig_data, scene->rig_count);
        if (!scene->rigs) return ZA_ERR_MEMORY;
        for (u32 i = 0; i < scene->rig_count; ++i) {
            za_rig_data *rig = &scene->rigs[i];
            res = za_asset_load_rig(upload, scene->asset.rig_refs[i].path, rig);
            if (res != ZA_OK) {
                za_log("[za] failed rig '%s'\n", scene->asset.rig_refs[i].path);
                return res;
            }
            /* Animation and gameplay retain the skeleton, never the vertex stream. */
            za_rig_header *header = ZA_PUSH_STRUCT(arena, za_rig_header);
            size_t bytes = sizeof(za_rig_bone) * rig->header->bone_count;
            za_rig_bone *bones = za_arena_push(arena, bytes, 16);
            if (!header || !bones) return ZA_ERR_MEMORY;
            *header = *rig->header;
            memcpy(bones, rig->bones, bytes);
            rig->header = header;
            rig->bones = bones;
        }
    }

    if (scene->anim_count > 0) {
        scene->anims = ZA_PUSH_ARRAY(arena, za_anim_data, scene->anim_count);
        if (!scene->anims) return ZA_ERR_MEMORY;
        for (u32 i = 0; i < scene->anim_count; ++i) {
            res = za_asset_load_anim(arena, scene->asset.anim_refs[i].path, &scene->anims[i]);
            if (res != ZA_OK) {
                za_log("[za] failed anim '%s'\n", scene->asset.anim_refs[i].path);
                return res;
            }
        }
    }

    if (h->instance_count > ZA_MAX_INSTANCES) return ZA_ERR_FORMAT;
    index_colliders(arena, scene);
    scene->ground_count = h->ramp_count;
    while (scene->ground_count && (scene->asset.ramps[scene->ground_count-1].flags & ZA_RAMP_UPPER))
        --scene->ground_count;
    scene->inst_count = h->instance_count;
    if (scene->inst_count > 0) {
        scene->inst_models = ZA_PUSH_ARRAY(arena, za_mat4, scene->inst_count);
        scene->inst_bounds = ZA_PUSH_ARRAY(arena, za_aabb, scene->inst_count);
        scene->inst_mesh_idx = ZA_PUSH_ARRAY(arena, u32, scene->inst_count);
        scene->inst_tex_idx = ZA_PUSH_ARRAY(arena, u32, scene->inst_count);
        scene->inst_tint = ZA_PUSH_ARRAY(arena, u32, scene->inst_count);
        scene->inst_flags = ZA_PUSH_ARRAY(arena, u32, scene->inst_count);
        scene->visible_inst = ZA_PUSH_ARRAY(arena, u32, scene->inst_count);
        if (!scene->inst_models || !scene->inst_bounds || !scene->inst_mesh_idx ||
            !scene->inst_tex_idx || !scene->inst_tint || !scene->inst_flags || !scene->visible_inst) {
            return ZA_ERR_MEMORY;
        }
        for (u32 i = 0; i < scene->inst_count; ++i) {
            const za_scene_instance_desc *d = &scene->asset.instances[i];
            za_mat4 m;
            memcpy(m.m, d->model, sizeof(m.m));
            scene->inst_models[i] = m;
            scene->inst_mesh_idx[i] = d->mesh_idx;
            scene->inst_tex_idx[i] = d->tex_override_idx;
            scene->inst_tint[i] = pack_rgba8(d->tint);
            scene->inst_flags[i] = d->flags;
            if (d->mesh_idx < scene->mesh_count) {
                scene->inst_bounds[i] = za_aabb_transform(scene->meshes[d->mesh_idx].bounds, m);
            } else {
                scene->inst_bounds[i].min = za_v3(0.0f, 0.0f, 0.0f);
                scene->inst_bounds[i].max = za_v3(0.0f, 0.0f, 0.0f);
            }
        }
    }

    scene->exterior_count = scene->inst_count;
    while (scene->exterior_count && (scene->inst_flags[scene->exterior_count-1] & ZA_INST_INTERIOR))
        --scene->exterior_count;

    if (h->char_count > ZA_MAX_CHARS) return ZA_ERR_FORMAT;
    scene->char_count = h->char_count;
    if (h->room_count) {
        scene->hosts = ZA_PUSH_ARRAY(arena, u16, h->room_count);
        if (!scene->hosts) return ZA_ERR_MEMORY;
    }
    scene->player_idx = h->player_char_index < scene->char_count ? h->player_char_index : 0u;
    if (scene->char_count > 0) {
        scene->chars = ZA_PUSH_ARRAY(arena, za_char_runtime, scene->char_count);
        if (!scene->chars) return ZA_ERR_MEMORY;
        for (u32 i = 0; i < scene->char_count; ++i) {
            const za_scene_char_desc *dc = &scene->asset.chars[i];
            za_char_runtime *rt = &scene->chars[i];
            copy_fixed(rt->name, sizeof(rt->name), dc->name);
            copy_fixed(rt->dialogue, sizeof(rt->dialogue), dc->dialogue);
            rt->rig_idx = dc->rig_idx;
            rt->idle_anim_idx = dc->idle_anim_idx;
            rt->walk_anim_idx = dc->walk_anim_idx;
            rt->run_anim_idx = dc->run_anim_idx;
            rt->wave_anim_idx = dc->wave_anim_idx;
            rt->talk_anim_idx = dc->talk_anim_idx;
            rt->pos = za_v3(dc->pos[0], dc->pos[1], dc->pos[2]);
            rt->yaw = dc->yaw;
            rt->role_flags = dc->role_flags;
            rt->archetype = dc->archetype;
            rt->route_time = 0.0f;
            rt->hair_rgb = (dc->role_flags & (ZA_CHAR_RESIDENT | ZA_CHAR_HOST)) ? dc->hair_rgb : 0;
            rt->coat_rgb = (dc->role_flags & (ZA_CHAR_RESIDENT | ZA_CHAR_HOST)) ? dc->coat_rgb : 0;
            if (dc->role_flags & ZA_CHAR_HOST) {
                const za_scene_room *room = za_scene_room_at(scene,rt->pos);
                if (!room || i == scene->player_idx || (dc->role_flags & ZA_CHAR_RESIDENT) ||
                    fabsf(room->door[1]-rt->pos.y) > .12f) return ZA_ERR_FORMAT;
                u32 door = (u32)(room-scene->asset.rooms);
                if (scene->hosts[door]) return ZA_ERR_FORMAT;
                scene->hosts[door] = (u16)(i+1);
            } else {
                scene->active_chars[scene->street_count++] = i;
            }
            rt->active_anim_idx = dc->idle_anim_idx;
            rt->phase_offset = (f32)i * 1.73f;
            rt->world = za_mat4_mul(za_mat4_translate(rt->pos), za_mat4_rotate_y(rt->yaw));
            if (dc->rig_idx < scene->rig_count) {
                rt->bone_count = scene->rigs[dc->rig_idx].header->bone_count;
            }
            for (u32 b = 0; b < ZA_MAX_BONES; ++b) rt->bone_mats[b] = za_mat4_id();
        }
    }

    scene->active_count = scene->street_count;
    scene->rt_enabled = true;
    /* Touch only texels sampled by the BVH. Retain the small headers so
       uploads can validate format and plan staging space before opening data. */
    za_tex_header *headers = NULL;
    if (scene->tex_count) {
        headers = ZA_PUSH_ARRAY(upload, za_tex_header, scene->tex_count);
        if (!headers) return ZA_ERR_MEMORY;
    }
    for (u32 i = 0; i < scene->tex_count; ++i) {
        const char *path = scene->asset.tex_refs[i].path;
        res = za_asset_map_tex(path, &scene->textures[i]);
        if (res != ZA_OK) {
            for (u32 j = 0; j < i; ++j) za_asset_unmap_tex(&scene->textures[j]);
            za_log("[za] failed tex '%s'\n", path);
            return res;
        }
        headers[i] = *scene->textures[i].header;
    }
    za_result bvh_res = za_bvh_build_scene(arena, scene, &scene->bvh);
    for (u32 i = 0; i < scene->tex_count; ++i) {
        za_asset_unmap_tex(&scene->textures[i]);
        scene->textures[i].header = &headers[i];
    }
    if (bvh_res == ZA_OK) {
        za_log("[za] BVH: %u nodes, %u tris, %.2fms\n",
               scene->bvh.node_count, scene->bvh.tri_count, scene->bvh.build_ms);
    } else {
        za_log("[za] BVH build failed (%d)\n", (int)bvh_res);
    }

    return ZA_OK;
}

void za_scene_finish_upload(za_scene *scene, za_arena *upload) {
    scene->meshes = NULL;
    scene->textures = NULL;
    for (u32 i = 0; i < scene->rig_count; ++i) {
        scene->rigs[i].vertices = NULL;
        scene->rigs[i].indices = NULL;
        scene->rigs[i].submeshes = NULL;
    }
    za_arena_destroy(upload);
}

/* The bounds stay in the authored pose. Apply the same offset to the
   culling box and model each frame without accumulating roundoff. */
static za_aabb instance_bounds(za_scene *scene, u32 i) {
    za_aabb b = scene->inst_bounds[i];
    u32 flags = scene->inst_flags[i];
    if (flags & (ZA_INST_RAIL | ZA_INST_AIRSHIP)) {
        const f32 *base = scene->asset.instances[i].model;
        f32 t = scene->time_sec;
        za_vec3 shift = (flags & ZA_INST_RAIL)
            ? za_v3(fmodf(11.0f * t + 130.0f, 260.0f) - 130.0f, 0.0f, 0.0f)
            : za_v3(sinf(t * 0.065f) * 10.0f, sinf(t * 0.43f) * 0.65f, 0.0f);
        f32 *m = scene->inst_models[i].m;
        m[12] = base[12] + shift.x;
        m[13] = base[13] + shift.y;
        b.min = za_v3_add(b.min, shift);
        b.max = za_v3_add(b.max, shift);
    }
    return b;
}

static bool in_room(const za_scene_room *room, za_vec3 p) {
    return p.x >= room->min[0] && p.x <= room->max[0] &&
           p.z >= room->min[2] && p.z <= room->max[2] &&
           p.y >= room->min[1]-.12f && p.y <= room->max[1];
}

const za_scene_room *za_scene_room_at(const za_scene *scene, za_vec3 p) {
    if (!scene || !scene->asset.rooms) return NULL;
    for (u32 i = 0; i < scene->asset.header->room_count; ++i) {
        const za_scene_room *room = &scene->asset.rooms[i];
        if (in_room(room, p)) return room;
    }
    return NULL;
}

/* Signed distance along the facade and distance to the entrance segment.
   Walking, sprinting, and reversing direction all give the same door pose. */
static f32 door_gap(const za_scene_room *r, za_vec3 p) {
    f32 x = p.x-r->door[0], z = p.z-r->door[2];
    f32 tangent = ZA_MAX(0.f, fabsf(x*r->nz-z*r->nx) - r->half_width);
    f32 facing = x*r->nx + z*r->nz;
    f32 vertical = ZA_MAX(0.f, fabsf(p.y-r->door[1]-.5f*r->height)-.5f*r->height);
    return facing*facing + 2.8f*tangent*tangent + 2.f*vertical*vertical;
}

static bool sees_door(const za_scene_room *room, const za_frustum *frustum) {
    f32 x = room->door[0], y = room->door[1], z = room->door[2];
    f32 dx = .35f + room->half_width*fabsf(room->nz);
    f32 dz = .35f + room->half_width*fabsf(room->nx);
    za_aabb b = { {x-dx, y-.1f, z-dz}, {x+dx, y+room->height+.1f, z+dz} };
    return !frustum || za_frustum_test_aabb(frustum, b);
}

const char *za_room_level_name(const za_scene *scene, const za_scene_room *room, u32 level) {
    if (!level) return "Lobby";
    if (!scene->level_names || !room || level >= room->instance_count-1) return "Floor";
    u32 mesh = scene->inst_mesh_idx[room->first_instance+level];
    const char *label = scene->level_names[mesh];
    return *label ? label : "Floor";
}

f32 za_room_level_y(const za_scene *scene, const za_scene_room *room, u32 level) {
    return scene->inst_models[room->first_instance+level].m[13];
}

u32 za_room_level_at(const za_scene *scene, const za_scene_room *room, f32 y) {
    if (!room || !(room->flags & ZA_ROOM_LIFT)) return 0;
    u32 lo = 0, hi = room->instance_count-1;
    while (lo+1 < hi) {
        u32 mid = (lo+hi)/2;
        if (za_room_level_y(scene,room,mid) <= y+.005f) lo = mid;
        else hi = mid;
    }
    return lo;
}

static bool sees_panorama(const za_scene *scene, const za_scene_room *r, u32 floor, const za_frustum *frustum) {
    if (!frustum || (r->flags & ZA_ROOM_LOOKOUT)) return true;
    f32 y = za_room_level_y(scene,r,floor);
    f32 top = floor+2 < r->instance_count ? za_room_level_y(scene,r,floor+1) : r->max[1];
    f32 side = r->flags & ZA_ROOM_FRONT_WINDOW ? 1.f : -1.f;
    f32 x = (r->min[0]+r->max[0] + side*r->nx*(r->max[0]-r->min[0]))*.5f;
    f32 z = (r->min[2]+r->max[2] + side*r->nz*(r->max[2]-r->min[2]))*.5f;
    f32 dx = .46f + fabsf(r->nz)*(r->max[0]-r->min[0])*.45f;
    f32 dz = .46f + fabsf(r->nx)*(r->max[2]-r->min[2])*.45f;
    za_aabb b = { {x-dx,y+.22f,z-dz}, {x+dx,top-.2f,z+dz} };
    return za_frustum_test_aabb(frustum, b);
}

/* The last instance carries the cab origin and its two horizontal axes.
   Work in that frame to account for varying lot sizes and rotations. */
bool za_room_in_cabin(const za_scene *s, const za_scene_room *room, za_vec3 point) {
    if (!room || !(room->flags & ZA_ROOM_LIFT)) return false;
    const f32 *m = s->inst_models[room->first_instance+room->instance_count-1].m;
    f32 x = point.x-m[12], z = point.z-m[14];
    f32 depth = x*m[0]+z*m[2], sx2 = m[0]*m[0]+m[2]*m[2];
    f32 side = x*m[8]+z*m[10], sz2 = m[8]*m[8]+m[10]*m[10];
    return depth > -.824f*sx2 && depth < 1.18f*sx2 && fabsf(side) < .996f*sz2;
}

/* A tower references one mesh per storey, then one reusable cab. Its
   closed platform encloses the eye before the first centimetre of travel. */
static void cull_tower(za_scene *scene, const za_scene_room *r, const za_frustum *frustum,
                       bool inside, za_vec3 eye, bool through, u32 *count) {
    const za_lift *lift = &scene->lift;
    bool riding = lift->moving && lift->room == r;
    u32 floor = inside ? za_room_level_at(scene, r, eye.y) : 0;
    /* A detached camera or a scenic view may be on a landing while the
       player is in transit. Only an eye in the sealed cabin loses the floor. */
    bool sealed = riding && lift->closed >= 1.f;
    bool enclosed = sealed && inside && eye.y >= lift->y && eye.y < lift->y+2.7f &&
                    za_room_in_cabin(scene, r, eye);
    if (inside) scene->indoor_only = enclosed || (floor ? !sees_panorama(scene,r,floor,frustum) : !through);
    if (!enclosed) scene->visible_inst[(*count)++] = r->first_instance + floor;
    u32 cab = r->first_instance + r->instance_count - 1;
    scene->inst_models[cab].m[13] = enclosed ? lift->y : za_room_level_y(scene, r, floor);
    scene->visible_inst[(*count)++] = cab;
}

/* Each closed, opaque wall defines a cone of space hidden from the eye.
   Reject a porch only when all eight corners of its bounds lie inside one
   cone and beyond its wall. No screen-size threshold or distance popping. */
typedef struct wall_cone {
    f32 distance, left, right, bottom, top;
    bool along_x, reverse;
} wall_cone;

static u32 add_walls(wall_cone *dst, const za_scene_room *r, f32 top, za_vec3 eye) {
    u32 count = 0;
    for (u32 axis = 0; axis <= 2; axis += 2) {
        f32 origin = axis ? eye.z : eye.x;
        f32 across = axis ? eye.x : eye.z;
        bool reverse = origin > r->max[axis];
        f32 d = reverse ? origin - r->max[axis] : r->min[axis] - origin;
        if (d < .32f) continue;
        f32 inv = 1.f / d;
        dst[count++] = (wall_cone) {
            d + .18f,
            (r->min[2-axis] + .14f - across) * inv, (r->max[2-axis] - .14f - across) * inv,
            (r->min[1] + .031f - eye.y) * inv, (top - .18f - eye.y) * inv,
            axis == 0, reverse
        };
    }
    return count;
}

static bool hidden_by_wall(const wall_cone *walls, u32 count, za_vec3 eye, za_aabb b) {
    za_vec3 lo = za_v3_sub(b.min, eye), hi = za_v3_sub(b.max, eye);
    for (u32 i = 0; i < count; ++i) {
        const wall_cone *w = walls + i;
        f32 a = w->along_x ? lo.x : lo.z, z = w->along_x ? hi.x : hi.z;
        f32 near_d = w->reverse ? -z : a;
        if (near_d <= w->distance) continue;
        f32 far_d = w->reverse ? -a : z;
        f32 left = w->along_x ? lo.z : lo.x, right = w->along_x ? hi.z : hi.x;
        if (left  < w->left  * (w->left  < 0 ? near_d : far_d) ||
            right > w->right * (w->right > 0 ? near_d : far_d)) continue;
        if (lo.y >= w->bottom * (w->bottom < 0 ? near_d : far_d) &&
            hi.y <= w->top    * (w->top    > 0 ? near_d : far_d)) return true;
    }
    return false;
}

/* Form a second, conservative frustum through the entire jamb. Test
   exterior decorations against its four planes, keeping the opaque shell
   and all shadow casters even when the opening is almost closed. */
static bool doorway_cone(const za_scene_room *r, za_vec3 eye, wall_cone *w) {
    bool along_x = fabsf(r->nx) > .5f;
    f32 facing = along_x ? r->nx : r->nz;
    f32 x = r->door[0]-eye.x, z = r->door[2]-eye.z;
    f32 d = (along_x ? x : z) * facing;
    if (d < .5f) return false;
    f32 c = along_x ? z : x;
    f32 y = r->door[1]-eye.y;
    *w = (wall_cone) {
        d-.32f,
        (c-r->half_width-.15f)/d, (c+r->half_width+.15f)/d,
        (y-.12f)/d, (y+r->height+.15f)/d,
        along_x, facing < 0.f
    };
    return true;
}

static bool outside_doorway(const wall_cone *w, za_vec3 eye, za_aabb b) {
    za_vec3 lo = za_v3_sub(b.min, eye), hi = za_v3_sub(b.max, eye);
    f32 a = w->along_x ? lo.x : lo.z, z = w->along_x ? hi.x : hi.z;
    f32 far_d = w->reverse ? -a : z;
    if (far_d < w->distance) return true;
    f32 near_d = ZA_MAX(w->distance, w->reverse ? -z : a);
    f32 left = w->along_x ? lo.z : lo.x, right = w->along_x ? hi.z : hi.x;
    return right < w->left   * (w->left   > 0 ? near_d : far_d) ||
           left  > w->right  * (w->right  < 0 ? near_d : far_d) ||
           hi.y  < w->bottom * (w->bottom > 0 ? near_d : far_d) ||
           lo.y  > w->top    * (w->top    < 0 ? near_d : far_d);
}

void za_scene_cull(za_scene *scene, const za_camera_state *camera) {
    if (!scene) return;
    const za_frustum *frustum = camera ? &camera->frustum : NULL;
    u32 count = 0;
    wall_cone walls[72];
    u32 wall_count = 0;
    scene->active_count = scene->street_count;
    scene->indoor_only = false;
    scene->eye_room = scene->player_room = scene->near_door = NULL;
    if (scene->asset.rooms) {
        za_vec3 eye = camera ? camera->eye : za_v3(0,0,0);
        za_vec3 player = scene->char_count ? scene->chars[scene->player_idx].pos : eye;
        f32 closest = 3.2f * 3.2f;
        for (u32 i = 0; i < scene->asset.header->room_count; ++i) {
            const za_scene_room *r = &scene->asset.rooms[i];
            bool inside = camera && in_room(r, eye);
            bool occupied = in_room(r, player);
            if (occupied) scene->player_room = r;
            f32 gap = door_gap(r, player);
            if (gap < closest && (player.x-r->door[0])*r->nx + (player.z-r->door[2])*r->nz >= 0) {
                scene->near_door = r;
                closest = gap;
            }
            if (camera) {
                f32 eye_gap = door_gap(r, eye);
                gap = ZA_MIN(gap, eye_gap);
                /* A long orbit may straddle the wall with both endpoints far
                   from the opening. Keep the line of sight unobstructed. */
                if (inside != occupied && gap < 28.f &&
                    za_v3_len_sq(za_v3_sub(player, eye)) < 110.f) gap = 0;
            }
            u8 open = gap >= 10.24f ? 0 : (u8)(255.5f - 255.f*za_smoothstep(1.05f, 3.2f, sqrtf(gap)));
            if (open && (r->flags & ZA_ROOM_LIFT) && za_room_level_at(scene, r, ZA_MIN(eye.y, player.y))) open = 0;
            scene->door_open[i] = open;
            if (camera && !inside && !open && !(r->flags & ZA_ROOM_LOOKOUT) &&
                wall_count + 2 <= ZA_ARRAY_LEN(walls) &&
                fabsf(eye.x - r->door[0]) < 43.f && fabsf(eye.z - r->door[2]) < 43.f) {
                f32 top = r->wall_height_cm ? r->min[1] + r->wall_height_cm*.01f : r->max[1];
                za_aabb shell = { {r->min[0],r->min[1],r->min[2]}, {r->max[0],top,r->max[2]} };
                if (za_frustum_test_aabb(frustum, shell)) wall_count += add_walls(walls+wall_count, r, top, eye);
            }
            bool view_through = open && sees_door(r, frustum);
            if (!inside && !view_through) continue;
            if (scene->hosts[i] && (view_through || !za_room_level_at(scene,r,eye.y)))
                scene->active_chars[scene->active_count++] = scene->hosts[i]-1;
            if (inside) {
                scene->eye_room = r;
                scene->indoor_only = !view_through;
            }
            if (r->flags & ZA_ROOM_LIFT) {
                cull_tower(scene, r, frustum, inside, eye, view_through, &count);
                continue;
            }
            for (u32 j = r->first_instance; j < r->first_instance + r->instance_count; ++j) {
                if (!frustum || za_frustum_test_aabb(frustum, scene->inst_bounds[j]))
                    scene->visible_inst[count++] = j;
            }
        }
    }
    u32 exterior = scene->exterior_count;
    wall_cone portal = {0};
    bool clip = false;
    if (scene->eye_room) {
        if (za_room_level_at(scene,scene->eye_room,camera->eye.y)) {
            if (scene->indoor_only) exterior = 0;
        } else if (!scene->indoor_only) {
            clip = doorway_cone(scene->eye_room,camera->eye,&portal);
        }
    }
    for (u32 i = 0; i < exterior; ++i) {
        u32 flags = scene->inst_flags[i];
        if (flags & ZA_INST_INTERIOR) continue;
        if (scene->indoor_only && !(flags & ZA_INST_DOORS)) continue;
        if (scene->inst_mesh_idx[i] >= scene->mesh_count) continue;
        za_aabb bounds = instance_bounds(scene, i);
        if (frustum && !za_frustum_test_aabb(frustum, bounds)) continue;
        if (clip && !(flags & (ZA_INST_CAST_SHADOW | ZA_INST_DOORS)) &&
            outside_doorway(&portal,camera->eye,bounds)) continue;
        if ((flags & ZA_INST_FRONTAGE) && wall_count && hidden_by_wall(walls, wall_count, camera->eye, bounds)) continue;
        scene->visible_inst[count++] = i;
    }
    scene->visible_inst_count = count;
}

static f32 sample_floor(const za_scene *scene, f32 x, f32 z, f32 fallback_y, f32 max_step, u32 n) {
    if (!scene || !scene->asset.header) return fallback_y;
    f32 best_y = fallback_y;
    bool hit = false;
    for (u32 i = 0; i < n; ++i) {
        const za_scene_ramp *r = &scene->asset.ramps[i];
        if (x < r->min_x || x > r->max_x || z < r->min_z || z > r->max_z) continue;
        f32 dx = r->max_x - r->min_x;
        f32 dz = r->max_z - r->min_z;
        f32 tx = dx > 1e-5f ? (x - r->min_x) / dx : 0.0f;
        f32 tz = dz > 1e-5f ? (z - r->min_z) / dz : 0.0f;
        f32 y0 = za_lerp(r->y00, r->y10, tx);
        f32 y1 = za_lerp(r->y01, r->y11, tx);
        f32 y = za_lerp(y0, y1, tz);
        if ((r->flags & ZA_RAMP_UPPER) && y > max_step) continue;
        if (!hit || y > best_y) {
            best_y = y;
            hit = true;
        }
    }
    return best_y;
}

f32 za_scene_sample_ground(const za_scene *scene, f32 x, f32 z, f32 fallback_y) {
    return sample_floor(scene, x, z, fallback_y, -1e6f, scene ? scene->ground_count : 0);
}

f32 za_scene_floor_at(const za_scene *scene, za_vec3 point) {
    if (!scene || !scene->asset.header) return 0.f;
    if (point.y > 2.5f && scene->asset.rooms) {
        const za_scene_room *r = za_scene_room_at(scene, point);
        if (r && (r->flags & ZA_ROOM_LIFT)) return za_room_level_y(scene, r, za_room_level_at(scene, r, point.y));
    }
    return sample_floor(scene, point.x, point.z, 0.f, point.y+.55f, scene->asset.header->ramp_count);
}

/* Overhead collision is separate from the horizontal sweep. An airborne
   player can move into the lintel from either side even after jump apex. */
f32 za_scene_jump_ceiling(const za_scene *scene, za_vec3 feet, f32 radius, f32 height) {
    za_neighbors nearby = za_scene_neighbors(scene, feet, radius);
    f32 ceiling = 1e6f;
    for (u32 j = 0; j < nearby.count; ++j) {
        u32 i = nearby.ids ? nearby.ids[j] : j;
        const za_scene_collider *b = &scene->asset.colliders[i];
        if (!(b->flags & ZA_COLLIDER_CAMERA_ONLY) || b->min[1] >= ceiling ||
            b->min[1] < feet.y+1.f) continue;
        f32 dx = feet.x - za_clampf(feet.x, b->min[0], b->max[0]);
        f32 dz = feet.z - za_clampf(feet.z, b->min[2], b->max[2]);
        if (dx*dx + dz*dz <= radius*radius) ceiling = b->min[1];
    }
    return ceiling - height;
}

za_vec3 za_scene_resolve_collisions(const za_scene *scene, za_vec3 pos, f32 radius, f32 height) {
    if (!scene || !scene->asset.header) return pos;
    za_neighbors nearby = za_scene_neighbors(scene, pos, radius*2);
    f32 y0 = pos.y + 0.15f;
    f32 y1 = pos.y + height;
    for (u32 j = 0; j < nearby.count; ++j) {
        u32 i = nearby.ids ? nearby.ids[j] : j;
        const za_scene_collider *c = &scene->asset.colliders[i];
        if (c->flags & ZA_COLLIDER_CAMERA_ONLY) continue;
        if (y1 <= c->min[1] || y0 >= c->max[1]) continue;
        f32 cx = za_clampf(pos.x, c->min[0], c->max[0]);
        f32 cz = za_clampf(pos.z, c->min[2], c->max[2]);
        f32 dx = pos.x - cx;
        f32 dz = pos.z - cz;
        f32 d2 = dx * dx + dz * dz;
        if (d2 >= radius * radius) continue;
        if (d2 > 1e-8f) {
            f32 d = sqrtf(d2);
            f32 push = radius - d;
            pos.x += (dx / d) * push;
            pos.z += (dz / d) * push;
        } else {
            f32 pl = pos.x - c->min[0];
            f32 pr = c->max[0] - pos.x;
            f32 pf = pos.z - c->min[2];
            f32 pb = c->max[2] - pos.z;
            f32 m = ZA_MIN(ZA_MIN(pl, pr), ZA_MIN(pf, pb));
            if (m == pl) pos.x = c->min[0] - radius;
            else if (m == pr) pos.x = c->max[0] + radius;
            else if (m == pf) pos.z = c->min[2] - radius;
            else pos.z = c->max[2] + radius;
        }
    }
    return pos;
}

za_vec3 za_scene_sun_dir(const za_scene *scene, za_mood mood) {
    u32 idx = mood < ZA_MOOD_COUNT ? (u32)mood : 0u;
    return scene ? scene->sun_dir[idx] : za_v3_norm(za_v3(0.45f, 0.72f, 0.52f));
}

void za_camera_update_matrices(za_camera_state *cam, f32 aspect) {
    if (!cam) return;
    if (aspect < 0.1f) aspect = 16.0f / 9.0f;
    cam->view = za_mat4_look_at_rh(cam->eye, cam->aim, za_v3(0.0f, 1.0f, 0.0f));
    cam->proj = za_mat4_perspective_rh_zo(cam->fov_deg * ZA_DEG2RAD, aspect, cam->near_z, cam->far_z);
    cam->view_proj = za_mat4_mul(cam->proj, cam->view);
    cam->frustum = za_frustum_from_vp(cam->view_proj);
}
