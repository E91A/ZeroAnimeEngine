#include "za_gpu_scene.h"

enum { TILE_SIDE = 128 };

/* Count only actual texels on the right and bottom edges of an atlas.
   Transparent texels with nonzero RGB still affect bilinear filtering. */
static bool blank_tile(const u8 *pixels, UINT width, UINT height, UINT x, UINT y) {
    static const u8 zero[TILE_SIDE * 4] = { 0 };
    UINT bytes = ZA_MIN(width - x, TILE_SIDE) * 4;
    UINT rows = ZA_MIN(height - y, TILE_SIDE);
    for (UINT i = 0; i < rows; ++i) {
        size_t offset = ((size_t)(y + i) * width + x) * 4;
        if (memcmp(pixels + offset, zero, bytes)) return false;
    }
    return true;
}

/* Tier 2 defines zero reads and discarded writes for NULL tiles. All lower
   mips (including the packed tail) stay physically backed and are generated
   with the normal sRGB filtering pass. Returning false selects a committed
   texture, with exactly the same data and sampling contract. */
bool za_sparse_material(za_gpu12 *g, za_gpu_tex *tex, const D3D12_RESOURCE_DESC *desc, const u8 *pixels) {
    enum { MAX_TILES = 256 };
    UINT width = (UINT)desc->Width, height = desc->Height;
    if (!g->sparse || width < TILE_SIDE || height < TILE_SIDE ||
        (desc->Format != ZA_LDR && desc->Format != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)) return false;
    UINT nx = 1 + (width - 1) / TILE_SIDE, ny = 1 + (height - 1) / TILE_SIDE;
    if (nx > MAX_TILES / ny || nx * ny < 4) return false;
    D3D12_TILE_RANGE_FLAGS flags[MAX_TILES + 1];
    UINT offsets[MAX_TILES + 1], counts[MAX_TILES + 1];
    UINT skipped = 0, ranges = 0;
    for (UINT i = 0; i < nx * ny; ++i) {
        bool blank = blank_tile(pixels, width, height, i % nx * TILE_SIDE, i / nx * TILE_SIDE);
        D3D12_TILE_RANGE_FLAGS flag = blank ? D3D12_TILE_RANGE_FLAG_NULL : D3D12_TILE_RANGE_FLAG_NONE;
        if (!ranges || flags[ranges - 1] != flag) {
            flags[ranges] = flag;
            offsets[ranges] = blank ? 0 : i - skipped;
            counts[ranges++] = 0;
        }
        ++counts[ranges - 1];
        skipped += blank;
    }
    if (skipped < 4) return false;
    D3D12_RESOURCE_DESC tiled = *desc;
    tiled.Layout = D3D12_TEXTURE_LAYOUT_64KB_UNDEFINED_SWIZZLE;
    ID3D12Resource *texture = NULL;
    bool renderable = (desc->Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) != 0;
    D3D12_RESOURCE_STATES state = renderable ? D3D12_RESOURCE_STATE_RENDER_TARGET : D3D12_RESOURCE_STATE_COPY_DEST;
    if (FAILED(ID3D12Device_CreateReservedResource(g->dev, &tiled, state, NULL,
               &IID_ID3D12Resource, (void **)&texture))) return false;

    UINT total = 0, layouts = 1;
    D3D12_TILE_SHAPE shape = { 0 };
    D3D12_SUBRESOURCE_TILING base = { 0 };
    ID3D12Device_GetResourceTiling(g->dev, texture, &total, NULL, &shape, &layouts, 0, &base);
    if (!layouts || shape.WidthInTexels != TILE_SIDE || shape.HeightInTexels != TILE_SIDE ||
        base.WidthInTiles != nx || base.HeightInTiles != ny || base.StartTileIndexInOverallResource ||
        total < nx * ny || total <= skipped) {
        ZA_RELEASE(texture);
        return false;
    }
    if (total > nx * ny) {
        flags[ranges] = D3D12_TILE_RANGE_FLAG_NONE;
        offsets[ranges] = nx * ny - skipped;
        counts[ranges++] = total - nx * ny;
    }
    D3D12_HEAP_DESC heap = { 0 };
    heap.SizeInBytes = (u64)(total - skipped) * D3D12_TILED_RESOURCE_TILE_SIZE_IN_BYTES;
    heap.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.Properties.CreationNodeMask = heap.Properties.VisibleNodeMask = 1;
    heap.Flags = renderable ? D3D12_HEAP_FLAG_ALLOW_ONLY_RT_DS_TEXTURES :
                              D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
    if (FAILED(ID3D12Device_CreateHeap(g->dev, &heap, &IID_ID3D12Heap, (void **)&tex->backing))) {
        ZA_RELEASE(texture);
        return false;
    }
    ID3D12CommandQueue_UpdateTileMappings(g->queue, texture, 1, NULL, NULL, tex->backing,
                                          ranges, flags, offsets, counts, D3D12_TILE_MAPPING_FLAG_NONE);
    if (renderable) {
        ID3D12GraphicsCommandList_DiscardResource(g->cmd, texture, NULL);
        za_transition(g, texture, state, D3D12_RESOURCE_STATE_COPY_DEST);
    }
    tex->texture = texture;
    tex->blank_tiles = skipped;
    return true;
}
