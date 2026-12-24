#include "za_bvh.h"
#include "za_scene.h"
#include "za_platform.h"
#include <stdlib.h>
#include <float.h>

#define ZA_BVH_BINS      8u
#define ZA_BVH_LEAF_MAX  4u
#define ZA_BVH_MAX_DEPTH 48u

typedef struct za_bvh_build_task {
    u32 node_idx;
    u32 start;
    u32 count;
    u32 depth;
} za_bvh_build_task;

typedef struct za_bvh_bin {
    za_vec3 bmin;
    za_vec3 bmax;
    u32 count;
} za_bvh_bin;

static f32 aabb_area(za_vec3 bmin, za_vec3 bmax) {
    f32 dx = ZA_MAX(0.0f, bmax.x - bmin.x);
    f32 dy = ZA_MAX(0.0f, bmax.y - bmin.y);
    f32 dz = ZA_MAX(0.0f, bmax.z - bmin.z);
    return 2.0f * (dx * dy + dy * dz + dz * dx);
}

static void aabb_grow(za_vec3 *bmin, za_vec3 *bmax, za_vec3 p) {
    bmin->x = ZA_MIN(bmin->x, p.x);
    bmin->y = ZA_MIN(bmin->y, p.y);
    bmin->z = ZA_MIN(bmin->z, p.z);
    bmax->x = ZA_MAX(bmax->x, p.x);
    bmax->y = ZA_MAX(bmax->y, p.y);
    bmax->z = ZA_MAX(bmax->z, p.z);
}

static void aabb_merge(za_vec3 *bmin, za_vec3 *bmax, za_vec3 cmin, za_vec3 cmax) {
    bmin->x = ZA_MIN(bmin->x, cmin.x);
    bmin->y = ZA_MIN(bmin->y, cmin.y);
    bmin->z = ZA_MIN(bmin->z, cmin.z);
    bmax->x = ZA_MAX(bmax->x, cmax.x);
    bmax->y = ZA_MAX(bmax->y, cmax.y);
    bmax->z = ZA_MAX(bmax->z, cmax.z);
}

static f32 v3_axis(za_vec3 v, u32 axis) {
    return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
}

static const za_tex_data *find_submesh_tex(const za_scene *scene, u32 override_idx, const char *tex_name) {
    if (override_idx != ZA_INVALID_INDEX && override_idx < scene->tex_count) {
        return &scene->textures[override_idx];
    }
    if (!tex_name || !tex_name[0]) return NULL;
    for (u32 i = 0; i < scene->tex_count; ++i) {
        const char *p = scene->asset.tex_refs[i].path;
        const char *base = p;
        for (const char *s = p; *s; ++s) {
            if (*s == '/' || *s == '\\') base = s + 1;
        }
        if (strcmp(base, tex_name) == 0 || strcmp(p, tex_name) == 0) {
            return &scene->textures[i];
        }
    }
    return NULL;
}

static u32 pack_tri_color(const za_mesh_vertex *a, const za_mesh_vertex *b, const za_mesh_vertex *c,
                          const za_mesh_submesh *sub, u32 inst_tint, const za_tex_data *tex) {
    f32 r = ((f32)a->color[0] + (f32)b->color[0] + (f32)c->color[0]) * (1.0f / (3.0f * 255.0f));
    f32 g = ((f32)a->color[1] + (f32)b->color[1] + (f32)c->color[1]) * (1.0f / (3.0f * 255.0f));
    f32 bl = ((f32)a->color[2] + (f32)b->color[2] + (f32)c->color[2]) * (1.0f / (3.0f * 255.0f));
    r *= sub->tint[0] * ((f32)(inst_tint & 0xFFu) / 255.0f);
    g *= sub->tint[1] * ((f32)((inst_tint >> 8) & 0xFFu) / 255.0f);
    bl *= sub->tint[2] * ((f32)((inst_tint >> 16) & 0xFFu) / 255.0f);
    if (tex && tex->header && tex->pixels) {
        f32 u = (a->uv[0] + b->uv[0] + c->uv[0]) * (1.0f / 3.0f);
        f32 v = (a->uv[1] + b->uv[1] + c->uv[1]) * (1.0f / 3.0f);
        u = u - floorf(u);
        v = v - floorf(v);
        u32 tx = (u32)za_clampf(u * (f32)tex->header->width, 0.0f, (f32)(tex->header->width - 1u));
        u32 py = (u32)za_clampf(v * (f32)tex->header->height, 0.0f, (f32)(tex->header->height - 1u));
        const u8 *px = tex->pixels + ((size_t)py * tex->header->width + tx) * 4u;
        r *= (f32)px[0] / 255.0f;
        g *= (f32)px[1] / 255.0f;
        bl *= (f32)px[2] / 255.0f;
    }
    u32 ri = (u32)za_clampf(r * 255.0f + 0.5f, 0.0f, 255.0f);
    u32 gi = (u32)za_clampf(g * 255.0f + 0.5f, 0.0f, 255.0f);
    u32 bi = (u32)za_clampf(bl * 255.0f + 0.5f, 0.0f, 255.0f);
    return ri | (gi << 8) | (bi << 16) | 0xFF000000u;
}

