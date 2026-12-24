#ifndef ZA_SHADOW_TILES_H
#define ZA_SHADOW_TILES_H

#include "za_gpu12.h"

enum { ZA_SHADOW_SIZE = 2048, ZA_SHADOW_TILES = 16 * 16, ZA_SHADOW_POOL = 64 };

typedef struct za_shadow_pages {
    u16 mapped[16];
    UINT capacity, updates, peak;
    ID3D12Heap *overflow;
    u64 retire;
    bool full;
} za_shadow_pages;

void za_shadow_coverage(const u32 rows[32], u16 tiles[16]);
bool za_shadow_check_layout(za_gpu12 *g, ID3D12Resource *shadow);
bool za_shadow_map(za_gpu12 *g, za_shadow_pages *pages, ID3D12Resource *shadow, ID3D12Heap *heap,
                   const u32 *rows);

#endif
