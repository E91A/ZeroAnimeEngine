#include "za_asset.h"
#include "za_platform.h"

static bool span_ok(size_t total, size_t offset, size_t need) {
    return offset <= total && need <= total - offset;
}

static bool mul_ok(size_t a, size_t b, size_t *out) {
    if (a != 0 && b > ((size_t)-1) / a) return false;
    *out = a * b;
    return true;
}

/* The ray builder reads triangle ranges directly and the uploader can pack
   indices to 16 bits. Validate both consumers' assumptions at the file boundary. */
static bool geometry_ok(const u32 *indices, u32 index_count, u32 vertex_count,
                        const za_mesh_submesh *parts, u32 part_count) {
    for (u32 i = 0; i < index_count; ++i) {
        if (indices[i] >= vertex_count) return false;
    }
    for (u32 i = 0; i < part_count; ++i) {
        if (!span_ok(index_count, parts[i].index_offset, parts[i].index_count) ||
            parts[i].index_count % 3u != 0 ||
            !memchr(parts[i].tex_name, 0, sizeof(parts[i].tex_name))) return false;
    }
    return true;
}

static za_result parse_mesh(const u8 *buf, size_t sz, za_mesh_data *out) {
    *out = (za_mesh_data){ .gpu_id = ZA_INVALID_INDEX };
    if (sz < sizeof(za_mesh_header)) return ZA_ERR_FORMAT;

    const za_mesh_header *h = (const za_mesh_header *)buf;
    if (h->magic != ZA_MAGIC_MESH || h->version != ZA_ASSET_VERSION) return ZA_ERR_FORMAT;

    size_t vbytes = 0, ibytes = 0, sbytes = 0;
    if (!mul_ok(h->vertex_count, sizeof(za_mesh_vertex), &vbytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->index_count, sizeof(u32), &ibytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->submesh_count, sizeof(za_mesh_submesh), &sbytes)) return ZA_ERR_FORMAT;

    size_t off = sizeof(za_mesh_header);
    if (!span_ok(sz, off, vbytes)) return ZA_ERR_FORMAT;
    out->vertices = (const za_mesh_vertex *)(buf + off);
    off += vbytes;

    if (!span_ok(sz, off, ibytes)) return ZA_ERR_FORMAT;
    out->indices = (const u32 *)(buf + off);
    off += ibytes;

    if (!span_ok(sz, off, sbytes)) return ZA_ERR_FORMAT;
    out->submeshes = (const za_mesh_submesh *)(buf + off);
    if (!geometry_ok(out->indices, h->index_count, h->vertex_count, out->submeshes, h->submesh_count))
        return ZA_ERR_FORMAT;
    out->header = h;
    out->bounds.min = za_v3(h->aabb_min[0], h->aabb_min[1], h->aabb_min[2]);
    out->bounds.max = za_v3(h->aabb_max[0], h->aabb_max[1], h->aabb_max[2]);
    return ZA_OK;
}

za_result za_asset_load_mesh(za_arena *arena, const char *path, za_mesh_data *out) {
    if (!arena || !path || !out) return ZA_ERR_INVALID;
    const u8 *buf = NULL;
    size_t sz = 0;
    za_result res = za_arena_read_file(arena, path, &buf, &sz);
    return res == ZA_OK ? parse_mesh(buf, sz, out) : res;
}

za_result za_asset_map_mesh(const char *path, za_mesh_data *out) {
    if (!path || !out) return ZA_ERR_INVALID;
    size_t sz = 0;
    const u8 *buf = za_file_map_read(path, &sz);
    if (!buf) return ZA_ERR_IO;
    za_result res = parse_mesh(buf, sz, out);
    if (res != ZA_OK) za_file_unmap(buf);
    return res;
}

void za_asset_unmap_mesh(za_mesh_data *view) {
    if (view->header) za_file_unmap(view->header);
    *view = (za_mesh_data){ .gpu_id = ZA_INVALID_INDEX };
}

