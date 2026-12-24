#ifndef ZA_GPU12_H
#define ZA_GPU12_H

#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include "za_platform.h"

#define ZA_RELEASE(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)
#define ZA_DX(call) za_dx_result((call), __FILE__, __LINE__)
#define ZA_ADDRESS(p) ID3D12Resource_GetGPUVirtualAddress(p)
#define ZA_HDR DXGI_FORMAT_R16G16B16A16_FLOAT
#define ZA_LDR DXGI_FORMAT_R8G8B8A8_UNORM
#define ZA_SRV_STATE (D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE)

enum { ZA_IN_FLIGHT = 3, ZA_BUFFERS = 2, ZA_MAX_VIEWS = 4096 };
/* Static ranges are reused only after all older frames have completed. */
enum {
    VIEW_NULL, VIEW_WHITE = VIEW_NULL + 3, VIEW_FONT, VIEW_SHADOW, VIEW_NORMAL, VIEW_DEPTH, VIEW_HDR,
    VIEW_BLOOM, VIEW_RAW = VIEW_BLOOM + 3, VIEW_FILTERED = VIEW_RAW + 3,
    VIEW_RAW_UAV = VIEW_FILTERED + 3, VIEW_FILTERED_UAV = VIEW_RAW_UAV + 3,
    VIEW_WORLD = VIEW_FILTERED_UAV + 3, VIEW_TRIANGLES, VIEW_SUN_CELLS, VIEW_NULL_HISTORY, VIEW_HISTORY, VIEW_MATERIALS
};
enum {
    ROOT_FRAME, ROOT_DRAW, ROOT_BONES, ROOT_CHARACTER,
    ROOT_TEXTURE, ROOT_SHADOW, ROOT_GUIDES, ROOT_HDR, ROOT_BLOOM, ROOT_RAYS, ROOT_WORLD,
    ROOT_OUTPUTS, ROOT_HISTORY, ROOT_GEOMETRY, ROOT_ATTRIBUTES, ROOT_COUNT
};
enum { ZA_DRAW_WORDS = 28 };

typedef struct za_heap {
    ID3D12DescriptorHeap *heap;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu;
    UINT stride;
} za_heap;

typedef struct za_upload_page za_upload_page;
typedef struct za_frame_slot {
    ID3D12CommandAllocator *allocator;
    za_upload_page *pages;
    u64 done;
} za_frame_slot;

typedef struct za_flip {
    HANDLE thread, start, done;
    u64 signal, ticks;
    u64 scheduled, started, signaled;
    UINT interval;
    HRESULT result, signal_result;
    bool pending, profile;
} za_flip;

typedef struct za_gpu12 {
    za_flip flip;
    ID3D12Device *dev;
    ID3D12CommandQueue *queue;
    ID3D12GraphicsCommandList *cmd;
    ID3D12Fence *fence;
    IDXGISwapChain3 *swap;
    ID3D12RootSignature *root;
    u64 root_key;
    UINT vendor_id, device_id;
    HANDLE event, frame_gate;
    UINT swap_flags;
    u64 display_ticks, peak_display;
    za_heap views, rtv, dsv;
    za_frame_slot slots[ZA_IN_FLIGHT];
    UINT index;
    u64 submitted;
    IDXGIAdapter3 *monitor;
    u64 upload_bytes, peak_upload_bytes, wait_ticks, present_ticks, flip_wait_ticks;
    u64 peak_slot_ticks, peak_present_ticks, peak_flip_ticks;
    UINT presented, timed_slots, slow_slot;
    u64 peak_dispatch, peak_resume, peak_signal;
    DXGI_FRAME_STATISTICS display_start;
    UINT refresh_hz;
    bool visible_profile, display_stats;
    bool profiling;
    bool recording, failed, warp, dxr, sparse, alias_rays;
    bool owns_window;
} za_gpu12;

typedef struct za_upload {
    ID3D12Resource *resource;
    u64 offset;
    D3D12_GPU_VIRTUAL_ADDRESS address;
    u8 *cpu;
} za_upload;

ZA_INLINE D3D12_CPU_DESCRIPTOR_HANDLE za_cpu(const za_heap *heap, UINT slot) {
    D3D12_CPU_DESCRIPTOR_HANDLE h = { heap->cpu.ptr + (SIZE_T)slot * heap->stride };
    return h;
}

ZA_INLINE D3D12_GPU_DESCRIPTOR_HANDLE za_view(const za_gpu12 *g, UINT slot) {
    D3D12_GPU_DESCRIPTOR_HANDLE h = { g->views.gpu.ptr + (u64)slot * g->views.stride };
    return h;
}

ZA_INLINE void za_bind_srv(za_gpu12 *g, UINT root, UINT slot) {
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(g->cmd, root, za_view(g, slot));
}

bool za_dx_result(HRESULT hr, const char *file, int line);
bool za_gpu_init(za_gpu12 *g, HWND window, UINT width, UINT height, const za_config *cfg);
void za_gpu_shutdown(za_gpu12 *g);
bool za_gpu_begin(za_gpu12 *g);
void za_gpu_wait_display(za_gpu12 *g);
bool za_gpu_finish_present(za_gpu12 *g);
bool za_gpu_submit(za_gpu12 *g, bool present, bool vsync);
bool za_gpu_idle(za_gpu12 *g);
void za_gpu_start_timing(za_gpu12 *g, bool profile);
void za_gpu_report(za_gpu12 *g, UINT frames);
bool za_finish_upload(za_gpu12 *g);
bool za_finish_stream(za_gpu12 *g);
bool za_upload_alloc(za_gpu12 *g, u64 size, UINT align, za_upload *out);
u64 za_constants(za_gpu12 *g, const void *data, size_t size);
bool za_buffer(za_gpu12 *g, ID3D12Resource **out, u64 bytes, D3D12_HEAP_TYPE type,
               D3D12_RESOURCE_STATES state, D3D12_RESOURCE_FLAGS flags);
bool za_static_buffer(za_gpu12 *g, ID3D12Resource **out, const void *src, size_t bytes);
void za_transition(za_gpu12 *g, ID3D12Resource *res, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to);
void za_structured_view(za_gpu12 *g, UINT slot, ID3D12Resource *resource, UINT count, UINT stride);

#endif
