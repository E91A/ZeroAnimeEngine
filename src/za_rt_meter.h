#ifndef ZA_RT_METER_H
#define ZA_RT_METER_H

#include "za_gpu12.h"

/* In full profiles each timestamp closes the stage named here. Adjacent
   passes share a boundary. Normal benchmarks use just the two trace stamps. */
typedef enum za_stamp {
    GPU_START, GPU_SHADOW_MAP, GPU_PREPASS, GPU_TRACE_SETUP,
    GPU_SHADOW_RAYS, GPU_INDIRECT_RAYS, GPU_SHADOW_FILTER, GPU_INDIRECT_FILTER,
    GPU_SKY, GPU_WORLD, GPU_CHARACTERS, GPU_OUTLINES, GPU_PETALS,
    GPU_BLOOM, GPU_COMPOSITE, GPU_UI, GPU_STAMPS
} za_stamp;

typedef struct za_rt_meter {
    ID3D12QueryHeap *heap;
    ID3D12Resource *readback;
    u64 frequency;
    UINT frame, interval, count, stride, next;
    bool sampling, full;
} za_rt_meter;

bool za_rt_meter_create(za_gpu12 *g, za_rt_meter *m, u32 frames, bool full);
void za_rt_meter_destroy(za_rt_meter *m);
void za_rt_meter_begin(za_rt_meter *m);
void za_rt_meter_mark(za_gpu12 *g, za_rt_meter *m, za_stamp stamp);
void za_rt_meter_report(za_rt_meter *m, bool active, bool native);

#endif