za_result za_asset_load_rig(za_arena *arena, const char *path, za_rig_data *out) {
    if (!arena || !path || !out) return ZA_ERR_INVALID;
    memset(out, 0, sizeof(*out));
    out->gpu_id = ZA_INVALID_INDEX;

    const u8 *buf = NULL;
    size_t sz = 0;
    za_result res = za_arena_read_file(arena, path, &buf, &sz);
    if (res != ZA_OK) return res;
    if (sz < sizeof(za_rig_header)) return ZA_ERR_FORMAT;

    const za_rig_header *h = (const za_rig_header *)buf;
    if (h->magic != ZA_MAGIC_RIG || h->version != ZA_ASSET_VERSION) return ZA_ERR_FORMAT;
    if (h->bone_count > ZA_MAX_BONES) return ZA_ERR_FORMAT;

    size_t vbytes = 0, ibytes = 0, bbytes = 0, sbytes = 0;
    if (!mul_ok(h->vertex_count, sizeof(za_rig_vertex), &vbytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->index_count, sizeof(u32), &ibytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->bone_count, sizeof(za_rig_bone), &bbytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->submesh_count, sizeof(za_mesh_submesh), &sbytes)) return ZA_ERR_FORMAT;

    size_t off = sizeof(za_rig_header);
    if (!span_ok(sz, off, vbytes)) return ZA_ERR_FORMAT;
    out->vertices = (const za_rig_vertex *)(buf + off);
    off += vbytes;

    if (!span_ok(sz, off, ibytes)) return ZA_ERR_FORMAT;
    out->indices = (const u32 *)(buf + off);
    off += ibytes;

    if (!span_ok(sz, off, bbytes)) return ZA_ERR_FORMAT;
    out->bones = (const za_rig_bone *)(buf + off);
    off += bbytes;

    if (!span_ok(sz, off, sbytes)) return ZA_ERR_FORMAT;
    out->submeshes = (const za_mesh_submesh *)(buf + off);
    if (!geometry_ok(out->indices, h->index_count, h->vertex_count, out->submeshes, h->submesh_count))
        return ZA_ERR_FORMAT;
    out->header = h;
    out->bounds.min = za_v3(h->aabb_min[0], h->aabb_min[1], h->aabb_min[2]);
    out->bounds.max = za_v3(h->aabb_max[0], h->aabb_max[1], h->aabb_max[2]);
    return ZA_OK;
}

za_result za_asset_load_anim(za_arena *arena, const char *path, za_anim_data *out) {
    if (!arena || !path || !out) return ZA_ERR_INVALID;
    memset(out, 0, sizeof(*out));

    const u8 *buf = NULL;
    size_t sz = 0;
    za_result res = za_arena_read_file(arena, path, &buf, &sz);
    if (res != ZA_OK) return res;
    if (sz < sizeof(za_anim_header)) return ZA_ERR_FORMAT;

    const za_anim_header *h = (const za_anim_header *)buf;
    if (h->magic != ZA_MAGIC_ANIM || h->version != ZA_ASSET_VERSION) return ZA_ERR_FORMAT;
    if (h->bone_count > ZA_MAX_BONES) return ZA_ERR_FORMAT;

    size_t nbytes = 0, total_keys = 0, kbytes = 0, fbytes = 0;
    if (!mul_ok(h->bone_count, 32u, &nbytes)) return ZA_ERR_FORMAT;
    if (!mul_ok(h->frame_count, h->bone_count, &total_keys)) return ZA_ERR_FORMAT;
    if (!mul_ok(total_keys, sizeof(za_trs), &kbytes)) return ZA_ERR_FORMAT;
    if ((h->flags & ZA_ANIM_FLAG_HAS_FACE) && !mul_ok(h->frame_count, sizeof(za_face_frame), &fbytes)) {
        return ZA_ERR_FORMAT;
    }

    size_t off = sizeof(za_anim_header);
    if (!span_ok(sz, off, nbytes)) return ZA_ERR_FORMAT;
    out->bone_names = (const char (*)[32])(buf + off);
    off += nbytes;

    if (!span_ok(sz, off, kbytes)) return ZA_ERR_FORMAT;
    out->frames = (const za_trs *)(buf + off);
    off += kbytes;

    if (fbytes > 0) {
        if (!span_ok(sz, off, fbytes)) return ZA_ERR_FORMAT;
        out->face_frames = (const za_face_frame *)(buf + off);
    }
    out->header = h;
    return ZA_OK;
}

