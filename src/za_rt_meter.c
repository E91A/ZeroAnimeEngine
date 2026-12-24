#include "za_rt_meter.h"

#define MAX_SAMPLES 128u

void za_rt_meter_destroy(za_rt_meter *m) {
    ZA_RELEASE(m->heap);
    ZA_RELEASE(m->readback);
    *m = (za_rt_meter){ 0 };
}

bool za_rt_meter_create(za_gpu12 *g, za_rt_meter *m, u32 frames, bool full) {
    if (!frames || m->heap) return false;
    m->full = full;
    m->stride = full ? GPU_STAMPS : 2;
    D3D12_QUERY_HEAP_DESC d = { 0 };
    d.Count = m->stride * MAX_SAMPLES;
    d.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    if (!ZA_DX(ID3D12CommandQueue_GetTimestampFrequency(g->queue, &m->frequency)) || !m->frequency ||
        !ZA_DX(ID3D12Device_CreateQueryHeap(g->dev, &d, &IID_ID3D12QueryHeap, (void **)&m->heap)) ||
        !za_buffer(g, &m->readback, d.Count * sizeof(u64), D3D12_HEAP_TYPE_READBACK,
                   D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE)) {
        za_rt_meter_destroy(m);
        return false;
    }
    m->interval = 1u + (frames - 1) / MAX_SAMPLES;
    return true;
}

void za_rt_meter_begin(za_rt_meter *m) {
    m->sampling = m->heap && (m->frame++ % m->interval) == 0 && m->count < MAX_SAMPLES;
    m->next = 0;
}

void za_rt_meter_mark(za_gpu12 *g, za_rt_meter *m, za_stamp stamp) {
    if (!m->sampling) return;
    UINT point = (UINT)stamp;
    if (!m->full) {
        if (stamp != GPU_TRACE_SETUP && stamp != GPU_INDIRECT_RAYS) return;
        point = stamp == GPU_TRACE_SETUP ? 0u : 1u;
    }
    UINT first = m->count * m->stride;
    /* Never resolve unwritten queries, including the RT-off path. */
    while (m->next <= point) {
        ID3D12GraphicsCommandList_EndQuery(g->cmd, m->heap, D3D12_QUERY_TYPE_TIMESTAMP, first + m->next++);
    }
    if (m->next != m->stride) return;
    ID3D12GraphicsCommandList_ResolveQueryData(g->cmd, m->heap, D3D12_QUERY_TYPE_TIMESTAMP,
                                              first, m->stride, m->readback, first * sizeof(u64));
    m->sampling = false;
    ++m->count;
}

/* The caller waits only at the two benchmark boundaries. */
void za_rt_meter_report(za_rt_meter *m, bool active, bool native) {
    if (!m->count) return;
    D3D12_RANGE read = { 0, m->stride * m->count * sizeof(u64) }, empty = { 0, 0 };
    u64 *ticks = NULL;
    if (!ZA_DX(ID3D12Resource_Map(m->readback, 0, &read, (void **)&ticks))) return;
    u64 sums[GPU_STAMPS] = { 0 };
    for (UINT i = 0; i < m->count; ++i) {
        const u64 *sample = ticks + i * m->stride;
        for (UINT j = 1; j < m->stride; ++j) sums[j] += sample[j] - sample[j - 1];
    }
    ID3D12Resource_Unmap(m->readback, 0, &empty);
    f64 scale = 1000.0 / (f64)m->frequency / m->count;
    if (active) {
        f64 ms = (m->full ? sums[GPU_SHADOW_RAYS] + sums[GPU_INDIRECT_RAYS] : sums[1]) * scale;
        za_log("[gpu] trace_stage=%.4fms samples=%u\n", ms, m->count);
        if (native) za_log("[gpu] dxr_dispatch=%.4fms samples=%u\n", ms, m->count);
    }
    if (m->full) {
        static const char *names[] = { "start", "shadow_map", "prepass", "trace_setup",
            "shadow_rays", "gi_reflections", "shadow_filter", "gi_filter", "sky", "world",
            "characters", "outlines", "petals", "bloom", "composite", "ui" };
        _Static_assert(ZA_ARRAY_LEN(names) == GPU_STAMPS, "GPU timestamp names");
        u64 total = 0;
        for (UINT j = 1; j < GPU_STAMPS; ++j) {
            total += sums[j];
            if (!active && j >= GPU_TRACE_SETUP && j <= GPU_INDIRECT_FILTER) continue;
            za_log("[pass] %s=%.5fms\n", names[j], sums[j] * scale);
        }
        za_log("[pass] total=%.5fms samples=%u\n", total * scale, m->count);
    }
}