static bool skip_material(u32 mat) {
    return mat == ZA_MAT_WATER || mat == ZA_MAT_GLASS;
}

za_result za_bvh_build_scene(za_arena *arena, const za_scene *scene, za_bvh *out) {
    if (!arena || !scene || !out || (scene->mesh_count && !scene->meshes)) return ZA_ERR_INVALID;
    memset(out, 0, sizeof(*out));
    u64 t0 = za_time_now();

    u32 max_tris = 0;
    for (u32 i = 0; i < scene->inst_count; ++i) {
        u32 mi = scene->inst_mesh_idx[i];
        if (mi >= scene->mesh_count) continue;
        if (!za_instance_in_bvh(scene->inst_flags[i])) continue;
        const za_mesh_data *m = &scene->meshes[mi];
        for (u32 s = 0; s < m->header->submesh_count; ++s) {
            if (!skip_material(m->submeshes[s].mat_type)) {
                u32 count = m->submeshes[s].index_count / 3u;
                if (count > UINT32_MAX / 2u - max_tris) return ZA_ERR_MEMORY;
                max_tris += count;
            }
        }
    }
    if (max_tris == 0) return ZA_OK;

    za_bvh_tri *src_tris = (za_bvh_tri *)malloc((size_t)max_tris * sizeof(za_bvh_tri));
    za_vec3 *centroids = (za_vec3 *)malloc((size_t)max_tris * sizeof(za_vec3));
    u32 *order = (u32 *)malloc((size_t)max_tris * sizeof(u32));
    if (!src_tris || !centroids || !order) {
        free(src_tris); free(centroids); free(order);
        return ZA_ERR_MEMORY;
    }

    u32 tri_count = 0;
    for (u32 i = 0; i < scene->inst_count; ++i) {
        u32 mi = scene->inst_mesh_idx[i];
        if (mi >= scene->mesh_count) continue;
        u32 iflags = scene->inst_flags[i];
        if (!za_instance_in_bvh(iflags)) continue;
        const za_mesh_data *m = &scene->meshes[mi];
        za_mat4 mdl = scene->inst_models[i];
        u32 tint = scene->inst_tint[i];
        u32 tex_ov = scene->inst_tex_idx[i];

        for (u32 s = 0; s < m->header->submesh_count; ++s) {
            const za_mesh_submesh *sub = &m->submeshes[s];
            if (skip_material(sub->mat_type)) continue;
            const za_tex_data *tex = find_submesh_tex(scene, tex_ov, sub->tex_name);
            u32 sub_tris = sub->index_count / 3u;
            for (u32 t = 0; t < sub_tris; ++t) {
                u32 idx0 = m->indices[sub->index_offset + t * 3u + 0u];
                u32 idx1 = m->indices[sub->index_offset + t * 3u + 1u];
                u32 idx2 = m->indices[sub->index_offset + t * 3u + 2u];
                if (idx0 >= m->header->vertex_count ||
                    idx1 >= m->header->vertex_count ||
                    idx2 >= m->header->vertex_count) continue;
                const za_mesh_vertex *va = &m->vertices[idx0];
                const za_mesh_vertex *vb = &m->vertices[idx1];
                const za_mesh_vertex *vc = &m->vertices[idx2];

                za_vec3 p0 = za_mat4_mul_point(mdl, za_v3(va->pos[0], va->pos[1], va->pos[2]));
                za_vec3 p1 = za_mat4_mul_point(mdl, za_v3(vb->pos[0], vb->pos[1], vb->pos[2]));
                za_vec3 p2 = za_mat4_mul_point(mdl, za_v3(vc->pos[0], vc->pos[1], vc->pos[2]));
                za_vec3 e1 = za_v3_sub(p1, p0);
                za_vec3 e2 = za_v3_sub(p2, p0);
                za_vec3 cn = za_v3_cross(e1, e2);
                f32 len2 = za_v3_len_sq(cn);
                if (len2 < 1e-12f) continue;

                za_bvh_tri *gt = &src_tris[tri_count];
                gt->v0[0] = p0.x; gt->v0[1] = p0.y; gt->v0[2] = p0.z;
                gt->e1[0] = e1.x; gt->e1[1] = e1.y; gt->e1[2] = e1.z;
                gt->e2[0] = e2.x; gt->e2[1] = e2.y; gt->e2[2] = e2.z;
                gt->color_pack = pack_tri_color(va, vb, vc, sub, tint, tex);
                gt->mat_type = sub->mat_type;
                gt->emissive = (sub->mat_type == ZA_MAT_EMISSIVE) ? 1.6f : 0.0f;
                centroids[tri_count] = za_v3_scale(za_v3_add(za_v3_add(p0, p1), p2), 1.0f / 3.0f);
                order[tri_count] = tri_count;
                ++tri_count;
            }
        }
    }

    if (tri_count == 0) {
        free(src_tris); free(centroids); free(order);
        return ZA_OK;
    }

    u32 max_nodes = tri_count * 2u;
    za_bvh_node *tmp_nodes = (za_bvh_node *)malloc((size_t)max_nodes * sizeof(za_bvh_node));
    if (!tmp_nodes) {
        free(src_tris); free(centroids); free(order);
        return ZA_ERR_MEMORY;
    }

    /* Each split leaves a sibling and a completion marker on the stack. */
    za_bvh_build_task stack[2u * ZA_BVH_MAX_DEPTH + 1u];
    u32 sp = 0, node_count = 0;
    stack[sp++] = (za_bvh_build_task){ 0, 0, tri_count, 0 };

    while (sp > 0) {
        za_bvh_build_task task = stack[--sp];
        if (task.count == 0) {
            tmp_nodes[task.node_idx].offset = node_count;
            continue;
        }
        za_vec3 bmin = za_v3(FLT_MAX, FLT_MAX, FLT_MAX);
        za_vec3 bmax = za_v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        za_vec3 cmin = bmin;
        za_vec3 cmax = bmax;

        for (u32 i = 0; i < task.count; ++i) {
            u32 ti = order[task.start + i];
            const za_bvh_tri *gt = &src_tris[ti];
            za_vec3 p0 = za_v3(gt->v0[0], gt->v0[1], gt->v0[2]);
            za_vec3 p1 = za_v3(p0.x + gt->e1[0], p0.y + gt->e1[1], p0.z + gt->e1[2]);
            za_vec3 p2 = za_v3(p0.x + gt->e2[0], p0.y + gt->e2[1], p0.z + gt->e2[2]);
            aabb_grow(&bmin, &bmax, p0);
            aabb_grow(&bmin, &bmax, p1);
            aabb_grow(&bmin, &bmax, p2);
            aabb_grow(&cmin, &cmax, centroids[ti]);
        }

        u32 index = node_count++;
        za_bvh_node *node = &tmp_nodes[index];
        node->bmin[0] = bmin.x; node->bmin[1] = bmin.y; node->bmin[2] = bmin.z;
        node->bmax[0] = bmax.x; node->bmax[1] = bmax.y; node->bmax[2] = bmax.z;

        if (task.count <= ZA_BVH_LEAF_MAX || task.depth >= ZA_BVH_MAX_DEPTH) {
            node->offset = task.start;
            node->tri_count = task.count;
            continue;
        }

        f32 parent_area = aabb_area(bmin, bmax);
        f32 best_cost = (f32)task.count;
        u32 best_axis = 0;
        f32 best_pos = 0.0f;
        bool found_split = false;

        if (parent_area > 1e-6f) {
            for (u32 axis = 0; axis < 3u; ++axis) {
                f32 lo = v3_axis(cmin, axis);
                f32 hi = v3_axis(cmax, axis);
                f32 span = hi - lo;
                if (span < 1e-5f) continue;

                za_bvh_bin bins[ZA_BVH_BINS];
                for (u32 b = 0; b < ZA_BVH_BINS; ++b) {
                    bins[b].bmin = za_v3(FLT_MAX, FLT_MAX, FLT_MAX);
                    bins[b].bmax = za_v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
                    bins[b].count = 0;
                }
                f32 scale = (f32)ZA_BVH_BINS / span;
                for (u32 i = 0; i < task.count; ++i) {
                    u32 ti = order[task.start + i];
                    u32 bi = (u32)za_clampf((v3_axis(centroids[ti], axis) - lo) * scale, 0.0f, (f32)(ZA_BVH_BINS - 1u));
                    const za_bvh_tri *gt = &src_tris[ti];
                    za_vec3 p0 = za_v3(gt->v0[0], gt->v0[1], gt->v0[2]);
                    za_vec3 p1 = za_v3(p0.x + gt->e1[0], p0.y + gt->e1[1], p0.z + gt->e1[2]);
                    za_vec3 p2 = za_v3(p0.x + gt->e2[0], p0.y + gt->e2[1], p0.z + gt->e2[2]);
                    aabb_grow(&bins[bi].bmin, &bins[bi].bmax, p0);
                    aabb_grow(&bins[bi].bmin, &bins[bi].bmax, p1);
                    aabb_grow(&bins[bi].bmin, &bins[bi].bmax, p2);
                    ++bins[bi].count;
                }

                f32 left_area[ZA_BVH_BINS - 1u];
                u32 left_cnt[ZA_BVH_BINS - 1u];
                za_vec3 lmin = za_v3(FLT_MAX, FLT_MAX, FLT_MAX);
                za_vec3 lmax = za_v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
                u32 sum = 0;
                for (u32 b = 0; b < ZA_BVH_BINS - 1u; ++b) {
                    if (bins[b].count > 0) aabb_merge(&lmin, &lmax, bins[b].bmin, bins[b].bmax);
                    sum += bins[b].count;
                    left_cnt[b] = sum;
                    left_area[b] = sum > 0 ? aabb_area(lmin, lmax) : 0.0f;
                }

                za_vec3 rmin = za_v3(FLT_MAX, FLT_MAX, FLT_MAX);
                za_vec3 rmax = za_v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
                sum = 0;
                for (i32 b = (i32)ZA_BVH_BINS - 2; b >= 0; --b) {
                    if (bins[b + 1].count > 0) aabb_merge(&rmin, &rmax, bins[b + 1].bmin, bins[b + 1].bmax);
                    sum += bins[b + 1].count;
                    if (left_cnt[b] == 0 || sum == 0) continue;
                    f32 ra = aabb_area(rmin, rmax);
                    f32 cost = 0.5f + ((f32)left_cnt[b] * left_area[b] + (f32)sum * ra) / parent_area;
                    if (cost < best_cost) {
                        best_cost = cost;
                        best_axis = axis;
                        best_pos = lo + span * ((f32)(b + 1) / (f32)ZA_BVH_BINS);
                        found_split = true;
                    }
                }
            }
        }

        u32 mid = task.start;
        if (found_split) {
            u32 i = task.start;
            u32 j = task.start + task.count;
            while (i < j) {
                if (v3_axis(centroids[order[i]], best_axis) < best_pos) {
                    ++i;
                } else {
                    --j;
                    u32 tmp = order[i];
                    order[i] = order[j];
                    order[j] = tmp;
                }
            }
            mid = i;
        }
        if (mid == task.start || mid == task.start + task.count) {
            if (task.count <= 16u) {
                node->offset = task.start;
                node->tri_count = task.count;
                continue;
            }
            mid = task.start + task.count / 2u;
        }

        node->tri_count = 0;
        stack[sp++] = (za_bvh_build_task){ index, 0, 0, 0 };
        stack[sp++] = (za_bvh_build_task){ 0, mid, task.start + task.count - mid, task.depth + 1u };
        stack[sp++] = (za_bvh_build_task){ 0, task.start, mid - task.start, task.depth + 1u };
    }

    za_arena_mark mark = za_arena_mark_get(arena);
    za_bvh_node *dst_nodes = za_arena_push(arena, sizeof(za_bvh_node) * node_count, 16);
    za_bvh_tri *dst_tris = za_arena_push(arena, sizeof(za_bvh_tri) * tri_count, 16);
    if (!dst_nodes || !dst_tris) {
        za_arena_mark_pop(arena, mark);
        free(tmp_nodes); free(src_tris); free(centroids); free(order);
        return ZA_ERR_MEMORY;
    }
    memcpy(dst_nodes, tmp_nodes, (size_t)node_count * sizeof(za_bvh_node));
    for (u32 i = 0; i < tri_count; ++i) {
        dst_tris[i] = src_tris[order[i]];
    }

    free(tmp_nodes);
    free(src_tris);
    free(centroids);
    free(order);

    out->nodes = dst_nodes;
    out->tris = dst_tris;
    out->node_count = node_count;
    out->tri_count = tri_count;
    out->bounds.min = za_v3(dst_nodes[0].bmin[0], dst_nodes[0].bmin[1], dst_nodes[0].bmin[2]);
    out->bounds.max = za_v3(dst_nodes[0].bmax[0], dst_nodes[0].bmax[1], dst_nodes[0].bmax[2]);
    out->build_ms = (f32)za_time_diff_ms(t0, za_time_now());
    return ZA_OK;
}

