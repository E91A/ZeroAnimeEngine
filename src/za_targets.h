#ifndef ZA_TARGETS_H
#define ZA_TARGETS_H

#include "za_gpu12.h"
#include "za_shadow_tiles.h"

typedef struct za_target {
    ID3D12Resource *tex;
    D3D12_RESOURCE_STATES state;
    D3D12_CPU_DESCRIPTOR_HANDLE view;
    UINT w, h, srv;
} za_target;

typedef struct za_frame_targets {
    ID3D12Heap *scratch, *lighting;
    u64 lighting_bytes;
    za_shadow_pages pages;
    za_target shadow;
    za_target back[ZA_BUFFERS], depth, normal, hdr, bloom[3];
} za_frame_targets;

typedef struct za_ray_targets {
    za_target raw[3], filtered[3];
    ID3D12Resource *history;
    u64 history_submission;
    UINT history_elements;
    bool primed, shared;
} za_ray_targets;

void za_target_release(za_target *t);
void za_target_state(za_gpu12 *g, za_target *t, D3D12_RESOURCE_STATES state);
typedef struct za_target_use {
    za_target *target;
    D3D12_RESOURCE_STATES state;
} za_target_use;

void za_use_targets(za_gpu12 *g, const za_target_use *uses, UINT count);
void za_ray_state(za_gpu12 *g, za_target planes[3], D3D12_RESOURCE_STATES state);
void za_activate_scratch(za_gpu12 *g, za_frame_targets *f, bool bloom);
bool za_frame_create(za_gpu12 *g, za_frame_targets *f, UINT w, UINT h);
void za_frame_release(za_frame_targets *f);
void za_alias_targets(za_gpu12 *g, za_target *targets, UINT count);
bool za_rays_create(za_gpu12 *g, za_ray_targets *rays, const za_frame_targets *frame, UINT divisor, bool reuse);
bool za_history_ready(za_gpu12 *g, za_ray_targets *rays, bool stable);
void za_rays_release(za_ray_targets *rays);
za_result za_target_read(za_gpu12 *g, za_target *back, u8 *dst, const char *path);

#endif
