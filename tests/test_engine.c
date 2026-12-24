#include <stdio.h>
#include <stdlib.h>
#include "za_anim.h"
#include "za_audio.h"
#include "za_game.h"
#include "za_renderer.h"
#include "za_benchmark.h"
#include "za_visits.h"
#include "za_vertex_pack.h"
#include "za_ui.h"
#include "../src/za_gpu_scene.h"
#include "../src/za_shaders.h"
#include "../src/za_sun_grid.h"
#include "../src/za_shadow_tiles.h"
#include "../src/za_renderer_internal.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAILED %s:%d %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

/* Test both partial axes. Four of twelve tiles contain data, including
   painted texels with zero alpha and a lone texel at the bottom right. */
static void test_material_tiles(za_gpu12 *g) {
    if (!g->sparse) return;
    enum { W = 257, H = 385, ROW = W * 4, PITCH = ZA_ALIGN_UP(ROW, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT) };
    u8 *pixels = calloc(H, ROW);
    CHECK(pixels);
    pixels[0] = 33;
    pixels[ROW - 3] = 44;
    pixels[(H - 1) * ROW + 2] = 55;
    pixels[H * ROW - 1] = 66;

    D3D12_RESOURCE_DESC desc = { 0 };
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = W;
    desc.Height = H;
    desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.Format = ZA_LDR;
    desc.SampleDesc.Count = 1;
    za_gpu_tex material = { 0 };
    CHECK(za_gpu_begin(g));
    CHECK(za_sparse_material(g, &material, &desc, pixels));
    CHECK(material.blank_tiles == 8);
    za_upload data;
    CHECK(za_upload_alloc(g, H * PITCH, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, &data));
    for (UINT y = 0; y < H; ++y) memcpy(data.cpu + y * PITCH, pixels + y * ROW, ROW);
    D3D12_TEXTURE_COPY_LOCATION buffer = { 0 }, atlas = { 0 };
    buffer.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    buffer.PlacedFootprint.Footprint = (D3D12_SUBRESOURCE_FOOTPRINT){ ZA_LDR, W, H, 1, PITCH };
    buffer.pResource = data.resource;
    buffer.PlacedFootprint.Offset = data.offset;
    atlas.pResource = material.texture;
    atlas.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    ID3D12GraphicsCommandList_CopyTextureRegion(g->cmd, &atlas, 0, 0, 0, &buffer, NULL);

    ID3D12Resource *readback = NULL;
    CHECK(za_buffer(g, &readback, H * PITCH, D3D12_HEAP_TYPE_READBACK,
                    D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE));
    za_transition(g, atlas.pResource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
    buffer.pResource = readback;
    buffer.PlacedFootprint.Offset = 0;
    ID3D12GraphicsCommandList_CopyTextureRegion(g->cmd, &buffer, 0, 0, 0, &atlas, NULL);
    CHECK(za_finish_upload(g));
    u8 *result = NULL;
    CHECK(SUCCEEDED(ID3D12Resource_Map(readback, 0, NULL, (void **)&result)));
    for (UINT y = 0; y < H; ++y) CHECK(!memcmp(result + y * PITCH, pixels + y * ROW, ROW));
    ID3D12Resource_Unmap(readback, 0, NULL);
    ZA_RELEASE(readback);
    ZA_RELEASE(material.texture);
    ZA_RELEASE(material.backing);
    free(pixels);
    printf("[test] partial atlas edges and NULL tiles matched every RGBA byte\n");
}

static void test_shadow_coverage(void) {
    u32 rows[32] = { 0 };
    u16 tiles[16];
    za_shadow_coverage(rows, tiles);
    for (u32 i = 0; i < 16; ++i) CHECK(!tiles[i]);
    /* Exhaust every edge, corner and cell alignment, including high bits
       in each word. A single PCF footprint can touch four physical tiles. */
    for (i32 y = 0; y < 32; ++y) {
        for (i32 x = 0; x < 32; ++x) {
            rows[y] = 1u << x;
            za_shadow_coverage(rows, tiles);
            rows[y] = 0;
            u16 expected[16] = { 0 };
            for (i32 j = ZA_MAX(0, y-1); j <= ZA_MIN(31, y+1); ++j)
                for (i32 i = ZA_MAX(0, x-1); i <= ZA_MIN(31, x+1); ++i)
                    expected[j / 2] |= (u16)(1u << (i / 2));
            CHECK(!memcmp(tiles, expected, sizeof(tiles)));
        }
    }
    memset(rows, 0xff, sizeof(rows));
    za_shadow_coverage(rows, tiles);
    for (u32 i = 0; i < 16; ++i) CHECK(tiles[i] == UINT16_MAX);
}

static void test_pacing(void) {
    za_config cfg;
    za_config_default(&cfg);
    char *args[] = { "test", "--profile-display", "--visit-route", "--arrival", "bridge" };
    za_config_parse_args(&cfg, ZA_ARRAY_LEN(args), args);
    CHECK(cfg.profile_display && cfg.profile_swap && cfg.profile && cfg.benchmark &&
          cfg.visit_route && !cfg.headless && cfg.no_sound);
    za_scene scene = { 0 };
    za_scene_room room = { 0 };
    scene.asset.rooms = &room;
    u64 intervals[3], ticks[3];
    za_pacing p = { .ticks = ticks, .intervals = intervals, .previous_end = 10 };
    za_pacing_sample(&p, &scene, false, 12, 14, 17, 18);
    scene.door_open[0] = 20;
    scene.player_room = &room;
    za_pacing_sample(&p, &scene, true, 80, 83, 87, 90);
    scene.player_room = NULL;
    za_pacing_sample(&p, &scene, true, 91, 94, 103, 105);
    CHECK(p.count == 3 && p.peak == 14 && p.peak_frame == 3 && p.longest_gap == 62);
    CHECK(intervals[0] == 8 && intervals[1] == 72 && intervals[2] == 15);
    CHECK(p.longest_interval == 72 && p.worst_interval == 2 && p.door_interval == 72);
    CHECK(p.enter_interval == 72 && p.exit_interval == 15 && p.entering == 10 && p.exiting == 14);
}

static void test_arena(void) {
    za_arena arena;
    CHECK(za_arena_init(&arena, 1024 * 1024) == ZA_OK);
    CHECK(arena.committed == 0);
    CHECK(za_arena_push(&arena, 1, 1));
    CHECK(arena.committed < arena.size);
    za_arena_mark mark = za_arena_mark_get(&arena);
    u8 *ptr = za_arena_push(&arena, 100000, 64);
    CHECK(ptr && ((uintptr_t)ptr % 64) == 0);
    ptr[99999] = 123;
    za_arena_mark_pop(&arena, mark);
    CHECK(za_arena_push_zero(&arena, 100000, 64) == ptr && !ptr[99999]);
    size_t before = arena.offset;
    CHECK(!za_arena_push(&arena, SIZE_MAX, 16) && arena.offset == before);
    CHECK(!za_arena_push(&arena, 1, 3));
    const u8 *first, *second;
    size_t bytes;
    CHECK(za_arena_read_file(&arena, "shaders/rt_trace.hlsl", &first, &bytes) == ZA_OK && bytes);
    u8 first_byte = first[0];
    za_arena_mark mapped = za_arena_mark_get(&arena);
    struct za_arena_mapping *head = arena.mappings;
    CHECK(head && za_arena_read_file(&arena, "shaders/post.hlsl", &second, &bytes) == ZA_OK && bytes);
    CHECK(arena.mappings != head && first != second);
    za_arena_mark_pop(&arena, mapped);
    CHECK(arena.mappings == head && first[0] == first_byte);
    za_arena_reset(&arena);
    CHECK(!arena.offset && !arena.mappings);
    za_arena_destroy(&arena);
    CHECK(!arena.base && !arena.committed);
}

/* No hierarchy or clipping against boxes in the reference intersection. */
static f32 reference_hit(const za_bvh *bvh, za_vec3 o, za_vec3 d, f32 best, bool opaque_only) {
    for (u32 i = 0; i < bvh->tri_count; ++i) {
        const za_bvh_tri *t = &bvh->tris[i];
        if (opaque_only && t->mat_type == ZA_MAT_FOLIAGE) continue;
        za_vec3 a = za_v3(t->v0[0], t->v0[1], t->v0[2]);
        za_vec3 e = za_v3(t->e1[0], t->e1[1], t->e1[2]);
        za_vec3 f = za_v3(t->e2[0], t->e2[1], t->e2[2]);
        za_vec3 n = za_v3_cross(e, f);
        f32 denom = za_v3_dot(n, d);
        if (fabsf(denom) < 1e-8f) continue;
        za_vec3 s = za_v3_sub(o, a);
        f32 dist = -za_v3_dot(n, s) / denom;
        if (dist <= 1e-4f || dist >= best) continue;
        za_vec3 q = za_v3_cross(s, d);
        f32 u = za_v3_dot(q, f) / -denom;
        f32 v = za_v3_dot(q, e) / denom;
        if (u >= 0 && v >= 0 && u + v <= 1) best = dist;
    }
    return best;
}

static void test_sun_lists(const za_scene *scene) {
    za_sun_grid grids[ZA_MOOD_COUNT];
    u32 words = 0;
    u32 *lists = za_sun_lists(scene, grids, &words);
    CHECK(lists && words > ZA_MOOD_COUNT * ZA_SUN_CELLS && words <= 1024u * 1024u);
    for (u32 i = 0; i < scene->bvh.tri_count; ++i) {
        CHECK(lists[i] < scene->bvh.node_count);
        const za_bvh_node *leaf = &scene->bvh.nodes[lists[i]];
        CHECK(leaf->offset <= i && i - leaf->offset < leaf->tri_count);
    }
    u32 checked = 0;
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m) {
        za_vec4 p = grids[m].params;
        CHECK(p.w == (float)(scene->bvh.tri_count + m * ZA_SUN_CELLS));
        za_vec3 d = grids[m].direction;
        CHECK(p.z > 0);
        for (u32 i = 0; i < scene->bvh.tri_count; ++i) {
            const za_bvh_tri *t = &scene->bvh.tris[i];
            /* Every projected corner and centroid in the grid must include
               this triangle, even on a tile boundary or foliage edge. */
            for (u32 j = 0; j < 4; ++j) {
                f32 point[3];
                for (u32 k = 0; k < 3; ++k)
                    point[k] = t->v0[k] + (j == 0 ? 0 : j == 1 ? t->e1[k] : j == 2 ? t->e2[k] :
                                           (t->e1[k] + t->e2[k]) / 3.0f);
                int x = (int)floorf((point[0] - point[1] * d.x / d.y - p.x) * p.z);
                int z = (int)floorf((point[2] - point[1] * d.z / d.y - p.y) * p.z);
                if ((u32)x >= ZA_SUN_SIDE || (u32)z >= ZA_SUN_SIDE) continue;
                u32 entry = lists[(u32)p.w + z * ZA_SUN_SIDE + x];
                if (entry == UINT32_MAX) continue;
                u32 first = entry >> 8, end = first + (entry & 255);
                CHECK(first >= 2u * (ZA_MOOD_COUNT * ZA_SUN_CELLS + scene->bvh.tri_count) && end <= 2u * words);
                while (first < end) {
                    u32 pair = lists[first >> 1];
                    if (((pair >> (16u * (first & 1u))) & 65535u) == i) break;
                    ++first;
                }
                CHECK(first < end);
                ++checked;
            }
        }
    }
    CHECK(checked > scene->bvh.tri_count);
    printf("[test] %u projected triangle samples verified, %u KiB sun index\n", checked, words / 256u);
    free(lists);
}