static bool hit_aabb(const f32 bmin[3], const f32 bmax[3], za_vec3 orig, za_vec3 inv_d, f32 tmax) {
    f32 tx1 = (bmin[0] - orig.x) * inv_d.x;
    f32 tx2 = (bmax[0] - orig.x) * inv_d.x;
    f32 tmin = ZA_MIN(tx1, tx2);
    f32 tmx = ZA_MAX(tx1, tx2);
    f32 ty1 = (bmin[1] - orig.y) * inv_d.y;
    f32 ty2 = (bmax[1] - orig.y) * inv_d.y;
    tmin = ZA_MAX(tmin, ZA_MIN(ty1, ty2));
    tmx = ZA_MIN(tmx, ZA_MAX(ty1, ty2));
    f32 tz1 = (bmin[2] - orig.z) * inv_d.z;
    f32 tz2 = (bmax[2] - orig.z) * inv_d.z;
    tmin = ZA_MAX(tmin, ZA_MIN(tz1, tz2));
    tmx = ZA_MIN(tmx, ZA_MAX(tz1, tz2));
    return tmx >= ZA_MAX(0.0f, tmin) && tmin < tmax;
}

bool za_bvh_trace_ray(const za_bvh *bvh, za_vec3 orig, za_vec3 dir, f32 t_max, f32 *out_t, u32 *out_tri) {
    if (!bvh || !bvh->nodes || bvh->node_count == 0) return false;
    za_vec3 inv_d = za_v3(
        fabsf(dir.x) > 1e-8f ? 1.0f / dir.x : (dir.x >= 0.0f ? 1e30f : -1e30f),
        fabsf(dir.y) > 1e-8f ? 1.0f / dir.y : (dir.y >= 0.0f ? 1e30f : -1e30f),
        fabsf(dir.z) > 1e-8f ? 1.0f / dir.z : (dir.z >= 0.0f ? 1e30f : -1e30f)
    );
    f32 best = t_max;
    u32 best_tri = ZA_INVALID_INDEX;

    for (u32 idx = 0; idx < bvh->node_count;) {
        const za_bvh_node *n = &bvh->nodes[idx++];
        if (!hit_aabb(n->bmin, n->bmax, orig, inv_d, best)) {
            if (!n->tri_count) idx = n->offset;
            continue;
        }
        for (u32 i = 0; i < n->tri_count; ++i) {
            u32 ti = n->offset + i;
            const za_bvh_tri *gt = &bvh->tris[ti];
            za_vec3 e1 = za_v3(gt->e1[0], gt->e1[1], gt->e1[2]);
            za_vec3 e2 = za_v3(gt->e2[0], gt->e2[1], gt->e2[2]);
            za_vec3 h = za_v3_cross(dir, e2);
            f32 det = za_v3_dot(e1, h);
            if (fabsf(det) < 1e-8f) continue;
            f32 inv_det = 1.0f / det;
            za_vec3 s = za_v3_sub(orig, za_v3(gt->v0[0], gt->v0[1], gt->v0[2]));
            f32 u = za_v3_dot(s, h) * inv_det;
            if (u < 0.0f || u > 1.0f) continue;
            za_vec3 q = za_v3_cross(s, e1);
            f32 v = za_v3_dot(dir, q) * inv_det;
            if (v < 0.0f || u + v > 1.0f) continue;
            f32 t = za_v3_dot(e2, q) * inv_det;
            if (t > 1e-4f && t < best) {
                best = t;
                best_tri = ti;
            }
        }
    }
    if (best_tri != ZA_INVALID_INDEX) {
        if (out_t) *out_t = best;
        if (out_tri) *out_tri = best_tri;
        return true;
    }
    return false;
}
