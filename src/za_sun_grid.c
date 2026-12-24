#include "za_sun_grid.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct projected { float x, z, y; } projected;

/* Keep the same one-centimetre guard on both sides at either density. */
#define SUN_GUARD_METRES 0.01f

typedef struct edge {
    float x, z, margin;
} edge;

static edge inward_edge(projected a, projected b, float sign, float margin) {
    float x = sign * (a.z - b.z), z = sign * (b.x - a.x);
    return (edge){ x, z, margin * (fabsf(x) + fabsf(z)) };
}

/* A separating edge excludes the whole expanded cell. Passing all three
   edges at the opposite extreme proves coverage. Degenerates use the
   projected bounding box and never prove full coverage. */
static bool rasterize(const za_scene *scene, za_mood mood, za_sun_grid *grid, float scale,
                      za_sun_cell *bounds, u32 *ranges, u32 *indices) {
    const za_bvh *bvh = &scene->bvh;
    u32 base = (u32)mood * ZA_SUN_CELLS + (indices ? bvh->tri_count : 0);
    za_vec3 sun = za_scene_sun_dir(scene, mood);
    *grid = (za_sun_grid){ .direction = sun };
    if (!(sun.y >= 0.1f && fabsf(sun.x) <= 1 && fabsf(sun.z) <= 1) || !scene->asset.header) return false;
    const f32 *spawn = scene->asset.header->spawn_pos;
    if (!(fabsf(spawn[0]) <= 1024 && fabsf(spawn[1]) <= 1024 && fabsf(spawn[2]) <= 1024)) return false;
    const float guard = SUN_GUARD_METRES * scale;
    const float margin = 0.5f + guard;
    float sx = sun.x / sun.y, sz = sun.z / sun.y;
    float x0 = spawn[0] - spawn[1] * sx - ZA_SUN_SIDE * 0.5f / scale;
    float z0 = spawn[2] - spawn[1] * sz - ZA_SUN_SIDE * 0.5f / scale;
    if (bounds) memset(bounds, 0, ZA_SUN_CELLS * sizeof(*bounds));

    /* Bound setup work even for custom meshes containing huge triangles. */
    u32 remaining = 128u * ZA_SUN_CELLS;
    for (u32 i = 0; i < bvh->tri_count; ++i) {
        const za_bvh_tri *t = &bvh->tris[i];
        projected p[3];
        for (u32 j = 0; j < 3; ++j) {
            const float *e = j == 1 ? t->e1 : t->e2;
            float x = t->v0[0] + (j ? e[0] : 0);
            float y = t->v0[1] + (j ? e[1] : 0);
            float z = t->v0[2] + (j ? e[2] : 0);
            if (!(fabsf(x) <= 1024 && fabsf(y) <= 1024 && fabsf(z) <= 1024)) return false;
            p[j] = (projected){ (x - y * sx - x0) * scale, (z - y * sz - z0) * scale, y };
        }
        projected a = p[0], b = p[1], c = p[2];
        int xlo = ZA_MAX(0, (int)floorf(ZA_MIN(a.x, ZA_MIN(b.x, c.x)) - guard));
        int xhi = ZA_MIN(ZA_SUN_SIDE - 1, (int)floorf(ZA_MAX(a.x, ZA_MAX(b.x, c.x)) + guard));
        int zlo = ZA_MAX(0, (int)floorf(ZA_MIN(a.z, ZA_MIN(b.z, c.z)) - guard));
        int zhi = ZA_MIN(ZA_SUN_SIDE - 1, (int)floorf(ZA_MAX(a.z, ZA_MAX(b.z, c.z)) + guard));
        if (xlo > xhi || zlo > zhi) continue;
        u32 count = (u32)((xhi - xlo + 1) * (zhi - zlo + 1));
        if (count > remaining) return false;
        remaining -= count;
        float area = (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
        float sign = fabsf(area) < 1e-4f ? 0.0f : area < 0 ? -1.0f : 1.0f;
        edge ab = inward_edge(a, b, sign, margin);
        edge bc = inward_edge(b, c, sign, margin);
        edge ca = inward_edge(c, a, sign, margin);
        float top = ZA_MAX(a.y, ZA_MAX(b.y, c.y)) + 0.005f;
        float bottom = ZA_MIN(a.y, ZA_MIN(b.y, c.y)) - 0.005f;
        /* Reserve code 0 for an empty cell. Outside the fixed point
           range use ordinary DXR traversal for this sun direction. */
        if (bounds && (bottom <= -127.99f || top >= 127.99f)) return false;
        /* Restrict the plane to the expanded cell, never extrapolate a
           coverage proof from a degenerate projection. Use doubles here:
           steep planes can span many metres in one cell. */
        double dx = 0, dz = 0, pad = 0;
        if (bounds && sign) {
            double ux = (double)b.x - a.x, uz = (double)b.z - a.z, uy = (double)b.y - a.y;
            double vx = (double)c.x - a.x, vz = (double)c.z - a.z, vy = (double)c.y - a.y;
            double det = ux * vz - uz * vx;
            if (fabs(det) > 1e-4) {
                dx = (uy * vz - uz * vy) / det;
                dz = (ux * vy - uy * vx) / det;
                pad = margin * (fabs(dx) + fabs(dz)) + 0.005;
            }
        }
        for (int z = zlo; z <= zhi; ++z) {
            for (int x = xlo; x <= xhi; ++x) {
                float u = x + 0.5f, v = z + 0.5f;
                float d0 = ab.x * (u - a.x) + ab.z * (v - a.z);
                float d1 = bc.x * (u - b.x) + bc.z * (v - b.z);
                float d2 = ca.x * (u - c.x) + ca.z * (v - c.z);
                if (d0 < -ab.margin || d1 < -bc.margin || d2 < -ca.margin) continue;
                u32 k = z * ZA_SUN_SIDE + x;
                if (bounds) {
                    za_sun_cell *cell = bounds + k;
                    float hi = top, lo = bottom;
                    if (pad) {
                        double y = a.y + dx * ((double)u - a.x) + dz * ((double)v - a.z);
                        hi = ZA_MAX(bottom, ZA_MIN(top, (float)(y + pad)));
                        lo = ZA_MIN(hi, ZA_MAX(bottom, (float)(y - pad)));
                    }
                    /* Round away from the interval so no blocker can disappear. */
                    u16 ceil_code = (u16)(32768 + (int)ceilf(hi * 256.0f));
                    bool leaf = t->mat_type == ZA_MAT_FOLIAGE;
                    cell->upper = ZA_MAX(cell->upper, ceil_code);
                    if (!leaf) cell->opaque_top = ZA_MAX(cell->opaque_top, ceil_code);
                    if (d0 > ab.margin && d1 > bc.margin && d2 > ca.margin) {
                        u16 floor_code = (u16)(32768 + (int)floorf(lo * 256.0f));
                        u16 *floor_y = leaf ? &cell->foliage : &cell->solid;
                        *floor_y = ZA_MAX(*floor_y, floor_code);
                    }
                } else if (!indices) {
                    ++ranges[k];
                } else {
                    u32 *range = indices + base + k;
                    if (*range == UINT32_MAX) continue;
                    u32 done = *range & 255u;
                    if (done >= ranges[k]) return false;
                    u32 next = (*range >> 8) + done;
                    indices[next >> 1] |= i << (16u * (next & 1u));
                    ++*range;
                }
            }
        }
    }
    grid->params = za_v4(x0, z0, scale, (float)base);
    return true;
}

void za_sun_grid_build(const za_scene *scene, za_mood mood, za_sun_grid *grid, za_sun_cell *cells) {
    /* Concentrate the same storage on the most frequently shaded area.
       Shallow projections can exceed the work cap. Retry at the original
       density, then let DXR handle the whole scene if that also fails. */
    if (!rasterize(scene, mood, grid, 8.0f, cells, NULL, NULL))
        rasterize(scene, mood, grid, 2.0f, cells, NULL, NULL);
}

/* Layout: triangle-to-leaf map, (offset:24, count:8) per cell, then
   16-bit triangle IDs. Offsets count halfwords. Dense cells use the BVH. */
u32 *za_sun_lists(const za_scene *scene, za_sun_grid grids[ZA_MOOD_COUNT], u32 *words) {
    const u32 table = ZA_SUN_CELLS * ZA_MOOD_COUNT;
    const za_bvh *bvh = &scene->bvh;
    if (bvh->tri_count > UINT16_MAX) return NULL;
    u32 *counts = calloc(table, sizeof(*counts));
    if (!counts) return NULL;
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m)
        rasterize(scene, (za_mood)m, grids + m, 2.0f, NULL, counts + m * ZA_SUN_CELLS, NULL);
    u32 end = 2 * (table + bvh->tri_count);
    for (u32 k = 0; k < table; ++k) {
        if (counts[k] > 254 || !grids[k / ZA_SUN_CELLS].params.z) counts[k] = UINT32_MAX;
        else end += counts[k];
    }
    const u32 size = (end + 1) / 2;
    u32 *lists = size <= 1024u * 1024u ? calloc(size, sizeof(*lists)) : NULL;
    if (!lists) {
        free(counts);
        return NULL;
    }
    for (u32 i = 0; i < bvh->node_count; ++i) {
        const za_bvh_node *node = bvh->nodes + i;
        for (u32 j = 0; j < node->tri_count; ++j) lists[node->offset + j] = i;
    }
    u32 start = 2 * (table + bvh->tri_count);
    for (u32 k = 0; k < table; ++k) {
        lists[bvh->tri_count + k] = counts[k] == UINT32_MAX ? UINT32_MAX : start << 8;
        if (counts[k] != UINT32_MAX) start += counts[k];
    }
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m) {
        if (grids[m].params.z)
            rasterize(scene, (za_mood)m, grids + m, 2.0f, NULL, counts + m * ZA_SUN_CELLS, lists);
    }
    free(counts);
    *words = size;
    return lists;
}

void za_sun_prepare(const za_scene *scene, bool native, za_sun_data *out) {
    *out = (za_sun_data){ .native = native };
    if (!native) {
        out->stride = sizeof(u32);
        out->data = za_sun_lists(scene, out->grids, &out->count);
        return;
    }
    out->count = ZA_SUN_CELLS * ZA_MOOD_COUNT;
    out->stride = sizeof(za_sun_cell);
    za_sun_cell *cells = calloc(out->count, out->stride);
    if (!cells) return;
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m)
        za_sun_grid_build(scene, (za_mood)m, &out->grids[m], cells + m * ZA_SUN_CELLS);
    out->data = cells;
}