static void test_sun_fallbacks(void) {
    za_scene_header header = { 0 };
    za_scene scene = { 0 };
    scene.asset.header = &header;
    scene.sun_dir[ZA_MOOD_DAY] = za_v3(0, 1, 0);
    scene.sun_dir[ZA_MOOD_DUSK] = za_v3(1, 0, 0);
    za_sun_grid grids[ZA_MOOD_COUNT];
    za_bvh_tri tris[255] = { 0 };
    za_bvh_node leaf = { 0 };
    scene.bvh.tris = tris;
    scene.bvh.nodes = &leaf;
    scene.bvh.node_count = 1;
    for (u32 i = 0; i < ZA_ARRAY_LEN(tris); ++i) {
        tris[i].e1[0] = 2;
        tris[i].e2[2] = 2;
    }
    const u32 center = (ZA_SUN_SIDE / 2) * (ZA_SUN_SIDE + 1);
    u32 words = 0;
    for (u32 count = 254; count <= 255; ++count) {
        scene.bvh.tri_count = leaf.tri_count = count;
        u32 *lists = za_sun_lists(&scene, grids, &words);
        CHECK(lists && grids[ZA_MOOD_DAY].params.z > 0 && !grids[ZA_MOOD_DUSK].params.z);
        u32 entry = lists[(u32)grids[ZA_MOOD_DAY].params.w + center];
        if (count == 254) CHECK((entry & 255) == 254);
        else CHECK(entry == UINT32_MAX);
        free(lists);
    }
    scene.bvh.tri_count = UINT16_MAX + 1u;
    CHECK(!za_sun_lists(&scene, grids, &words));
    printf("[test] Dense cells, horizontal sun and oversized scenes use fallback traversal\n");
}

static float bound_height(u16 code) {
    return (float)code * (1.0f / 256.0f) - 128.0f;
}

static void test_sun_slopes(void) {
    za_scene_header header = { 0 };
    za_scene scene = { 0 };
    scene.asset.header = &header;
    scene.sun_dir[ZA_MOOD_DAY] = za_v3(0, 1, 0);
    /* y = x + 2z - 1.25, with full coverage of [0.5, 0.625] squared. */
    za_bvh_tri tri = { 0 };
    tri.v0[1] = -1.25f;
    tri.e1[0] = 4;
    tri.e1[1] = 4;
    tri.e2[2] = 4;
    tri.e2[1] = 8;
    scene.bvh.tri_count = 1;
    scene.bvh.tris = &tri;
    za_sun_grid grid;
    za_sun_cell *cells = malloc(ZA_SUN_CELLS * sizeof(*cells));
    CHECK(cells);
    const u32 index = (ZA_SUN_SIDE / 2 + 4) * (ZA_SUN_SIDE + 1);
    za_sun_grid_build(&scene, ZA_MOOD_DAY, &grid, cells);
    CHECK(grid.params.z == 8.0f && cells[index].opaque_top == cells[index].upper);
    float hi = bound_height(cells[index].upper), lo = bound_height(cells[index].solid);
    CHECK(hi > 0.625f && hi < 0.675f && lo < 0.25f && lo > 0.20f);
    CHECK(!cells[index].foliage && !cells[0].upper);
    tri.mat_type = ZA_MAT_FOLIAGE;
    za_sun_grid_build(&scene, ZA_MOOD_DAY, &grid, cells);
    CHECK(!cells[index].solid && !cells[index].opaque_top && bound_height(cells[index].foliage) == lo);
    /* At the certified lower edge only foliage can block this ray. */
    za_vec3 o = za_v3(0.5001f, lo - 0.001f, 0.5001f);
    CHECK(reference_hit(&scene.bvh, o, grid.direction, 42, false) < 42);
    CHECK(reference_hit(&scene.bvh, o, grid.direction, 42, true) == 42);
    for (int sign = -1; sign <= 1; sign += 2) {
        tri.v0[1] = sign * 128.0f;
        za_sun_grid_build(&scene, ZA_MOOD_DAY, &grid, cells);
        CHECK(!grid.params.z);
    }
    /* Overrun the fine projection's budget. A fresh coarse build must
       discard all partial fine-grid coverage before it can be used. */
    za_bvh_tri dense[129] = { 0 };
    for (u32 i = 0; i < ZA_ARRAY_LEN(dense); ++i) {
        dense[i].v0[0] = dense[i].v0[2] = -16.0f;
        dense[i].e1[0] = dense[i].e2[2] = 32.0f;
    }
    scene.bvh.tris = dense;
    scene.bvh.tri_count = ZA_ARRAY_LEN(dense);
    za_sun_grid_build(&scene, ZA_MOOD_DAY, &grid, cells);
    CHECK(grid.params.z == 2.0f && !cells[0].upper);
    CHECK(cells[(ZA_SUN_SIDE / 2 - 1) * (ZA_SUN_SIDE + 1)].upper);
    free(cells);
    printf("[test] DXR slopes, leaf coverage, packed height limits and coarse retry passed\n");
}

static void test_sun_grid(const za_scene *scene) {
    za_sun_cell *cells = malloc(ZA_SUN_CELLS * sizeof(*cells));
    CHECK(cells);
    for (u32 m = 0; m < ZA_MOOD_COUNT; ++m) {
        za_sun_grid grid;
        za_sun_grid_build(scene, (za_mood)m, &grid, cells);
        za_vec4 p = grid.params;
        za_vec3 d = grid.direction;
        CHECK(p.z > 0 && p.w == (float)(m * ZA_SUN_CELLS));
        for (u32 i = 0; i < ZA_SUN_CELLS; ++i) {
            CHECK(cells[i].foliage <= cells[i].upper);
            CHECK(cells[i].solid <= cells[i].opaque_top && cells[i].opaque_top <= cells[i].upper);
        }
        enum { CLEAR_RAY, BLOCKED_RAY, ABOVE_OPAQUE, CASE_COUNT };
        u32 checks[CASE_COUNT] = { 0 };
        /* Sample near cell edges and just above/below the stored bounds.
           Verify the opaque-only cutoff in cells with foliage above it. */
        for (u32 i = 0; i < ZA_SUN_CELLS; ++i) {
            if (checks[CLEAR_RAY] + checks[BLOCKED_RAY] + checks[ABOVE_OPAQUE] == 3 * 96) break;
            u32 index = (i * 40503u) % ZA_SUN_CELLS;
            za_sun_cell c = cells[index];
            for (u32 kind = 0; kind < CASE_COUNT; ++kind) {
                if (checks[kind] >= 96) continue;
                if (kind == ABOVE_OPAQUE && c.opaque_top >= c.upper) continue;
                u16 code = kind == BLOCKED_RAY ? c.solid : kind == ABOVE_OPAQUE ? c.opaque_top : c.upper;
                if (!code) continue;
                float y = bound_height(code) + (kind == BLOCKED_RAY ? -0.001f : 0.001f);
                float reach = (i & 1u) ? 42.0f : 54.0f;
                if (y + reach * d.y <= bound_height(c.upper)) continue;
                float x = ((index % ZA_SUN_SIDE) + (i & 2u ? 0.001f : 0.999f)) / p.z + p.x;
                float z = ((index / ZA_SUN_SIDE) + (i & 4u ? 0.001f : 0.999f)) / p.z + p.y;
                za_vec3 origin = za_v3(x + d.x / d.y * y, y, z + d.z / d.y * y);
                float t = reference_hit(&scene->bvh, origin, d, reach, kind != CLEAR_RAY);
                CHECK(kind == BLOCKED_RAY ? t < reach && t > 1e-3f : t == reach);
                ++checks[kind];
            }
        }
        for (u32 i = 0; i < CASE_COUNT; ++i) CHECK(checks[i] == 96);
    }
    free(cells);
    printf("[test] 864 sun bounds agree with full triangle scans including the foliage cutoff\n");
}

static void test_bvh(const za_bvh *bvh) {
    CHECK(bvh->node_count > 1 && bvh->tri_count > 0);
    CHECK(bvh->nodes[0].offset == bvh->node_count);
    u32 tris = 0;
    for (u32 i = 0; i < bvh->node_count; ++i) {
        const za_bvh_node *n = &bvh->nodes[i];
        if (n->tri_count) {
            CHECK(n->offset == tris);
            tris += n->tri_count;
        } else {
            CHECK(n->offset > i + 2 && n->offset <= bvh->node_count);
        }
    }
    CHECK(tris == bvh->tri_count);
    u32 hits = 0;
    for (u32 i = 0; i < 512; ++i) {
        f32 angle = (f32)i * 2.399963f;
        za_vec3 o = za_v3(21.3f * cosf(angle), 7.123f, 18.7f * sinf(angle));
        za_vec3 d = za_v3_norm(za_v3(sinf(angle * 2), -0.75f, cosf(angle * 3)));
        if (i % 5 == 0) d = za_v3(0, -1, 0);
        f32 limit = i % 4 ? 120.0f : 2.0f;
        f32 expected = reference_hit(bvh, o, d, limit, false);
        f32 actual = 0;
        u32 tri = ZA_INVALID_INDEX;
        bool hit = za_bvh_trace_ray(bvh, o, d, limit, &actual, &tri);
        CHECK(hit == (expected < limit));
        if (hit) {
            ++hits;
            CHECK(tri < tris && fabsf(expected - actual) < 0.001f);
        }
    }
    CHECK(hits > 0 && hits < 512);
    printf("[test] 512 rays match a full triangle scan (%u hits)\n", hits);
}

/* Both renderers see the same animation, camera, frame constants and resolution.
   Read before the HUD so only the tracing implementation can change the pixels. */
