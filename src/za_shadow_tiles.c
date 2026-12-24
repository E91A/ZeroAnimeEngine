#include "za_shadow_tiles.h"

/* Convert two 64-pixel columns to a single 128-pixel D32 tile. */
static u32 collapse_pairs(u32 bits) {
    bits = (bits | (bits >> 1)) & 0x55555555u;
    bits = (bits | (bits >> 1)) & 0x33333333u;
    bits = (bits | (bits >> 2)) & 0x0f0f0f0fu;
    bits = (bits | (bits >> 4)) & 0x00ff00ffu;
    return (bits | (bits >> 8)) & 0x0000ffffu;
}

/* The shader rejects empty 64x64 cells before doing any shadow reads.
   PCF and bilinear filtering can still touch an adjacent cell, including
   its diagonal. Include all eight neighbours before reducing to tiles. */
void za_shadow_coverage(const u32 rows[32], u16 tiles[16]) {
    for (u32 y = 0; y < 16; ++y) {
        u32 row = rows[2*y] | rows[2*y+1];
        if (y) row |= rows[2*y-1];
        if (y < 15) row |= rows[2*y+2];
        tiles[y] = (u16)collapse_pairs(row | (row << 1) | (row >> 1));
    }
}

bool za_shadow_check_layout(za_gpu12 *g, ID3D12Resource *shadow) {
    D3D12_TILE_SHAPE shape = { 0 };
    UINT count = 0;
    ID3D12Device_GetResourceTiling(g->dev, shadow, &count, NULL, &shape, NULL, 0, NULL);
    return count == ZA_SHADOW_TILES && shape.WidthInTexels == 128 && shape.HeightInTexels == 128;
}

static void map_span(za_gpu12 *g, ID3D12Resource *shadow, ID3D12Heap *heap, UINT first, UINT count) {
    D3D12_TILED_RESOURCE_COORDINATE start = { first % 16, first / 16, 0, 0 };
    D3D12_TILE_REGION_SIZE region = { count, FALSE, 0, 0, 0 };
    UINT offset = 0;
    ID3D12CommandQueue_UpdateTileMappings(g->queue, shadow, 1, &start, &region, heap, 1, NULL,
                                          &offset, &count, D3D12_TILE_MAPPING_FLAG_NONE);
}

/* Raster-only lighting and crowded scenes get the entire map. The original
   heap continues to hold the first tiles and all three bloom targets. */
static bool map_all(za_gpu12 *g, za_shadow_pages *pages, ID3D12Resource *shadow, ID3D12Heap *heap) {
    UINT extra = ZA_SHADOW_TILES - pages->capacity;
    if (!pages->overflow) {
        D3D12_HEAP_DESC desc = { 0 };
        desc.SizeInBytes = (u64)extra * D3D12_TILED_RESOURCE_TILE_SIZE_IN_BYTES;
        desc.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        desc.Properties.CreationNodeMask = desc.Properties.VisibleNodeMask = 1;
        desc.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_RT_DS_TEXTURES;
        if (!ZA_DX(ID3D12Device_CreateHeap(g->dev, &desc, &IID_ID3D12Heap, (void **)&pages->overflow))) return false;
    }
    map_span(g, shadow, heap, 0, pages->capacity);
    map_span(g, shadow, pages->overflow, pages->capacity, extra);
    pages->full = true;
    pages->retire = 0;
    ++pages->updates;
    return true;
}

static UINT count_tiles(const u16 rows[16]) {
    UINT count = 0;
    for (UINT y = 0; y < 16; ++y) {
        u32 bits = rows[y];
        while (bits) {
            bits &= bits - 1;
            ++count;
        }
    }
    return count;
}

/* Reserve neighbouring tiles on a miss. Growing one ring while there is
   room lets the camera travel several metres without resubmitting mappings.
   Never remove a tile which could be read this frame. */
static void grow_coverage(u16 map[16], UINT capacity) {
    for (;;) {
        u16 candidates[4][16];
        for (UINT y = 0; y < 16; ++y) {
            u16 row = map[y];
            u16 vertical = row;
            if (y) vertical |= map[y - 1];
            if (y < 15) vertical |= map[y + 1];
            u16 horizontal = (u16)(row | (row << 1) | (row >> 1));
            candidates[0][y] = (u16)(vertical | (vertical << 1) | (vertical >> 1));
            candidates[1][y] = vertical | horizontal;
            candidates[2][y] = horizontal;
            candidates[3][y] = vertical;
        }
        UINT i = 0;
        while (i < ZA_ARRAY_LEN(candidates) && count_tiles(candidates[i]) > capacity) ++i;
        if (i == ZA_ARRAY_LEN(candidates) || !memcmp(map, candidates[i], sizeof(candidates[i]))) return;
        memcpy(map, candidates[i], sizeof(candidates[i]));
    }
}

bool za_shadow_map(za_gpu12 *g, za_shadow_pages *pages, ID3D12Resource *shadow, ID3D12Heap *heap,
                   const u32 *rows) {
    if (!pages->capacity) return true;
    if (pages->retire && ID3D12Fence_GetCompletedValue(g->fence) >= pages->retire) {
        ZA_RELEASE(pages->overflow);
        pages->retire = 0;
    }
    u16 needed[16], combined[16];
    if (rows) za_shadow_coverage(rows, needed);
    else memset(needed, 0xff, sizeof(needed));
    bool covered = !pages->full;
    for (UINT y = 0; y < 16; ++y) {
        combined[y] = pages->mapped[y] | needed[y];
        if (combined[y] != pages->mapped[y]) covered = false;
    }
    /* Leave old tiles in place until the pool actually fills. Walking
       within the same neighbourhood rarely requires a queue operation. */
    UINT count = count_tiles(needed);
    pages->peak = ZA_MAX(pages->peak, count);
    if (covered) return true;
    if (pages->full && count > pages->capacity) return true;
    if (!za_gpu_finish_present(g)) return false;
    if (count > pages->capacity) return map_all(g, pages, shadow, heap);

    grow_coverage(needed, pages->capacity);
    for (UINT y = 0; y < 16; ++y) combined[y] = pages->mapped[y] | needed[y];
    const u16 *map = count_tiles(combined) <= pages->capacity ? combined : needed;
    D3D12_TILE_RANGE_FLAGS flags[ZA_SHADOW_TILES];
    UINT offsets[ZA_SHADOW_TILES], sizes[ZA_SHADOW_TILES];
    UINT ranges = 0, next = 0;
    for (UINT i = 0; i < ZA_SHADOW_TILES; ++i) {
        bool resident = (map[i / 16] & (1u << (i % 16))) != 0;
        D3D12_TILE_RANGE_FLAGS flag = resident ? D3D12_TILE_RANGE_FLAG_NONE : D3D12_TILE_RANGE_FLAG_NULL;
        if (!ranges || flags[ranges-1] != flag) {
            flags[ranges] = flag;
            offsets[ranges] = resident ? next : 0;
            sizes[ranges++] = 0;
        }
        ++sizes[ranges-1];
        next += resident;
    }
    ID3D12CommandQueue_UpdateTileMappings(g->queue, shadow, 1, NULL, NULL, heap, ranges, flags,
                                          offsets, sizes, D3D12_TILE_MAPPING_FLAG_NONE);
    /* Unmapping is asynchronous. Keep overflow storage alive past the
       fence submitted after the mapping change. */
    if (pages->full) pages->retire = g->submitted + 1;
    pages->full = false;
    memcpy(pages->mapped, map, sizeof(pages->mapped));
    ++pages->updates;
    return true;
}