static za_result parse_texture(const u8 *buf, size_t sz, za_tex_data *out) {
    if (sz < sizeof(za_tex_header)) return ZA_ERR_FORMAT;

    const za_tex_header *h = (const za_tex_header *)buf;
    if (h->magic != ZA_MAGIC_TEX || h->version != ZA_ASSET_VERSION) return ZA_ERR_FORMAT;
    if (h->width == 0 || h->height == 0 || h->data_bytes == 0) return ZA_ERR_FORMAT;
    if ((u64)h->width * h->height > h->data_bytes / 4u) return ZA_ERR_FORMAT;
    if (!span_ok(sz, sizeof(za_tex_header), h->data_bytes)) return ZA_ERR_FORMAT;

    out->header = h;
    out->pixels = buf + sizeof(za_tex_header);
    return ZA_OK;
}

za_result za_asset_load_tex(za_arena *arena, const char *path, za_tex_data *out) {
    if (!arena || !path || !out) return ZA_ERR_INVALID;
    memset(out, 0, sizeof(*out));
    out->gpu_id = ZA_INVALID_INDEX;

    u8 *buf = NULL;
    size_t sz = 0;
    za_result res = za_file_read_all(arena, path, &buf, &sz);
    if (res != ZA_OK) return res;
    return parse_texture(buf, sz, out);
}

/* The mapping owns the pixel pointer. Sample only the touched pages while
   building the world, then remap a single texture for its GPU upload. */
za_result za_asset_map_tex(const char *path, za_tex_data *out) {
    if (!path || !out) return ZA_ERR_INVALID;
    *out = (za_tex_data){ .gpu_id = ZA_INVALID_INDEX };
    size_t sz = 0;
    const u8 *buf = za_file_map_read(path, &sz);
    if (!buf) return ZA_ERR_IO;
    za_result res = parse_texture(buf, sz, out);
    if (res != ZA_OK) za_file_unmap(buf);
    return res;
}

void za_asset_unmap_tex(za_tex_data *view) {
    if (view->header) za_file_unmap(view->header);
    view->header = NULL;
    view->pixels = NULL;
}