static void compare_backends(za_renderer *dxr, za_renderer *compute, i32 w, i32 h) {
    za_render_stats stats;
    za_renderer_get_stats(compute, &stats);
    CHECK(stats.rt_active && !stats.dxr_active);
    size_t count = (size_t)w * h;
    u8 *a = malloc(count * 4), *b = malloc(count * 4);
    CHECK(a && b);
    i32 rw, rh;
    CHECK(za_renderer_readback_rgba8(dxr, a, &rw, &rh) == ZA_OK && rw == w && rh == h);
    CHECK(za_renderer_readback_rgba8(compute, b, &rw, &rh) == ZA_OK && rw == w && rh == h);
    u64 sum = 0, outliers = 0;
    for (size_t i = 0; i < count; ++i) {
        int peak = 0;
        for (u32 j = 0; j < 3; ++j) {
            int diff = abs((int)a[4 * i + j] - (int)b[4 * i + j]);
            sum += diff;
            peak = ZA_MAX(peak, diff);
        }
        if (peak > 12) ++outliers;
    }
    free(a);
    free(b);
    double mean = (double)sum / (count * 3);
    printf("[test] DXR vs compute %dx%d mean RGB error %.4f/255, %llu outliers\n",
           w, h, mean, (unsigned long long)outliers);
    CHECK(mean < 0.5 && outliers * 200 < count);
}

/* Run the same animated scene with and without the compute cache. Compare
   before UI so even a one-channel change in a single pixel fails the test. */
static void test_ray_reuse(za_renderer *cached, za_renderer *fresh, za_scene *scene) {
    za_anim_init_scene(scene);
    za_camera_state cam = { 0 };
    cam.eye = za_v3(0, 1, 3);
    cam.fov_deg = 48;
    cam.near_z = 0.1f;
    cam.far_z = 100;
    za_mood initial = scene->mood;
    u8 *a = malloc(640 * 360 * 4), *b = malloc(640 * 360 * 4);
    CHECK(a && b);
    for (UINT i = 0; i < 18; ++i) {
        i32 w = i < 12 ? 640 : 501;
        i32 h = i < 12 ? 360 : 297;
        if (i == 4) scene->mood = (za_mood)((initial + 1) % ZA_MOOD_COUNT);
        if (i == 7) CHECK(za_renderer_reload_shaders(cached) == ZA_SHADER_COUNT);
        scene->rt_enabled = i != 9;
        if (i == 12) {
            CHECK(za_renderer_resize(cached, w, h) == ZA_OK);
            CHECK(za_renderer_resize(fresh, w, h) == ZA_OK);
        }
        if (i == 15) cam.eye.x += 1.0f;
        za_camera_update_matrices(&cam, (f32)w / h);
        za_scene_cull(scene, &cam);
        za_anim_update_scene(scene, 0.016f, ZA_INVALID_INDEX);
        za_renderer_render(cached, scene, &cam, 0.016f);
        za_renderer_render(fresh, scene, &cam, 0.016f);
        za_render_stats stats;
        za_renderer_get_stats(cached, &stats);
        CHECK(stats.rt_active == scene->rt_enabled && !stats.dxr_active);
        bool reuse = i == 2 || i == 3 || i == 6 || i == 8 || i == 11 || i == 14 || i == 17;
        CHECK(stats.checking_ray_history == reuse);
        if (!i || !scene->rt_enabled) CHECK(!stats.ray_history_bytes);
        if (reuse) CHECK(stats.ray_history_bytes > 0 && stats.ray_history_bytes <= 8u * 1024 * 1024);
        za_renderer_get_stats(fresh, &stats);
        CHECK(!stats.checking_ray_history && !stats.ray_history_bytes && stats.rt_active == scene->rt_enabled);
        CHECK(za_renderer_readback_rgba8(cached, a, NULL, NULL) == ZA_OK);
        CHECK(za_renderer_readback_rgba8(fresh, b, NULL, NULL) == ZA_OK);
        CHECK(!memcmp(a, b, (size_t)w * h * 4));
        CHECK(za_renderer_present(cached, false));
        CHECK(za_renderer_present(fresh, false));
    }
    /* Start with history in flight. A long pan must retire it, then a stop
       must prime once before any reuse. No readbacks or drains during the pan. */
    for (UINT i = 0; i < 126; ++i) {
        if (i < 124) cam.eye.x += 0.001f;
        za_camera_update_matrices(&cam, 501.0f / 297.0f);
        za_scene_cull(scene, &cam);
        za_renderer_render(cached, scene, &cam, 0.016f);
        za_render_stats stats;
        za_renderer_get_stats(cached, &stats);
        CHECK(stats.checking_ray_history == (i == 125));
        if (i == 123) CHECK(!stats.ray_history_bytes);
        if (i >= 124) CHECK(stats.ray_history_bytes);
        CHECK(za_renderer_present(cached, false));
    }
    scene->mood = initial;
    free(a);
    free(b);
    printf("[test] 18 cached vs fresh compute frames matched exactly through lighting, motion, reload and resize\n");
}

static void test_frames(za_config *cfg, za_renderer *renderer, za_renderer *reference,
                        za_arena *arena, za_scene *scene) {
    za_anim_init_scene(scene);
    za_game *game = NULL;
    za_ui *ui = NULL;
    CHECK(za_game_create(&game, arena, scene, cfg) == ZA_OK);
    CHECK(za_ui_create(&ui, arena, renderer) == ZA_OK);
    CHECK(za_renderer_reload_shaders(renderer) == ZA_SHADER_COUNT);
    za_camera_state cam = { 0 };
    cam.near_z = 0.1f;
    cam.far_z = 900;
    const f32 dt = 1.0f / 60.0f;
    size_t offset = arena->offset;
    for (u32 i = 0; i < 24; ++i) {
        i32 w = i < 8 ? 640 : i < 16 ? 647 : 503;
        i32 h = i < 8 ? 360 : i < 16 ? 363 : 277;
        CHECK(za_renderer_resize(renderer, w, h) == ZA_OK);
        if (reference) CHECK(za_renderer_resize(reference, w, h) == ZA_OK);
        if (i == 7) CHECK(za_renderer_reload_shaders(renderer) == ZA_SHADER_COUNT);
        scene->time_sec += dt;
        scene->rt_enabled = (i / 3) % 2 == 0;
        za_input input = { 0 };
        input.keys[ZA_KEY_W] = i < 12;
        input.keys[ZA_KEY_SHIFT] = i < 6;
        input.keys_pressed[ZA_KEY_F1] = i == 16 || i == 19;
        za_game_snapshot snap = { 0 };
        za_game_update(game, scene, &cam, &input, dt, NULL, &snap);
        za_camera_update_matrices(&cam, (f32)w / h);
        za_scene_cull(scene, &cam);
        za_anim_update_scene(scene, dt, snap.talking_npc_idx);
        za_renderer_render(renderer, scene, &cam, dt);
        za_render_stats stats;
        za_renderer_get_stats(renderer, &stats);
        CHECK(stats.draw_calls > 10 && stats.triangles > 1000);
        CHECK(stats.rt_active == scene->rt_enabled);
        if (cfg->rt_backend == ZA_RT_COMPUTE || !scene->rt_enabled) CHECK(!stats.dxr_active);
        if (reference) {
            CHECK(stats.dxr_active == scene->rt_enabled);
            za_renderer_render(reference, scene, &cam, dt);
            if (i == 0 || i == 8 || i == 18) compare_backends(renderer, reference, w, h);
            CHECK(za_renderer_present(reference, false));
        }
        za_ui_render(ui, renderer, scene, &snap, &stats, 16.67f, 60, 0, scene->time_sec);
        if (i % 4 == 0) {
            i32 rw, rh;
            size_t bytes = (size_t)w * h * 4;
            u8 *pixels = malloc(bytes + 1);
            CHECK(pixels);
            pixels[bytes] = 73;
            CHECK(za_renderer_readback_rgba8(renderer, pixels, &rw, &rh) == ZA_OK);
            CHECK(rw == w && rh == h && pixels[bytes] == 73);
            CHECK(pixels[3] == 255 && pixels[bytes - 1] == 255);
            CHECK(memcmp(pixels, pixels + bytes - 4, 3) != 0);
            free(pixels);
        }
        CHECK(za_renderer_present(renderer, false));
        CHECK(arena->offset == offset);
    }
    if (za_is_asterfall(scene)) {
        const za_mood mood = scene->mood;
        const bool rt = scene->rt_enabled;
        scene->rt_enabled = true;
        u32 views = 0, confined = 0;
        size_t pixels = 503u*277u*4u;
        u8 *cropped = malloc(pixels), *full = malloc(pixels);
        CHECK(cropped && full);
        for (u32 j = 0; j < scene->asset.header->camera_count; ++j) {
            const za_scene_camera_desc *view = &scene->asset.cameras[j];
            if (!strncmp(view->name, "arrival_", 8)) continue;
            CHECK(za_game_set_photo_view(game, scene, j, true));
            za_game_snapshot snap = {0};
            za_input input = {0};
            scene->time_sec += dt;
            za_game_update(game, scene, &cam, &input, dt, NULL, &snap);
            za_camera_update_matrices(&cam, 503.0f/277.0f);
            za_scene_cull(scene, &cam);
            za_anim_update_scene(scene, dt, snap.talking_npc_idx);
            za_renderer_render(renderer, scene, &cam, dt);
            za_render_stats stats;
            za_renderer_get_stats(renderer, &stats);
            CHECK(stats.rt_active && stats.ground_contacts <= scene->char_count);
            if (!strcmp(view->name, "map")) {
                CHECK(scene->active_count == scene->street_count);
                CHECK(stats.ground_contacts == scene->street_count);
            }
            if (reference) {
                za_renderer_render(reference, scene, &cam, dt);
                compare_backends(renderer, reference, 503, 277);
                CHECK(za_renderer_present(reference, false));
            }
            if (scene->indoor_only) {
                /* Render exactly the same instant with a full dispatch.
                   An odd target size also exercises partial 8x8 groups. */
                CHECK(za_renderer_readback_rgba8(renderer,cropped,NULL,NULL)==ZA_OK);
                CHECK(za_renderer_present(renderer,false));
                za_renderer_force_full_rays(renderer,true);
                za_renderer_render(renderer,scene,&cam,0.f);
                za_renderer_force_full_rays(renderer,false);
                CHECK(za_renderer_readback_rgba8(renderer,full,NULL,NULL)==ZA_OK);
                if (memcmp(cropped,full,pixels))
                    fprintf(stderr,"Interior ray window mismatch at %s\n",view->name);
                CHECK(!memcmp(cropped,full,pixels));
                ++confined;
            }
            za_ui_render(ui, renderer, scene, &snap, &stats, 16.67f, 60, 0, scene->time_sec);
            CHECK(za_renderer_present(renderer, false));
            CHECK(arena->offset == offset);
            ++views;
        }
        free(cropped);
        free(full);
        if (scene->asset.rooms) CHECK(confined>0);
        printf("[test] %u enclosed views matched full-screen rays exactly\n",confined);
        scene->rt_enabled = rt;
        scene->mood = mood;
        printf("[test] %u scenic views rendered with %u ground contacts in the map view\n",
               views, scene->street_count);
    }
    CHECK(za_renderer_wait_idle(renderer));
    za_ui_destroy(ui);
    printf("[test] resize, RT toggles, shader reload, movement, UI and readback passed\n");
}

/* Exercise the normal DXGI swap chain on a hidden window as well as the
   offscreen backbuffer. Both paths must survive a resize after rendering. */
static void test_window_input(za_platform *platform) {
    HWND window = (HWND)za_platform_hwnd(platform);
    za_input input;
    CHECK(za_platform_poll(platform, &input));
    SendMessageA(window, WM_KEYDOWN, 'W', 1);
    SendMessageA(window, WM_KEYDOWN, '1', 1);
    SendMessageA(window, WM_KEYDOWN, VK_NUMPAD9, 1);
    SendMessageA(window, WM_MOUSEMOVE, 0, MAKELPARAM(30, 50));
    CHECK(za_platform_poll(platform, &input));
    CHECK(input.keys[ZA_KEY_W] && input.keys_pressed[ZA_KEY_W]);
    CHECK(input.digit_count == 2 && input.digits[0] == '1' && input.digits[1] == '9');
    SendMessageA(window, WM_KEYDOWN, 'W', (LPARAM)1 << 30);
    SendMessageA(window, WM_MOUSEMOVE, 0, MAKELPARAM(24, 58));
    SendMessageA(window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    CHECK(za_platform_poll(platform, &input));
    CHECK(input.keys[ZA_KEY_W] && !input.keys_pressed[ZA_KEY_W] && !input.digit_count);
    CHECK(input.mouse_dx == -6 && input.mouse_dy == 8 && input.wheel_delta == 1);
    SendMessageA(window, WM_KEYUP, 'W', 0);
    CHECK(za_platform_poll(platform, &input));
    CHECK(!input.keys[ZA_KEY_W] && !input.mouse_dx && !input.mouse_dy && !input.wheel_delta);

    SendMessageA(window, WM_ENTERSIZEMOVE, 0, 0);
    SendMessageA(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(450, 320));
    CHECK(za_platform_poll(platform, &input) && !input.window_resized);
    SendMessageA(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(640, 360));
    SendMessageA(window, WM_EXITSIZEMOVE, 0, 0);
    CHECK(za_platform_poll(platform, &input) && input.window_resized);
    CHECK(input.viewport_w == 640 && input.viewport_h == 360);
    CHECK(za_platform_poll(platform, &input) && !input.window_resized);
    SendMessageA(window, WM_KILLFOCUS, 0, 0);
    CHECK(za_platform_poll(platform, &input) && !input.keys[ZA_KEY_1]);
    printf("[test] input edges, digits, focus, deltas and coalesced window resizing passed\n");
}

static void test_swap_chain(za_config cfg, za_scene *scene) {
    za_platform *platform = NULL;
    cfg.headless = true;
    cfg.width = 640;
    cfg.height = 360;
    CHECK(za_platform_create(&platform, &cfg, "ZeroAnime test") == ZA_OK);
    test_window_input(platform);
    cfg.headless = false;
    za_arena arena;
    CHECK(za_arena_init(&arena, 1u << 20) == ZA_OK);
    za_renderer *renderer = NULL;
    CHECK(za_renderer_create(&renderer, &arena, za_platform_hwnd(platform), 640, 360, &cfg) == ZA_OK);
    CHECK(za_renderer_upload_scene(renderer, scene) == ZA_OK);
    scene->rt_enabled = true;
    za_camera_state cam = { 0 };
    cam.eye = za_v3(0, 1, 3);
    cam.fov_deg = 48;
    cam.near_z = 0.1f;
    cam.far_z = 100;
    za_camera_update_matrices(&cam, 16.0f / 9.0f);
    za_scene_cull(scene, &cam);
    za_renderer_render(renderer, scene, &cam, 0.016f);
    CHECK(za_renderer_present(renderer, false));
    /* Exercise multiple allocator and swap-buffer wraps without readback or a drain. */
    za_gpu12 *gpu = za_renderer_gpu(renderer);
    for (UINT i = 0; i < 2 * ZA_IN_FLIGHT + 1; ++i) {
        u64 prior = gpu->submitted;
        za_renderer_render(renderer, scene, &cam, 0.016f);
        CHECK(gpu->recording && gpu->submitted == prior);
        CHECK(za_renderer_present(renderer, i == 2));
        CHECK(gpu->flip.pending == !!gpu->flip.thread);
        CHECK(!gpu->recording && gpu->submitted == prior + 1);
    }
    /* Resize immediately after a flip to catch missing presentation fences. */
    CHECK(za_renderer_resize(renderer, 513, 319) == ZA_OK);
    CHECK(!gpu->flip.pending && ID3D12Fence_GetCompletedValue(gpu->fence) == gpu->submitted);
    za_camera_update_matrices(&cam, 513.0f / 319.0f);
    za_scene_cull(scene, &cam);
    za_renderer_render(renderer, scene, &cam, 0.016f);
    za_render_stats stats;
    za_renderer_get_stats(renderer, &stats);
    CHECK(stats.rt_active);
    if (cfg.rt_backend == ZA_RT_DXR) CHECK(stats.dxr_active);
    if (cfg.rt_backend == ZA_RT_COMPUTE) CHECK(!stats.dxr_active);
    CHECK(za_renderer_save_png(renderer, "build/test-swap.png") == ZA_OK);
    CHECK(za_renderer_present(renderer, false));
    CHECK(za_renderer_wait_idle(renderer));
    za_renderer_destroy(renderer);
    za_arena_destroy(&arena);
    SendMessageA((HWND)za_platform_hwnd(platform), WM_CLOSE, 0, 0);
    za_input closed;
    CHECK(!za_platform_poll(platform, &closed));
    za_platform_destroy(platform);
    printf("[test] single submission per frame, hidden swap chain, resize and PNG capture passed\n");
}

static za_game_snapshot district_step(za_game *game, za_scene *scene, za_camera_state *cam, za_input input) {
    za_game_snapshot snap = { 0 };
    za_game_update(game, scene, cam, &input, 1.0f / 60.0f, NULL, &snap);
    return snap;
}

/* Move along one camera axis using normal acceleration and braking. */
static void walk_axis(za_game *game, za_scene *scene, za_camera_state *cam, bool strafe, f32 meters) {
    za_input move = {0}, idle = {0};
    move.keys[strafe ? (meters>0 ? ZA_KEY_D : ZA_KEY_A) : (meters>0 ? ZA_KEY_W : ZA_KEY_S)] = true;
    u32 frames = (u32)(fabsf(meters)*60.f/2.9f+.5f);
    for (u32 j=0; j<frames; ++j) district_step(game,scene,cam,move);
    for (u32 j=0; j<24; ++j) district_step(game,scene,cam,idle);
}

/* A ride can continue behind help and Photo Mode. The orbit stays with
   the rider, but a second camera on a landing must still see that floor. */
static void test_lift_cameras(za_game *game, za_scene *scene, za_camera_state *cam) {
    const za_scene_room *room = scene->lift.room;
    const za_char_runtime *player = &scene->chars[scene->player_idx];
    u32 cab = room->first_instance+room->instance_count-1;
    const u32 keys[] = { ZA_KEY_F2, ZA_KEY_F1, ZA_KEY_F1, ZA_KEY_F2 };
    const za_app_mode modes[] = { ZA_MODE_PHOTO, ZA_MODE_HELP, ZA_MODE_PHOTO, ZA_MODE_PLAY };
    for (u32 j=0; j<ZA_ARRAY_LEN(keys); ++j) {
        za_input key = {0};
        key.keys_pressed[keys[j]] = true;
        za_game_snapshot snap = district_step(game, scene, cam, key);
        CHECK(snap.mode==modes[j] && scene->lift.moving && scene->lift.closed==1);
        CHECK(cam->hide_player && fabsf(cam->eye.y-player->pos.y-1.53f)<.01f);
        za_camera_update_matrices(cam,16.f/9.f);
        za_scene_cull(scene,cam);
        CHECK(scene->eye_room==room && scene->indoor_only && scene->visible_inst[0]==cab);
    }

    /* Detached street-level camera looking back from the lift lobby. */
    za_camera_state landing = *cam;
    const f32 *m = scene->inst_models[cab].m;
    landing.aim = za_v3(m[12],room->min[1]+1.6f,m[14]);
    landing.eye = za_v3_sub(landing.aim, za_v3(m[0]*2.15f,0,m[2]*2.15f));
    za_camera_update_matrices(&landing,16.f/9.f);
    za_scene_cull(scene,&landing);
    CHECK(scene->eye_room==room && scene->visible_inst[0]==room->first_instance);
    CHECK(fabsf(scene->inst_models[cab].m[13]-room->min[1])<.01f);
    za_scene_cull(scene,cam);
    CHECK(scene->visible_inst[0]==cab && fabsf(scene->inst_models[cab].m[13]-player->pos.y)<.01f);
}

static void test_lifts(za_game *game, za_scene *scene) {
    za_char_runtime *player = &scene->chars[scene->player_idx];
    za_camera_state cam = {.near_z=.075f, .far_z=700.f};
    u32 towers = 0, stops = 0;
    for (u32 i = 0; i < scene->asset.header->room_count; ++i) {
        const za_scene_room *room = &scene->asset.rooms[i];
        if (!(room->flags & ZA_ROOM_LIFT)) continue;
        ++towers;
        u32 levels = room->instance_count-1;
        u32 cab = room->first_instance+levels;
        const f32 *m = scene->inst_models[cab].m;
        za_vec3 dir = za_v3(m[0],0,m[2]);
        za_vec3 start = za_v3(m[12],room->min[1],m[14]);
        /* Start outside the facade. Walk the corridor, turn into the lift
           and use the same controls as the game for the whole round trip. */
        za_vec3 normal = za_v3(room->nx,0,room->nz);
        za_vec3 curb = za_v3_add(za_v3(room->door[0],room->door[1],room->door[2]),za_v3_scale(normal,.92f));
        f32 facing = atan2f(room->nx, room->nz);
        za_game_teleport(game,scene,curb,facing);
        za_input walk = {0}, idle = {0}, enter = {0}, up = {0}, return_to_lift = {0};
        walk.keys[ZA_KEY_W] = true;
        return_to_lift.keys[ZA_KEY_S] = true;
        enter.keys_pressed[ZA_KEY_E] = true;
        up.keys_pressed[ZA_KEY_R] = true;
        za_vec3 leg = za_v3_sub(start,curb);
        walk_axis(game,scene,&cam,false,za_v3_dot(leg,za_v3_scale(normal,-1)));
        walk_axis(game,scene,&cam,true,za_v3_dot(leg,za_v3(room->nz,0,-room->nx)));
        za_input turn = {0};
        turn.mouse_right = true;
        turn.mouse_dx = (facing-atan2f(m[0],m[2]))/.0045f;
        district_step(game,scene,&cam,turn);
        if (scene->lift.room!=room || za_v3_len(za_v3_sub(start,player->pos))>.15f)
            fprintf(stderr,"Blocked approach to lift %u %s: %.2f %.2f vs %.2f %.2f\n",i,room->name,
                    player->pos.x,player->pos.z,start.x,start.z);
        CHECK(scene->lift.room==room && za_v3_len(za_v3_sub(start,player->pos))<.15f);
        CHECK(scene->lift.room == room && scene->lift.target == levels-1);
        for (u32 level = 0; level < levels; ++level) {
            ++stops;
            const char *venue = za_room_level_name(scene, room, level);
            CHECK(venue && venue[0] && strcmp(venue, "Floor"));
            f32 y = za_room_level_y(scene, room,level);
            CHECK(fabsf(player->pos.y-y)<.02f);
            CHECK(za_room_level_at(scene, room,player->pos.y)==level);
            /* Step out into the room and re-enter the lift at every stop. */
            u32 steps = (u32)(za_v3_len(dir)*2.367f*60.f/2.9f+.5f);
            for (u32 j = 0; j < steps; ++j) district_step(game,scene,&cam,walk);
            for (u32 j = 0; j < 19; ++j) district_step(game,scene,&cam,idle);
            if (scene->lift.room || za_v3_dot(za_v3_sub(start,player->pos),dir) < 1.28f)
                fprintf(stderr,"Blocked lift %u level %u at %.2f %.2f %.2f\n",i,level,player->pos.x,player->pos.y,player->pos.z);
            CHECK(!scene->lift.room && za_v3_dot(za_v3_sub(start,player->pos),dir)>1.28f);
            CHECK(fabsf(player->pos.y-y)<.02f);
            za_camera_update_matrices(&cam,16.f/9.f);
            za_scene_cull(scene,&cam);
            u32 drawn = 0;
            for (u32 j = 0; j < scene->visible_inst_count; ++j) {
                u32 inst = scene->visible_inst[j];
                if (inst >= room->first_instance && inst < cab) {
                    CHECK(inst == room->first_instance+level);
                    ++drawn;
                }
            }
            CHECK(drawn==1 && scene->eye_room==room);
            for (u32 j = 0; j < steps; ++j) district_step(game,scene,&cam,return_to_lift);
            for (u32 j = 0; j < 19; ++j) district_step(game,scene,&cam,idle);
            CHECK(scene->lift.room==room);
            u32 next = (level+1)%levels;
            for (u32 j=0; j<levels && scene->lift.target!=next; ++j)
                district_step(game,scene,&cam,up);
            CHECK(scene->lift.target==next);
            district_step(game,scene,&cam,enter);
            CHECK(scene->lift.moving);
            bool sealed = false;
            for (u32 j=0; j<420 && scene->lift.moving; ++j) {
                f32 old = player->pos.y;
                district_step(game,scene,&cam,walk);
                CHECK(fabsf(old-player->pos.y)<.51f);
                CHECK((next>level ? player->pos.y>=old-.001f : player->pos.y<=old+.001f));
                if (fabsf(old-player->pos.y)>.0001f) {
                    if (scene->lift.closed != 1 || !cam.hide_player)
                        fprintf(stderr,"Lift %u stop %u tick %u closed %.6f hidden %u y=%.5f eye=%.4f\n",
                                i, level, j, scene->lift.closed, (u32)cam.hide_player, player->pos.y, cam.eye.y);
                    CHECK(scene->lift.closed==1 && cam.hide_player);
                    CHECK(fabsf(cam.eye.y-player->pos.y-1.53f)<.01f);
                    if (!sealed) {
                        za_camera_update_matrices(&cam,16.f/9.f);
                        za_scene_cull(scene,&cam);
                        CHECK(scene->indoor_only && scene->visible_inst[0]==cab);
                        if (!level) test_lift_cameras(game,scene,&cam);
                        sealed = true;
                    }
                }
            }
            CHECK(!scene->lift.moving && sealed && scene->lift.closed==0);
        }
        CHECK(fabsf(player->pos.y-room->min[1])<.01f);
    }
    printf("[test] %u towers, %u landings entered and exited, checked ride cameras and returned to street level\n",towers,stops);
}

static void test_vertex_tables(const za_scene *s) {
    if (!s->asset.rooms) return;
    u32 meshes = 0, total = 0;
    for (u32 j=0; j<s->mesh_count; ++j) {
        bool indoor = false;
        for (u32 i=0; i<s->inst_count; ++i) {
            if (s->inst_mesh_idx[i]==j && (s->inst_flags[i]&ZA_INST_INTERIOR)) indoor = true;
        }
        if (!indoor) continue;
        za_mesh_data m = { 0 };
        CHECK(za_asset_map_mesh(s->asset.mesh_refs[j].path,&m)==ZA_OK);
        za_vertex_pack packed;
        CHECK(za_pack_vertices(&packed,m.vertices,m.header->vertex_count));
        CHECK(packed.bytes < m.header->vertex_count*sizeof(za_mesh_vertex));
        const za_vertex_keys *stream = (const za_vertex_keys *)packed.data;
        const u32 fields[] = { 0,12,32,40,48 };
        for (u32 i=0; i<m.header->vertex_count; ++i) {
            for (u32 k=0; k<4; ++k) {
                u32 width = fields[k+1]-fields[k];
                u32 offset = packed.offsets[k] + stream[i].key[k]*width;
                CHECK(!(packed.offsets[k]&15) && offset+width <= packed.bytes);
                CHECK(!memcmp((const u8 *)&m.vertices[i]+fields[k],packed.data+offset,width));
            }
        }
        ++meshes;
        total += m.header->vertex_count;
        free(packed.data);
        za_asset_unmap_mesh(&m);
    }
    CHECK(meshes && total);
    /* An attribute with 65,537 different values must fall back, never wrap. */
    za_vertex_pack large;
    za_mesh_vertex *v = calloc(65537,sizeof(*v));
    CHECK(v);
    for (u32 i=0; i<65537; ++i) v[i].pos[0] = (f32)i;
    CHECK(!za_pack_vertices(&large,v,65537) && !large.data);
    CHECK(za_pack_vertices(&large,v,65536));
    CHECK(((za_vertex_keys *)large.data)[65535].key[0]==UINT16_MAX);
    free(large.data);
    free(v);
    printf("[test] %u room templates, %u vertices unpacked bit-for-bit\n",meshes,total);
}

static void test_attendants(za_game *game, za_scene *s) {
    if (!s->hosts) return;
    za_camera_state cam = { 0 };
    cam.near_z = .075f;
    cam.far_z = 700.f;
    za_input idle = {0}, talk = {0};
    talk.keys_pressed[ZA_KEY_E] = true;
    za_game_set_mode(game, ZA_MODE_PLAY);
    u32 count = 0;
    for (u32 i=0; i<s->asset.header->room_count; ++i) {
        if (!s->hosts[i]) continue;
        u32 actor = s->hosts[i]-1;
        const za_scene_room *room = s->asset.rooms+i;
        const za_scene_char_desc *host = s->asset.chars+actor;
        CHECK(s->chars[actor].role_flags & ZA_CHAR_HOST);
        za_vec3 point = s->chars[actor].pos;
        CHECK(room==za_scene_room_at(s,point));
        bool reached = false;
        for (u32 j=0; j<32 && !reached; ++j) {
            f32 yaw = host->yaw + .19635f*(f32)((int)(j+1)/2)*(j%2 ? 1.f : -1.f);
            za_vec3 approach = za_v3_add(point,za_v3(-sinf(yaw)*1.78f,0,-cosf(yaw)*1.78f));
            if (za_scene_room_at(s,approach)!=room ||
                fabsf(za_scene_floor_at(s,approach)-point.y)>.07f) continue;
            za_vec3 test = za_scene_resolve_collisions(s,approach,.32f,1.65f);
            if (za_v3_len_sq(za_v3_sub(test,approach))>.0001f) continue;
            za_game_teleport(game,s,approach,yaw+ZA_PI);
            district_step(game,s,&cam,idle);
            za_camera_update_matrices(&cam,16.f/9.f);
            za_scene_cull(s,&cam);
            if (district_step(game,s,&cam,idle).near_npc_idx!=actor) continue;
            za_game_snapshot line = district_step(game,s,&cam,talk);
            CHECK(line.mode==ZA_MODE_DIALOGUE && line.talking_npc_idx==actor);
            CHECK(line.speaker && line.dialogue_line && line.dialogue_line[0]);
            CHECK(!strcmp(line.speaker,s->chars[actor].name));
            for (u32 k=0; k<36; ++k) {
                district_step(game,s,&cam,idle);
                za_camera_update_matrices(&cam,16.f/9.f);
                za_scene_cull(s,&cam);
            }
            CHECK(cam.hide_player && s->eye_room==room && s->player_room==room);
            u32 pages = 1;
            for (const char *p=host->dialogue; *p; ++p) if (*p=='|') ++pages;
            for (u32 k=0; k<pages; ++k)
                CHECK(district_step(game,s,&cam,talk).mode==
                      (k+1<pages ? ZA_MODE_DIALOGUE : ZA_MODE_PLAY));
            reached = true;
        }
        if (!reached) fprintf(stderr,"Cannot talk to %s at %s\n",s->chars[actor].name,room->name);
        CHECK(reached);
        ++count;
    }
    CHECK(count+s->street_count==s->char_count);
    printf("[test] %u indoor attendants approached and spoken to\n",count);
}

static void test_directory(za_game *game, za_scene *s) {
    if (!s->asset.rooms) return;
    za_camera_state cam = { 0 };
    cam.near_z = .075f;
    cam.far_z = 700.f;
    za_input map = { 0 }, ok = { 0 }, esc = { 0 }, click = { 0 }, walk = { 0 }, right = { 0 };
    map.keys_pressed[ZA_KEY_M] = ok.keys_pressed[ZA_KEY_ENTER] = true;
    esc.keys_pressed[ZA_KEY_ESC] = click.mouse_left_pressed = true;
    right.keys_pressed[ZA_KEY_RIGHT] = walk.keys[ZA_KEY_W] = true;
    u32 count = s->asset.header->room_count;
    za_char_runtime *player = &s->chars[s->player_idx];
    za_game_set_mode(game, ZA_MODE_PLAY);
    const za_directory *d = district_step(game,s,&cam,map).directory;
    CHECK(d && d->open);
    za_vec3 before = player->pos;
    za_input invalid = { .digit_count=3, .digits="000" };
    invalid.keys_pressed[ZA_KEY_ENTER] = true;
    district_step(game,s,&cam,invalid);
    CHECK(d->open && d->digits == 3 && !za_valid_door_number(d,count));
    za_input edit = { .digit_count=2, .digits="\b1" };
    district_step(game,s,&cam,edit);
    CHECK(d->open && d->selection == 1 && za_valid_door_number(d,count));
    u8 area = s->asset.rooms[d->selection-1].district;
    district_step(game,s,&cam,right);
    CHECK(area != s->asset.rooms[d->selection-1].district);
    district_step(game,s,&cam,ok);
    CHECK(!d->open && d->pin == d->selection && isfinite(d->bearing));
    CHECK(za_v3_len_sq(za_v3_sub(before,player->pos))==0);
    district_step(game,s,&cam,map);
    CHECK(d->selection==d->pin);
    district_step(game,s,&cam,ok);
    CHECK(!d->pin && !d->open);
    for (u32 i=0; i<count; ++i) {
        const za_scene_room *r = s->asset.rooms+i;
        CHECK(district_step(game,s,&cam,esc).mode==ZA_MODE_TITLE);
        district_step(game,s,&cam,map);
        CHECK(d->open);
        za_input number = {0};
        number.digit_count = (u8)snprintf(number.digits,sizeof(number.digits),"%03u",i+1);
        district_step(game,s,&cam,number);
        CHECK(d->selection==i+1 && d->entered==i+1 && d->digits==number.digit_count);
        for (int j=0; j < 2; ++j) {
            click.viewport_w = j ? 1920 : 1280;
            click.viewport_h = j ? 1080 : 720;
            za_map_layout l = za_map_layout_for((f32)click.viewport_w,(f32)click.viewport_h);
            click.mouse_x = (i32)roundf(l.x+l.scale*za_map_u((r->min[0]+r->max[0])*.5f));
            click.mouse_y = (i32)roundf(l.y+l.scale*za_map_v((r->min[2]+r->max[2])*.5f));
            district_step(game,s,&cam,click);
            CHECK(d->selection==i+1 && !d->digits);
            bool listed = false;
            for (int k = 0; k < ZA_LIST_ROWS; ++k) {
                u32 row = za_directory_row(d,s,k);
                if (row == ZA_INVALID_INDEX) break;
                CHECK(row<count && s->asset.rooms[row].district==r->district);
                listed |= row==i;
            }
            CHECK(listed);
        }
        CHECK(district_step(game,s,&cam,ok).mode==ZA_MODE_PLAY);
        CHECK(!d->open && !d->pin && !za_scene_room_at(s, player->pos));
        za_vec3 delta = za_v3_sub(player->pos,za_v3(r->door[0],r->door[1],r->door[2]));
        CHECK(fabsf(delta.x*r->nx+delta.z*r->nz-1.86f)<.01f);
        CHECK(fabsf(delta.y)<.13f);
        for (u32 j=0; j<64; ++j) district_step(game,s,&cam,walk);
        CHECK(za_scene_room_at(s,player->pos)==r);
        za_camera_update_matrices(&cam,16.f/9.f);
        za_scene_cull(s,&cam);
        district_step(game,s,&cam,(za_input){0});
        CHECK(d->visited[i]);
    }
    CHECK(d->visited_count==count);
    printf("[test] %u numbered addresses and clickable roofs at 720p and 1080p, every starting point walked into its building\n",count);
}

static void test_doorways(za_game *game, za_scene *scene) {
    if (!scene->asset.rooms) return;
    CHECK(scene->grid.ids);
    za_camera_state cam = { 0 };
    cam.near_z = .075f;
    cam.far_z = 700.f;
    za_char_runtime *player = &scene->chars[scene->player_idx];
    za_input forward = { 0 }, back = { 0 }, toggle = { 0 };
    forward.keys[ZA_KEY_W] = back.keys[ZA_KEY_S] = true;
    toggle.keys_pressed[ZA_KEY_V] = true;
    u32 count = scene->asset.header->room_count;
    for (u32 i = 0; i < count; ++i) {
        const za_scene_room *room = &scene->asset.rooms[i];
        za_vec3 door = za_v3(room->door[0], room->door[1], room->door[2]);
        za_vec3 normal = za_v3(room->nx, 0, room->nz);
        za_vec3 curb = za_v3_add(door, za_v3_scale(normal, .81f));
        CHECK(fabsf(za_scene_sample_ground(scene, curb.x, curb.z, 0)-door.y) < .1f);
        za_game_teleport(game, scene, curb, atan2f(room->nx, room->nz));
        za_input center = { 0 };
        center.keys_pressed[ZA_KEY_C] = true;
        district_step(game, scene, &cam, center);
        forward.keys[ZA_KEY_SHIFT] = back.keys[ZA_KEY_SHIFT] = (i&1) != 0;
        u32 steps = (i&1) ? 26 : 45;
        for (u32 j = 0; j < steps; ++j) {
            CHECK(district_step(game, scene, &cam, forward).mode == ZA_MODE_PLAY);
            if (!(isfinite(cam.eye.y) && cam.eye.y >= door.y+.28f))
                fprintf(stderr, "Camera at %u %s: %.3f, door %.3f\n", i, room->name, cam.eye.y, door.y);
            CHECK(isfinite(cam.eye.y) && cam.eye.y >= door.y+.28f);
            za_camera_update_matrices(&cam, 16.f/9.f);
            za_scene_cull(scene, &cam);
            if (fabsf(za_v3_dot(za_v3_sub(player->pos, door), normal)) < .54f)
                CHECK(scene->door_open[i] == 255);
        }
        f32 depth = za_v3_dot(za_v3_sub(door, player->pos), normal);
        if (za_scene_room_at(scene, player->pos) != room || depth < .77f)
            fprintf(stderr, "Blocked entering room %u %s: %.3fm\n", i, room->name, depth);
        CHECK(za_scene_room_at(scene, player->pos) == room && depth >= .77f);
        CHECK(district_step(game, scene, &cam, toggle).mode == ZA_MODE_PLAY && cam.hide_player);
        za_camera_update_matrices(&cam, 16.f/9.f);
        za_scene_cull(scene, &cam);
        CHECK(scene->eye_room == room);
        bool visible = false;
        for (u32 k = 0; k < scene->visible_inst_count; ++k)
            if (scene->visible_inst[k] == room->first_instance) visible = true;
        CHECK(visible);
        district_step(game, scene, &cam, toggle);
        for (u32 j = 0; j < steps + 9; ++j)
            CHECK(district_step(game, scene, &cam, back).mode == ZA_MODE_PLAY);
        CHECK(za_v3_dot(za_v3_sub(player->pos, door), normal) > .41f);

        /* Spring into the opening close to the apex of a normal jump. */
        za_game_teleport(game, scene, curb, atan2f(room->nx, room->nz));
        za_input jump = {0};
        jump.keys[ZA_KEY_W] = true;
        bool crossed = false;
        for (u32 j = 0; j < 42; ++j) {
            jump.keys_pressed[ZA_KEY_SPACE] = j == 0;
            district_step(game, scene, &cam, jump);
            if (fabsf(za_v3_dot(za_v3_sub(player->pos, door), normal)) < .32f) {
                crossed = true;
                CHECK(player->pos.y+1.70f <= door.y+room->height+.005f);
            }
        }
        CHECK(crossed && za_scene_room_at(scene, player->pos) == room);
    }

    /* The loft shares XZ coordinates with the kitchen. Approach its stairs
       from both directions without teleporting between the two floors. */
    u32 climbed = 0;
    for (u32 i = scene->ground_count; i < scene->asset.header->ramp_count; ++i) {
        const za_scene_ramp *r = &scene->asset.ramps[i];
        f32 dx = r->y10-r->y00, dz = r->y01-r->y00;
        f32 rise = fabsf(dx)+fabsf(dz);
        if (rise < .5f) continue;
        f32 base = ZA_MIN(r->y00, r->y11);
        za_vec3 dir = za_v3_norm(za_v3(dx, 0, dz));
        f32 length = fabsf(dir.x)*(r->max_x-r->min_x) + fabsf(dir.z)*(r->max_z-r->min_z);
        za_vec3 mid = za_v3((r->max_x+r->min_x)*.5f, base, (r->max_z+r->min_z)*.5f);
        const za_scene_room *room = za_scene_room_at(scene, mid);
        CHECK(room && za_v3_dot(dir, za_v3(room->nx,0,room->nz)) < -.999f);
        za_vec3 curb = za_v3_sub(za_v3(room->door[0],base,room->door[2]),za_v3_scale(dir,.9f));
        za_vec3 right = za_v3(room->nz,0,-room->nx);
        za_vec3 turn = za_v3_sub(mid, za_v3_scale(dir,length*.5f+.54f));
        f32 straight = za_v3_dot(za_v3_sub(turn,curb),dir);
        f32 across = za_v3_dot(za_v3_sub(turn,curb),right);
        za_game_teleport(game,scene,curb,atan2f(room->nx,room->nz));
        walk_axis(game,scene,&cam,false,straight);
        walk_axis(game,scene,&cam,true,across);
        if (za_v3_len(za_v3_sub(turn,player->pos)) > .14f)
            fprintf(stderr,"Blocked approach to stairs %u %s: %.2f %.2f vs %.2f %.2f\n",i,room->name,
                    player->pos.x,player->pos.z,turn.x,turn.z);
        CHECK(za_v3_len(za_v3_sub(turn,player->pos)) < .14f);
        walk_axis(game,scene,&cam,false,length+1.24f);
        if (player->pos.y < base+rise-.14f)
            fprintf(stderr, "Stair %u blocked at %.2f %.2f %.2f\n", i, player->pos.x, player->pos.y, player->pos.z);
        CHECK(player->pos.y > base+rise-.14f);
        walk_axis(game,scene,&cam,false,-length-1.24f);
        CHECK(fabsf(player->pos.y-base) < .1f);
        walk_axis(game,scene,&cam,true,-across);
        walk_axis(game,scene,&cam,false,-straight);
        CHECK(za_v3_len(za_v3_sub(curb,player->pos)) < .2f);
        ++climbed;
    }
    CHECK(climbed > 0);
    printf("[test] %u entrances walked in and out, jumped through each, %u staircases climbed and descended\n", count, climbed);
}

/* Offline mixing has the same inputs as the live audio thread. Check that
   nothing fades outside or in the opening, then let the room settle. */
static void test_room_audio(za_arena *arena, const za_scene *source) {
    za_arena_mark mark = za_arena_mark_get(arena);
    za_scene view = *source;
    const za_scene_room *room = view.asset.rooms;
    za_vec3 eye = za_v3(room->door[0],room->door[1]+1.5f,room->door[2]);
    za_audio *street = NULL, *inside = NULL;
    CHECK(za_audio_create_offline(&street,arena)==ZA_OK);
    CHECK(za_audio_create_offline(&inside,arena)==ZA_OK);
    i16 a[ZA_AUDIO_CH*800], b[ZA_AUDIO_CH*800];
    view.player_room = view.eye_room = NULL;
    za_audio_update(street,&view,eye,0.f);
    view.eye_room = room;
    view.door_open[0] = 255;
    za_audio_update(inside,&view,eye,0.f);
    CHECK(za_audio_render(street,a,800) && za_audio_render(inside,b,800));
    CHECK(!memcmp(a,b,sizeof(a)));
    view.door_open[0] = 0;
    za_audio_update(inside,&view,eye,0.f);
    for (u32 j=0; j<48; ++j) {
        CHECK(za_audio_render(street,a,800) && za_audio_render(inside,b,800));
        if (!j) CHECK(abs(a[0]-b[0])<16);
    }
    u64 outdoors = 0, indoors = 0;
    for (u32 i=0; i<ZA_ARRAY_LEN(a); ++i) {
        outdoors += (u64)abs(a[i]);
        indoors += (u64)abs(b[i]);
    }
    /* The interior has its own score and room tone now. Check the actual
       street layer separately from the total power at the listener. */
    CHECK(indoors>0 && outdoors>0 && memcmp(a,b,sizeof(a)));
    f32 street_gain=za_audio_offline_gain(street,"street");
    CHECK(street_gain>0 && za_audio_offline_gain(inside,"street")<street_gain*.1f);
    CHECK(za_audio_offline_gain(inside,"teacups")>.1f);
    CHECK(za_audio_offline_gain(inside,"shop")>.1f);
    CHECK(za_audio_offline_gain(street,"shop")==0);

    u32 cast=0, lines=0;
    for (u32 i=0; i<source->char_count; ++i) {
        const za_char_runtime *actor=source->chars+i;
        if (!(actor->role_flags & ZA_CHAR_NPC)) continue;
        ++cast;
        char script[128];
        memcpy(script,actor->dialogue,sizeof(script));
        char *line=script;
        while (*line) {
            char *next=strchr(line,'|');
            if (next) *next=0;
            CHECK(za_audio_dialogue(inside,i,actor->name,line));
            f32 activity=0;
            for (u32 j=0; j<60; ++j) {
                CHECK(za_audio_render(inside,b,800));
                f32 level=za_audio_mouth(inside);
                activity=ZA_MAX(activity,level);
            }
            CHECK(activity>.01f);
            ++lines;
            if (!next) break;
            line=next+1;
        }
    }
    CHECK(cast==64 && lines==86);
    CHECK(!za_audio_dialogue(inside,1,"Haru","different script"));
    CHECK(za_audio_render(inside,b,800) && za_audio_mouth(inside)==0);
    printf("[test] %u voiced actors, %u pages, rapid skips and subtitle fallback passed\n",cast,lines);

    za_audio_set_levels(street,(za_audio_levels){0,0,0,0});
    za_audio_update(street,&view,eye,0);
    for (u32 j=0; j<360; ++j) CHECK(za_audio_render(street,a,800));
    for (u32 i=0; i<ZA_ARRAY_LEN(a); ++i) CHECK(a[i]==0);
    za_audio_set_levels(street,(za_audio_levels){0,0,1,1});
    for (u32 k=0; k<ZA_SFX_COUNT; ++k) {
        za_audio_play_ui(street,k);
        bool heard=false;
        for (u32 j=0; j<90; ++j) {
            CHECK(za_audio_render(street,a,800));
            for (u32 i=0; i<ZA_ARRAY_LEN(a); ++i) if (a[i]) heard=true;
        }
        CHECK(heard);
    }
    CHECK(!za_audio_render(NULL,a,1));
    view.eye_room=NULL;
    view.near_door=NULL;
    view.mood=ZA_MOOD_DAY;
    view.time_sec=0;
    za_audio_set_levels(street,(za_audio_levels){1,1,1,1});
    za_audio_update(street,&view,za_v3(0,1.5f,66),0);
    for (u32 j=0; j<120; ++j) CHECK(za_audio_render(street,a,800));
    CHECK(za_audio_offline_gain(street,"quay")>.30f && za_audio_offline_gain(street,"rail")>.19f);
    view.mood=ZA_MOOD_DUSK;
    za_audio_update(street,&view,za_v3(0,1.5f,18),0);
    for (u32 j=0; j<120; ++j) CHECK(za_audio_render(street,a,800));
    CHECK(za_audio_offline_gain(street,"water")>.2f && za_audio_offline_gain(street,"rail")==0);
    CHECK(za_audio_offline_gain(street,"night")>.30f && za_audio_offline_gain(street,"crickets")>.2f);
    view.mood=ZA_MOOD_GOLDEN;
    za_audio_update(street,&view,za_v3(0,1.5f,18),0);
    for (u32 j=0; j<120; ++j) CHECK(za_audio_render(street,a,800));
    CHECK(za_audio_offline_gain(street,"sunset")>.30f);
    const za_char_runtime *npc=source->chars+1;
    CHECK(za_audio_dialogue(street,1,npc->name,"See the star on that clock?"));
    for (u32 j=0; j<30; ++j) CHECK(za_audio_render(street,a,800));
    CHECK(za_audio_offline_gain(street,"sunset")<.15f);
    CHECK(!za_audio_dialogue(street,ZA_INVALID_INDEX,NULL,NULL));
    for (u32 j=0; j<180; ++j) CHECK(za_audio_render(street,a,800));
    CHECK(za_audio_offline_gain(street,"sunset")>.30f);
    printf("[test] rail, water, time of day, voice ducking, effects and mute passed\n");
    za_audio_destroy(inside);
    za_audio_destroy(street);
    za_arena_mark_pop(arena,mark);
    printf("[test] continuous audio at the open door and attenuation in the closed room\n");
}

/* No resets or position overrides between the bridge and throne. Catch
   even a one-frame warp, also on the staircase and under the archway. */
static void test_continuous_walk(za_config cfg, za_arena *arena, za_scene *scene) {
    za_game *game = NULL;
    const za_visit *path = za_visits + ZA_BRIDGE_WALK;
    cfg.start_in_play = true;
    cfg.directory = false;
    snprintf(cfg.arrival,sizeof(cfg.arrival),"%s",path->name);
    CHECK(za_game_create(&game,arena,scene,&cfg) == ZA_OK);
    za_game_set_mood(game,scene,path->mood);
    za_camera_state cam = {0};
    cam.near_z = .1f;
    cam.far_z = 900.f;
    za_route_stats route = {0};
    za_vec3 last = scene->chars[scene->player_idx].pos;
    f32 distance = 0, longest = 0;
    for (u32 t=0; t<path->ticks; ++t) {
        scene->time_sec = t*(1.f/60.f);
        za_game_snapshot snap = district_step(game,scene,&cam,path->input(t));
        za_camera_update_matrices(&cam,16.f/9.f);
        za_scene_cull(scene,&cam);
        za_record_crossing(&route,scene);
        CHECK(za_visit_on_course(path,t,scene,snap.mode));
        za_vec3 p = scene->chars[scene->player_idx].pos;
        f32 step = za_v3_len(za_v3_sub(p,last));
        CHECK(step < .15f);
        if (snap.mode == ZA_MODE_PLAY) {
            za_vec3 head = za_v3_add(p,za_v3(0,1.42f,0));
            CHECK(cam.hide_player || za_v3_len_sq(za_v3_sub(head,cam.eye)) >= .61f*.61f);
        }
        longest = ZA_MAX(longest,step);
        distance += step;
        last = p;
    }
    CHECK(route.entered == 3 && route.exited == 2);
    printf("[test] continuous %.1f m from bridge to dais, %u ticks, longest step %.3f m\n",
           distance,path->ticks,longest);
}

static void test_asterfall(za_config cfg, za_arena *arena, za_scene *scene) {
    if (scene->asset.rooms) test_room_audio(arena,scene);
    za_arena_mark mark = za_arena_mark_get(arena);
    size_t bytes = scene->char_count * sizeof(za_char_runtime);
    za_char_runtime *original = za_arena_push(arena, bytes, 16);
    CHECK(original && scene->char_count >= 5);
    memcpy(original, scene->chars, bytes);
    za_mood mood = scene->mood;
    f32 time = scene->time_sec;
    cfg.start_in_play = false;
    cfg.initial_mood = ZA_MOOD_DAY;
    za_game *game = NULL;
    CHECK(za_game_create(&game, arena, scene, &cfg) == ZA_OK);
    za_char_runtime *player = &scene->chars[scene->player_idx];
    za_camera_state cam = { 0 };
    za_input enter = { 0 }, esc = { 0 }, next = { 0 }, run = { 0 }, idle = { 0 };
    enter.keys_pressed[ZA_KEY_ENTER] = true;
    esc.keys_pressed[ZA_KEY_ESC] = true;
    next.keys_pressed[ZA_KEY_DOWN] = true;
    run.keys[ZA_KEY_W] = run.keys[ZA_KEY_SHIFT] = true;
    CHECK(district_step(game, scene, &cam, enter).mode == ZA_MODE_PLAY);
    CHECK(scene->mood == ZA_MOOD_DAY && fabsf(player->pos.z - 20.5f) < .1f);
    CHECK(cam.aim.z < cam.eye.z && cam.eye.y > 0.3f);
    /* Start at the player's orbit, visit each composed camera, skip entry
       markers and return to the same position, including reverse wrap. */
    za_input photo = {0}, right = {0}, left = {0}, reset = {0};
    photo.keys_pressed[ZA_KEY_F2] = true;
    right.keys_pressed[ZA_KEY_RIGHT] = left.keys_pressed[ZA_KEY_LEFT] = true;
    reset.keys_pressed[ZA_KEY_C] = true;
    CHECK(district_step(game, scene, &cam, photo).mode == ZA_MODE_PHOTO);
    CHECK(!za_game_set_photo_view(game, scene, ZA_INVALID_INDEX, true));
    for (u32 j = 0; j < scene->asset.header->camera_count; ++j) {
        const za_scene_camera_desc *view = &scene->asset.cameras[j];
        if (!strncmp(view->name, "arrival_", 8)) continue;
        za_game_snapshot snap = district_step(game, scene, &cam, right);
        CHECK(snap.photo_view && !strncmp(snap.photo_view, view->name, sizeof(view->name)));
        CHECK(cam.eye.x == view->eye[0] && cam.eye.y == view->eye[1] && cam.eye.z == view->eye[2]);
        CHECK(cam.fov_deg == view->fov_deg && (u32)snap.mood == view->mood);
    }
    CHECK(!strcmp(district_step(game, scene, &cam, right).photo_view, "citadel"));
    CHECK(!strcmp(district_step(game, scene, &cam, left).photo_view, "map"));
    CHECK(!district_step(game, scene, &cam, reset).photo_view);
    CHECK(district_step(game, scene, &cam, esc).mode == ZA_MODE_PLAY);
    CHECK(fabsf(player->pos.z - 20.5f) < .1f && cam.aim.z < cam.eye.z);
    /* Entering photo mode mid-sprint must not slide the player around. */
    for (u32 j = 0; j < 20; ++j) district_step(game, scene, &cam, run);
    const f32 stopped = player->pos.z;
    CHECK(district_step(game, scene, &cam, photo).mode == ZA_MODE_PHOTO);
    for (u32 j = 0; j < 30; ++j) district_step(game, scene, &cam, run);
    CHECK(player->pos.z == stopped);
    CHECK(district_step(game, scene, &cam, photo).mode == ZA_MODE_PLAY);
    za_game_teleport(game, scene, za_v3(0, 0, 20.5f), 0);
    /* Actual movement, including the uphill grade and the two gate piers. */
    for (u32 j = 0; j < 765; ++j) {
        district_step(game, scene, &cam, run);
        CHECK(cam.eye.y > 0.25f && fabsf(player->pos.x) < 0.1f);
    }
    CHECK(player->pos.y > 3.98f && player->pos.z < -48.6f && player->pos.z > -49.1f);
    CHECK(district_step(game, scene, &cam, esc).mode == ZA_MODE_TITLE);
    CHECK(district_step(game, scene, &cam, next).menu_index == 1);
    CHECK(district_step(game, scene, &cam, enter).mode == ZA_MODE_PLAY);
    CHECK(scene->mood == ZA_MOOD_GOLDEN && player->pos.z < 4 && cam.aim.z < cam.eye.z);
    CHECK(district_step(game, scene, &cam, esc).mode == ZA_MODE_TITLE);
    CHECK(district_step(game, scene, &cam, next).menu_index == 2);
    CHECK(district_step(game, scene, &cam, enter).mode == ZA_MODE_PLAY);
    CHECK(scene->mood == ZA_MOOD_DUSK && cam.aim.z > cam.eye.z);
    for (u32 j = 0; j < 790; ++j) district_step(game, scene, &cam, run);
    if (scene->asset.rooms) {
        const za_scene_room *terminal = za_scene_room_at(scene, player->pos);
        CHECK(player->pos.z > 92.f && terminal && !strcmp(terminal->name, "Meridian Station"));
    } else CHECK(player->pos.z > 88.4f && player->pos.z < 89.0f);

    /* Reproduce the end of the dusk benchmark, backing toward the canal.
       The orbit should clear the railing even when the eye passes over it. */
    za_config entry = cfg;
    char *args[] = { "test", "--arrival", "quay" };
    za_config_parse_args(&entry, 3, args);
    za_game *quay = NULL;
    CHECK(za_game_create(&quay, arena, scene, &entry) == ZA_OK);
    CHECK(scene->mood == ZA_MOOD_DUSK && entry.start_in_play);
    for (u32 frame = 0; frame < 600; ++frame) {
        za_input keys = {0};
        za_route_input(&keys, frame);
        district_step(quay, scene, &cam, keys);
    }
    CHECK(player->pos.z > 26 && cam.eye.z < 26 && cam.eye.y >= 2.1f);

    /* Side crossings must be passable. The rail between them stops a jump. */
    for (int s = -1; s <= 1; s += 2) {
        za_game_teleport(game, scene, za_v3(s*34.0f, 0, 7), ZA_PI);
        for (u32 j = 0; j < 254; ++j) district_step(game, scene, &cam, run);
        CHECK(player->pos.z > 29);
    }
    za_game_teleport(game, scene, za_v3(14.9f, 0, 6), ZA_PI);
    for (u32 j = 0; j < 94; ++j) {
        run.keys_pressed[ZA_KEY_SPACE] = j == 21;
        district_step(game, scene, &cam, run);
    }
    CHECK(player->pos.z > 8.8f && player->pos.z < 9.5f);

    /* The camera cannot orbit below the bridge or through a storefront. */
    za_game_teleport(game, scene, za_v3(0, 0, 18), 0);
    za_input low = { 0 };
    low.mouse_right = true;
    low.mouse_dy = -260;
    district_step(game, scene, &cam, low);
    CHECK(cam.eye.y >= .35f);
    /* Aim past the solid return beside Star Books. Its old test point is now the doorway. */
    za_game_teleport(game, scene, za_v3(-7.63f, 0, 1.21f), -ZA_PI/2);
    district_step(game, scene, &cam, idle);
    CHECK(cam.eye.x > -8.34f && cam.eye.x < -7.3f);

    test_attendants(game, scene);
    test_directory(game, scene);
    test_doorways(game, scene);
    test_lifts(game, scene);

    /* Over a round trip, no pedestrian is allowed inside a solid or a railing. */
    za_game_teleport(game, scene, za_v3(0, 0, 21), 0);
    u32 residents = 0;
    for (u32 i = 0; i < scene->char_count; ++i) {
        if (scene->chars[i].role_flags & ZA_CHAR_RESIDENT) ++residents;
    }
    CHECK(residents > 0);
    for (u32 j = 0; j < 2750; ++j) {
        district_step(game, scene, &cam, idle);
        for (u32 i = 0; i < scene->char_count; ++i) {
            if (!(scene->chars[i].role_flags & ZA_CHAR_RESIDENT)) continue;
            za_vec3 p = scene->chars[i].pos;
            za_vec3 q = za_scene_resolve_collisions(scene, p, .26f, 1.65f);
            if (za_v3_len(za_v3_sub(p, q)) > .001f)
                fprintf(stderr, "Resident %s blocked at %.2f %.2f\n", scene->chars[i].name, p.x, p.z);
            CHECK(za_v3_len(za_v3_sub(p, q)) <= .001f);
        }
    }

    /* Dialogue halts a walker and releasing them resumes the same route. */
    za_char_runtime *npc = &scene->chars[4];
    za_game_teleport(game, scene, za_v3_add(npc->pos, za_v3(1, 0, 0)), 0);
    za_input talk = { 0 };
    talk.keys_pressed[ZA_KEY_E] = true;
    za_game_snapshot snap = district_step(game, scene, &cam, talk);
    CHECK(snap.mode == ZA_MODE_DIALOGUE && snap.talking_npc_idx == 4 && snap.dialogue_line);
    f32 before = npc->route_time;
    for (int i = 0; i < 30; ++i) district_step(game, scene, &cam, idle);
    CHECK(npc->route_time == before && npc->speed == 0);
    district_step(game, scene, &cam, esc);
    za_game_teleport(game, scene, za_v3(0, 0, 21), 0);
    district_step(game, scene, &cam, idle);
    CHECK(npc->route_time != before);

    if (scene->asset.rooms) test_continuous_walk(cfg,arena,scene);

    /* Check transforms for the same frame twice to catch accumulated offsets. */
    scene->time_sec = 2.0f;
    za_scene_cull(scene, NULL);
    for (u32 i = 0; i < scene->inst_count; ++i) {
        if (!(scene->inst_flags[i] & (ZA_INST_RAIL | ZA_INST_AIRSHIP))) continue;
        f32 x = scene->inst_models[i].m[12];
        CHECK(x != scene->asset.instances[i].model[12]);
        za_scene_cull(scene, NULL);
        CHECK(x == scene->inst_models[i].m[12]);
    }
    scene->mood = mood;
    scene->time_sec = time;
    za_scene_cull(scene, NULL);
    memcpy(scene->chars, original, bytes);
    za_arena_mark_pop(arena, mark);
    printf("[test] Shiomi entries, bridges, steps, gate, photo views, camera, %u walkers, dialogue and transit passed\n", residents);
}

int main(int argc, char **argv) {
    test_arena();
    test_shadow_coverage();
    test_pacing();
    za_config cfg;
    za_config_default(&cfg);
    za_config_parse_args(&cfg, argc, argv);
    cfg.headless = cfg.start_in_play = true;
    za_arena arena, upload;
    CHECK(za_arena_init(&arena, 128u << 20) == ZA_OK);
    CHECK(za_arena_init(&upload, 128u << 20) == ZA_OK);
    za_renderer *renderer = NULL;
    CHECK(za_renderer_create(&renderer, &arena, NULL, 640, 360, &cfg) == ZA_OK);
    test_material_tiles(za_renderer_gpu(renderer));
    za_scene scene;
    CHECK(za_scene_load(&arena, &upload, &scene, cfg.scene_path) == ZA_OK);
    for (u32 i = 0; i < scene.tex_count; ++i) {
        CHECK(scene.textures[i].header && !scene.textures[i].pixels);
    }
    test_vertex_tables(&scene);
    test_swap_chain(cfg, &scene);
    CHECK(za_renderer_upload_scene(renderer, &scene) == ZA_OK);
    za_renderer *reference = NULL;
    bool compare_cache = cfg.rt_backend == ZA_RT_COMPUTE && !cfg.disable_ray_reuse;
    if (cfg.rt_backend == ZA_RT_DXR || compare_cache) {
        za_config sw = cfg;
        sw.disable_ray_reuse = compare_cache;
        sw.rt_backend = ZA_RT_COMPUTE;
        CHECK(za_renderer_create(&reference, &arena, NULL, 640, 360, &sw) == ZA_OK);
        CHECK(za_renderer_upload_scene(reference, &scene) == ZA_OK);
    }
    za_scene_finish_upload(&scene, &upload);
    CHECK(!upload.base && !scene.textures && !scene.meshes);
    CHECK(scene.rig_count && !scene.rigs[0].vertices && scene.rigs[0].bones);
    if (za_is_asterfall(&scene)) test_asterfall(cfg, &arena, &scene);
    test_bvh(&scene.bvh);
    test_sun_slopes();
    test_sun_grid(&scene);
    test_sun_lists(&scene);
    test_sun_fallbacks();
    if (compare_cache) test_ray_reuse(renderer, reference, &scene);
    test_frames(&cfg, renderer, compare_cache ? NULL : reference, &arena, &scene);
    za_renderer_destroy(reference);
    za_renderer_destroy(renderer);
    za_arena_destroy(&arena);
    return 0;
}