za_result za_asset_load_scene(za_arena *arena, const char *path, za_scene_asset *out) {
    if (!arena || !path || !out) return ZA_ERR_INVALID;
    memset(out, 0, sizeof(*out));

    u8 *buf = NULL;
    size_t sz = 0;
    za_result res = za_file_read_all(arena, path, &buf, &sz);
    if (res != ZA_OK) return res;
    if (sz < sizeof(za_scene_header)) return ZA_ERR_FORMAT;

    const za_scene_header *h = (const za_scene_header *)buf;
    if (h->magic != ZA_MAGIC_SCENE || h->version != ZA_ASSET_VERSION) return ZA_ERR_FORMAT;

    size_t off = sizeof(za_scene_header);
    size_t bytes = 0;

    if (!mul_ok(h->mesh_count, sizeof(za_asset_ref), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->mesh_refs = (const za_asset_ref *)(buf + off);
    off += bytes;

    if (!mul_ok(h->tex_count, sizeof(za_asset_ref), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->tex_refs = (const za_asset_ref *)(buf + off);
    off += bytes;

    if (!mul_ok(h->rig_count, sizeof(za_asset_ref), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->rig_refs = (const za_asset_ref *)(buf + off);
    off += bytes;

    if (!mul_ok(h->anim_count, sizeof(za_asset_ref), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->anim_refs = (const za_asset_ref *)(buf + off);
    off += bytes;

    if (!mul_ok(h->instance_count, sizeof(za_scene_instance_desc), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->instances = (const za_scene_instance_desc *)(buf + off);
    off += bytes;
    u32 frontages = 0;
    for (u32 i = 0; i < h->instance_count; ++i) {
        const za_scene_instance_desc *d = &out->instances[i];
        if ((d->flags & ZA_INST_FRONTAGE) &&
            (d->flags != (ZA_INST_FRONTAGE | ZA_INST_SCENERY | ZA_INST_NO_OUTLINE) ||
             d->mesh_idx >= h->mesh_count || ++frontages > ZA_MAX_ROOMS))
            return ZA_ERR_FORMAT;
    }

    if (!mul_ok(h->char_count, sizeof(za_scene_char_desc), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->chars = (const za_scene_char_desc *)(buf + off);
    off += bytes;

    if (!mul_ok(h->collider_count, sizeof(za_scene_collider), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->colliders = (const za_scene_collider *)(buf + off);
    off += bytes;

    if (!mul_ok(h->ramp_count, sizeof(za_scene_ramp), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->ramps = (const za_scene_ramp *)(buf + off);
    off += bytes;

    if (!mul_ok(h->camera_count, sizeof(za_scene_camera_desc), &bytes) || !span_ok(sz, off, bytes)) return ZA_ERR_FORMAT;
    out->cameras = (const za_scene_camera_desc *)(buf + off);
    off += bytes;
    if (h->room_count) {
        if (!(h->flags & ZA_SCENE_ROOMS) || h->room_count > ZA_MAX_ROOMS ||
            !mul_ok(h->room_count, sizeof(za_scene_room), &bytes) || !span_ok(sz, off, bytes))
            return ZA_ERR_FORMAT;
        out->rooms = (const za_scene_room *)(buf + off);
        for (u32 i = 0; i < h->room_count; ++i) {
            const za_scene_room *room = &out->rooms[i];
            if (room->name[31] || !room->instance_count || room->first_instance >= h->instance_count ||
                (i && room->first_instance < out->rooms[i-1].first_instance + out->rooms[i-1].instance_count) ||
                room->instance_count > h->instance_count - room->first_instance ||
                !(room->half_width > 0 && room->height > 0) ||
                !(fabsf(room->nx*room->nx + room->nz*room->nz - 1.f) < .001f))
                return ZA_ERR_FORMAT;
            for (u32 k = 0; k < 3; ++k)
                if (!(room->min[k] < room->max[k] && room->door[k] >= room->min[k] - .01f &&
                      room->door[k] <= room->max[k] + .01f)) return ZA_ERR_FORMAT;
            if (room->flags & ZA_ROOM_LIFT) {
                if (room->instance_count < 3u) return ZA_ERR_FORMAT;
                u32 stops = room->instance_count - 1u;
                f32 prev = room->min[1];
                for (u32 level = 0; level < stops; ++level) {
                    const f32 y = out->instances[room->first_instance + level].model[13];
                    if (!(level ? y-prev >= 2.8f : fabsf(y-prev) < .01f)) return ZA_ERR_FORMAT;
                    prev = y;
                }
                if (!(room->max[1] - prev >= 2.8f)) return ZA_ERR_FORMAT;
            }
            for (u32 k = 0; k < room->instance_count; ++k) {
                const za_scene_instance_desc *d = &out->instances[room->first_instance + k];
                bool cab = (room->flags & ZA_ROOM_LIFT) && k+1 == room->instance_count;
                if (!(d->flags & ZA_INST_INTERIOR) || d->mesh_idx >= h->mesh_count ||
                    !!(d->flags & ZA_INST_LIFT) != cab) return ZA_ERR_FORMAT;
            }
        }
    }
    out->header = h;
    return ZA_OK;
}
