#include "za_gpu12.h"
#include "za_shader_cache.h"
#include <stdlib.h>
#include <psapi.h>

#if defined(_DEBUG) || defined(ZA_VALIDATE_GPU)
#include <d3d12sdklayers.h>

/* Tests can create two renderers on one adapter. Enable the layer before the first device. */
static void enable_validation(void) {
    static bool attempted = false;
    if (attempted) return;
    attempted = true;
    ID3D12Debug *debug = NULL;
    if (SUCCEEDED(D3D12GetDebugInterface(&IID_ID3D12Debug, (void **)&debug))) {
        ID3D12Debug_EnableDebugLayer(debug);
        ZA_RELEASE(debug);
        za_log("[gfx] D3D12 validation enabled\n");
    } else {
        za_log("[gfx] D3D12 validation unavailable\n");
    }
}

static void check_validation(za_gpu12 *g) {
    ID3D12InfoQueue *q = NULL;
    if (!g->dev || FAILED(ID3D12Device_QueryInterface(g->dev, &IID_ID3D12InfoQueue, (void **)&q))) return;
    u64 count = ID3D12InfoQueue_GetNumStoredMessagesAllowedByRetrievalFilter(q);
    UINT logged = 0;
    for (u64 i = 0; i < count; ++i) {
        SIZE_T bytes = 0;
        if (FAILED(ID3D12InfoQueue_GetMessage(q, i, NULL, &bytes))) continue;
        D3D12_MESSAGE *msg = malloc(bytes);
        if (!msg) break;
        if (SUCCEEDED(ID3D12InfoQueue_GetMessage(q, i, msg, &bytes))) {
            if (msg->Severity <= D3D12_MESSAGE_SEVERITY_ERROR) g->failed = true;
            if (msg->Severity <= D3D12_MESSAGE_SEVERITY_WARNING && logged++ < 10)
                za_log("[validation] %d %s\n", (int)msg->ID, msg->pDescription);
        }
        free(msg);
    }
    ID3D12InfoQueue_ClearStoredMessages(q);
    ZA_RELEASE(q);
}
#endif

struct za_upload_page {
    ID3D12Resource *resource;
    za_upload_page *next;
    u8 *mapped;
    u64 size, used;
};

bool za_dx_result(HRESULT hr, const char *file, int line) {
    if (SUCCEEDED(hr)) return true;
    za_log("[gfx] %s(%d) D3D12 failed (%08lX)\n", file, line, (unsigned long)hr);
    return false;
}

static bool select_adapter(za_gpu12 *g, IDXGIFactory4 *factory, const za_config *cfg) {
    IDXGIFactory6 *pref = NULL;
    if (!cfg->system_gpu) IDXGIFactory4_QueryInterface(factory, &IID_IDXGIFactory6, (void **)&pref);
    for (UINT i = 0; ; ++i) {
        IDXGIAdapter1 *adapter = NULL;
        HRESULT hr = pref ? IDXGIFactory6_EnumAdapterByGpuPreference(pref, i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                                                       &IID_IDXGIAdapter1, (void **)&adapter)
                          : IDXGIFactory4_EnumAdapters1(factory, i, &adapter);
        if (FAILED(hr)) {
            if (FAILED(IDXGIFactory4_EnumWarpAdapter(factory, &IID_IDXGIAdapter1, (void **)&adapter))) break;
            g->warp = true;
        }
        DXGI_ADAPTER_DESC1 desc = { 0 };
        IDXGIAdapter1_GetDesc1(adapter, &desc);
        if (g->warp || !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            D3D12CreateDevice((IUnknown *)adapter, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&g->dev);
        }
        if (g->dev && cfg->profile) IDXGIAdapter1_QueryInterface(adapter, &IID_IDXGIAdapter3, (void **)&g->monitor);
        ZA_RELEASE(adapter);
        if (g->dev) {
            g->vendor_id = desc.VendorId;
            g->device_id = desc.DeviceId;
            za_log("[gfx] adapter: %ls\n", desc.Description);
            break;
        }
        if (g->warp) break;
    }
    ZA_RELEASE(pref);
    if (!g->dev) return false;
    D3D12_FEATURE_DATA_D3D12_OPTIONS caps = { 0 };
    g->sparse = !g->warp && SUCCEEDED(ID3D12Device_CheckFeatureSupport(g->dev, D3D12_FEATURE_D3D12_OPTIONS,
                                       &caps, sizeof(caps))) &&
                caps.TiledResourcesTier >= D3D12_TILED_RESOURCES_TIER_2;
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 options = { 0 };
    D3D12_FEATURE_DATA_SHADER_MODEL model = { D3D_SHADER_MODEL_6_5 };
    g->dxr = !g->warp &&
        SUCCEEDED(ID3D12Device_CheckFeatureSupport(g->dev, D3D12_FEATURE_D3D12_OPTIONS5, &options, sizeof(options))) &&
        options.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1 &&
        SUCCEEDED(ID3D12Device_CheckFeatureSupport(g->dev, D3D12_FEATURE_SHADER_MODEL, &model, sizeof(model))) &&
        model.HighestShaderModel >= D3D_SHADER_MODEL_6_5;
    g->alias_rays = g->dxr && cfg->rt_backend != ZA_RT_COMPUTE &&
                    caps.ResourceHeapTier >= D3D12_RESOURCE_HEAP_TIER_2;
    return true;
}

static bool presentation(za_gpu12 *g, IDXGIFactory4 *factory, HWND window, UINT width, UINT height,
                         bool paced) {
    DXGI_SWAP_CHAIN_DESC1 d = { 0 };
    d.Width = width;
    d.Height = height;
    d.Format = ZA_LDR;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = ZA_BUFFERS;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    IDXGISwapChain1 *swap = NULL;
    if (paced) d.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    HRESULT hr = IDXGIFactory4_CreateSwapChainForHwnd(factory, (IUnknown *)g->queue, window, &d, NULL, NULL, &swap);
    if (FAILED(hr) && d.Flags) {
        d.Flags = 0;
        hr = IDXGIFactory4_CreateSwapChainForHwnd(factory, (IUnknown *)g->queue, window, &d, NULL, NULL, &swap);
    }
    if (!ZA_DX(hr)) return false;
    g->swap_flags = d.Flags;
    g->owns_window = GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId();
    IDXGIFactory4_MakeWindowAssociation(factory, window, DXGI_MWA_NO_ALT_ENTER);
    bool ok = ZA_DX(IDXGISwapChain1_QueryInterface(swap, &IID_IDXGISwapChain3, (void **)&g->swap));
    ZA_RELEASE(swap);
    if (ok && g->swap_flags && SUCCEEDED(IDXGISwapChain3_SetMaximumFrameLatency(g->swap, 2)))
        g->frame_gate = IDXGISwapChain3_GetFrameLatencyWaitableObject(g->swap);
    return ok;
}

static bool create_heap(za_gpu12 *g, za_heap *heap, D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count) {
    D3D12_DESCRIPTOR_HEAP_DESC d = { 0 };
    d.Type = type;
    d.NumDescriptors = count;
    if (type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV) d.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (!ZA_DX(ID3D12Device_CreateDescriptorHeap(g->dev, &d, &IID_ID3D12DescriptorHeap, (void **)&heap->heap))) return false;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(heap->heap, &heap->cpu);
    if (d.Flags) ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(heap->heap, &heap->gpu);
    heap->stride = ID3D12Device_GetDescriptorHandleIncrementSize(g->dev, type);
    return true;
}

static bool create_root(za_gpu12 *g) {
    /* One binding layout across raster, generic compute and inline DXR. Per-draw
       data uses root constants so it costs no 256-byte upload allocation. */
    D3D12_ROOT_PARAMETER p[ROOT_COUNT] = { 0 };
    for (UINT i = 0; i < ROOT_TEXTURE; ++i) {
        p[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        p[i].Descriptor.ShaderRegister = i;
    }
    p[ROOT_DRAW].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    p[ROOT_DRAW].Constants = (D3D12_ROOT_CONSTANTS){ 1, 0, ZA_DRAW_WORDS };
    p[ROOT_ATTRIBUTES].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    p[ROOT_ATTRIBUTES].Descriptor.ShaderRegister = 12;
    p[ROOT_ATTRIBUTES].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    p[ROOT_GEOMETRY].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    p[ROOT_GEOMETRY].Constants = (D3D12_ROOT_CONSTANTS){ 4, 0, 1 };
    /* Bind adjacent views that always change together as a single table.
       In particular, t6..8 is the raw triplet for denoising and the filtered
       triplet (or three null SRVs) for shading. */
    const D3D12_DESCRIPTOR_RANGE ranges[] = {
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0 },  /* material / font */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0, 0 },  /* shadow map */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 2, 0, 0 },  /* normal and depth */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 4, 0, 0 },  /* HDR */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 5, 0, 0 },  /* bloom */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 6, 0, 0 },  /* shadow, GI and reflection */
        { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 9, 0, 0 },  /* BVH/TLAS, triangles and sun index */
        { D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 3, 0, 0, 0 },  /* ray outputs */
        { D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 3, 0, 0 }   /* history */
    };
    _Static_assert(ZA_ARRAY_LEN(ranges) == ROOT_GEOMETRY - ROOT_TEXTURE, "descriptor table layout");
    _Static_assert(VIEW_DEPTH == VIEW_NORMAL + 1 && VIEW_TRIANGLES == VIEW_WORLD + 1 &&
                   VIEW_SUN_CELLS == VIEW_WORLD + 2, "contiguous shader inputs");
    for (UINT i = ROOT_TEXTURE; i < ROOT_GEOMETRY; ++i) {
        p[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        p[i].DescriptorTable = (D3D12_ROOT_DESCRIPTOR_TABLE){ 1, &ranges[i - ROOT_TEXTURE] };
    }
    D3D12_STATIC_SAMPLER_DESC samplers[3] = { 0 };
    for (UINT i = 0; i < 3; ++i) {
        D3D12_STATIC_SAMPLER_DESC *s = &samplers[i];
        s->ShaderRegister = i;
        s->Filter = i == 0 ? D3D12_FILTER_ANISOTROPIC : i == 1 ? D3D12_FILTER_MIN_MAG_MIP_LINEAR :
                    D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        s->AddressU = s->AddressV = s->AddressW = i == 0 ? D3D12_TEXTURE_ADDRESS_MODE_WRAP :
            i == 1 ? D3D12_TEXTURE_ADDRESS_MODE_CLAMP : D3D12_TEXTURE_ADDRESS_MODE_BORDER;
        s->MaxAnisotropy = 4;
        s->MaxLOD = D3D12_FLOAT32_MAX;
        s->ComparisonFunc = i == 2 ? D3D12_COMPARISON_FUNC_LESS_EQUAL : D3D12_COMPARISON_FUNC_NEVER;
        s->BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    }
    D3D12_ROOT_SIGNATURE_DESC d = { ROOT_COUNT, p, 3, samplers, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
    ID3DBlob *code = NULL, *err = NULL;
    bool ok = ZA_DX(D3D12SerializeRootSignature(&d, D3D_ROOT_SIGNATURE_VERSION_1, &code, &err));
    if (err) za_log("[gfx] root signature: %s\n", (const char *)ID3D10Blob_GetBufferPointer(err));
    if (ok) ok = ZA_DX(ID3D12Device_CreateRootSignature(g->dev, 0, ID3D10Blob_GetBufferPointer(code),
                        ID3D10Blob_GetBufferSize(code), &IID_ID3D12RootSignature, (void **)&g->root));
    if (ok) g->root_key = za_cache_hash(ZA_CACHE_SEED, ID3D10Blob_GetBufferPointer(code), ID3D10Blob_GetBufferSize(code));
    ZA_RELEASE(code);
    ZA_RELEASE(err);
    return ok;
}

/* Only one flip may be pending. The game can prepare the next frame while
   DXGI is busy, but the next backbuffer lookup, submit or drain must join it.
   The queue signal always follows Present, including on the inline path. */
static void flip(za_gpu12 *g) {
    za_flip *job = &g->flip;
    u64 t = job->profile ? za_time_now() : 0;
    job->result = IDXGISwapChain3_Present(g->swap, job->interval, 0);
    if (job->profile) job->ticks = za_time_now() - t;
    job->signal_result = ID3D12CommandQueue_Signal(g->queue, g->fence, job->signal);
    if (job->profile) {
        job->started = t;
        job->signaled = za_time_now();
    }
}

static DWORD WINAPI present_thread(void *context) {
    za_gpu12 *g = context;
    za_flip *job = &g->flip;
    while (WaitForSingleObject(job->start, INFINITE) == WAIT_OBJECT_0 && job->signal) {
        flip(g);
        SetEvent(job->done);
    }
    return 0;
}

static void start_presenter(za_gpu12 *g) {
    za_flip *job = &g->flip;
    job->start = CreateEventW(NULL, FALSE, FALSE, NULL);
    job->done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (job->start && job->done)
        job->thread = CreateThread(NULL, 0, present_thread, g, 0, NULL);
    if (!job->thread) za_log("[gfx] using inline presentation\n");
}

static void stop_presenter(za_gpu12 *g) {
    za_flip *job = &g->flip;
    if (job->thread) {
        job->signal = 0;
        SetEvent(job->start);
        WaitForSingleObject(job->thread, INFINITE);
        CloseHandle(job->thread);
    }
    if (job->done) CloseHandle(job->done);
    if (job->start) CloseHandle(job->start);
}

/* Only a caller that owns the HWND needs to pump synchronous DXGI
   messages here. The normal window thread already handles those. */
static DWORD wait_on_window(const za_gpu12 *g, HANDLE event, DWORD timeout) {
    if (!g->owns_window) return WaitForSingleObject(event, timeout);
    DWORD wait = WaitForSingleObject(event, 0);
    if (wait != WAIT_TIMEOUT) return wait;
    ULONGLONG deadline = timeout == INFINITE ? 0 : GetTickCount64() + timeout;
    for (;;) {
        wait = MsgWaitForMultipleObjectsEx(1, &event, timeout, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE);
        if (wait != WAIT_OBJECT_0 + 1) return wait;
        MSG msg;
        PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        if (deadline) {
            ULONGLONG now = GetTickCount64();
            if (now >= deadline) return WAIT_TIMEOUT;
            timeout = (DWORD)(deadline - now);
        }
    }
}

void za_gpu_wait_display(za_gpu12 *g) {
    if (!g->frame_gate) return;
    u64 t = g->profiling ? za_time_now() : 0;
    /* Wait before input, including on the very first frame. If the driver
       stops making progress, retain ordinary blocking Present as fallback. */
    if (wait_on_window(g, g->frame_gate, 250) != WAIT_OBJECT_0) {
        za_log("[gfx] display wait unavailable, reverting to DXGI backpressure\n");
        CloseHandle(g->frame_gate);
        g->frame_gate = NULL;
    }
    if (g->profiling) {
        u64 elapsed = za_time_now() - t;
        g->display_ticks += elapsed;
        g->peak_display = ZA_MAX(g->peak_display, elapsed);
    }
}

bool za_gpu_finish_present(za_gpu12 *g) {
    za_flip *job = &g->flip;
    if (!job->pending) return !g->failed;
    if (job->thread) {
        u64 t = job->profile ? za_time_now() : 0;
        DWORD wait = wait_on_window(g, job->done, INFINITE);
        if (wait != WAIT_OBJECT_0) {
            /* Never reuse a job while the worker may still be writing it. */
            WaitForSingleObject(job->done, INFINITE);
            g->failed = true;
        }
        if (job->profile) {
            u64 resumed = za_time_now();
            u64 elapsed = resumed - t;
            u64 finish = ZA_MAX(t, job->signaled);
            if (resumed > finish) g->peak_resume = ZA_MAX(g->peak_resume, resumed - finish);
            g->flip_wait_ticks += elapsed;
            g->peak_flip_ticks = ZA_MAX(g->peak_flip_ticks,elapsed);
        }
    }
    job->pending = false;
    if (job->profile) {
        ++g->presented;
        g->peak_dispatch = ZA_MAX(g->peak_dispatch, job->started - job->scheduled);
        g->peak_signal = ZA_MAX(g->peak_signal, job->signaled - job->started - job->ticks);
        g->present_ticks += job->ticks;
        g->peak_present_ticks = ZA_MAX(g->peak_present_ticks,job->ticks);
    }
    if (!ZA_DX(job->result) || !ZA_DX(job->signal_result)) g->failed = true;
    return !g->failed;
}

bool za_gpu_init(za_gpu12 *g, HWND window, UINT width, UINT height, const za_config *cfg) {
#if defined(_DEBUG) || defined(ZA_VALIDATE_GPU)
    enable_validation();
#endif
    IDXGIFactory4 *factory = NULL;
    if (!ZA_DX(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&factory))) return false;
    D3D12_COMMAND_QUEUE_DESC d = { 0 };
    d.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    bool ok = select_adapter(g, factory, cfg) &&
        ZA_DX(ID3D12Device_CreateCommandQueue(g->dev, &d, &IID_ID3D12CommandQueue, (void **)&g->queue)) &&
        ((cfg->headless && !cfg->profile_swap) || !window ||
         presentation(g, factory, window, width, height, !cfg->headless && !cfg->mcp_port));
    ZA_RELEASE(factory);
    if (!ok) return false;
    g->event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!g->event || !ZA_DX(ID3D12Device_CreateFence(g->dev, 0, D3D12_FENCE_FLAG_NONE,
                                                    &IID_ID3D12Fence, (void **)&g->fence))) return false;
    for (UINT i = 0; i < ZA_IN_FLIGHT; ++i) {
        if (!ZA_DX(ID3D12Device_CreateCommandAllocator(g->dev, d.Type, &IID_ID3D12CommandAllocator,
                                                       (void **)&g->slots[i].allocator))) return false;
    }
    if (!ZA_DX(ID3D12Device_CreateCommandList(g->dev, 0, d.Type, g->slots[0].allocator, NULL,
                &IID_ID3D12GraphicsCommandList, (void **)&g->cmd)) ||
        !ZA_DX(ID3D12GraphicsCommandList_Close(g->cmd)) ||
        !create_heap(g, &g->views, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, ZA_MAX_VIEWS) ||
        !create_heap(g, &g->rtv, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 8) ||
        !create_heap(g, &g->dsv, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 2) || !create_root(g)) return false;
    D3D12_SHADER_RESOURCE_VIEW_DESC null_view = { 0 };
    null_view.Format = ZA_LDR;
    null_view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    null_view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    null_view.Texture2D.MipLevels = 1;
    for (UINT i = 0; i < 3; ++i)
        ID3D12Device_CreateShaderResourceView(g->dev, NULL, &null_view, za_cpu(&g->views, VIEW_NULL + i));
    if (g->swap) start_presenter(g);
    if (g->swap && cfg->profile_display) {
        DEVMODEW mode = { 0 };
        mode.dmSize = sizeof(mode);
        g->visible_profile = true;
        if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &mode)) g->refresh_hz = mode.dmDisplayFrequency;
        /* The first query can report a disjoint interval. Prime it before
           warmup and keep all statistics queries out of measured frames. */
        IDXGISwapChain3_GetFrameStatistics(g->swap, &g->display_start);
    }
    za_log("[gfx] D3D12 ready (%ux%u, DXR 1.1=%d, headless=%d)\n", width, height, g->dxr, !g->swap);
    return true;
}

static bool wait_for(za_gpu12 *g, u64 value) {
    if (!value) return true;
    u64 done = ID3D12Fence_GetCompletedValue(g->fence);
    if (done != UINT64_MAX && done >= value) return true;
    if (done != UINT64_MAX && ZA_DX(ID3D12Fence_SetEventOnCompletion(g->fence, value, g->event)) &&
        wait_on_window(g, g->event, 15000) == WAIT_OBJECT_0 &&
        ID3D12Fence_GetCompletedValue(g->fence) != UINT64_MAX)
        return true;
    za_log("[gfx] fence failed, device status %08lX\n", (unsigned long)ID3D12Device_GetDeviceRemovedReason(g->dev));
    g->failed = true;
    return false;
}

bool za_gpu_begin(za_gpu12 *g) {
    if (g->failed) return false;
    if (g->recording) return true;
    za_frame_slot *slot = &g->slots[g->index];
    u64 t = g->profiling ? za_time_now() : 0;
    if (!wait_for(g, slot->done)) return false;
    if (g->profiling) {
        u64 elapsed = za_time_now() - t;
        ++g->timed_slots;
        g->wait_ticks += elapsed;
        if (elapsed > g->peak_slot_ticks) {
            g->peak_slot_ticks = elapsed;
            g->slow_slot = g->timed_slots;
        }
    }
    if (!ZA_DX(ID3D12CommandAllocator_Reset(slot->allocator)) ||
        !ZA_DX(ID3D12GraphicsCommandList_Reset(g->cmd, slot->allocator, NULL))) {
        g->failed = true;
        return false;
    }
    for (za_upload_page *p = slot->pages; p; p = p->next) p->used = 0;
    ID3D12GraphicsCommandList_SetDescriptorHeaps(g->cmd, 1, &g->views.heap);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(g->cmd, g->root);
    ID3D12GraphicsCommandList_SetComputeRootSignature(g->cmd, g->root);
    g->recording = true;
    return true;
}

bool za_gpu_submit(za_gpu12 *g, bool present, bool vsync) {
    if (!za_gpu_finish_present(g)) return false;
    if (!g->recording) return true;
    g->recording = false;
    if (!ZA_DX(ID3D12GraphicsCommandList_Close(g->cmd))) g->failed = true;
    if (g->failed) return false;
    ID3D12CommandList *list = (ID3D12CommandList *)g->cmd;
    ID3D12CommandQueue_ExecuteCommandLists(g->queue, 1, &list);
    u64 signal = g->submitted + 1;
    za_flip *job = &g->flip;
    if (present && g->swap) {
        job->profile = g->profiling;
        job->interval = vsync ? 1u : 0u;
        job->signal = signal;
        job->pending = true;
        if (job->profile) job->scheduled = za_time_now();
        if (job->thread) SetEvent(job->start);
        else flip(g);
    } else if (!ZA_DX(ID3D12CommandQueue_Signal(g->queue, g->fence, signal))) {
        g->failed = true;
        return false;
    }
    g->slots[g->index].done = g->submitted = signal;
    g->index = (g->index + 1) % ZA_IN_FLIGHT;
    return !job->pending || job->thread || za_gpu_finish_present(g);
}

bool za_gpu_idle(za_gpu12 *g) {
    bool ok = za_gpu_submit(g, false, false);
    ok = wait_for(g, g->submitted) && ok;
#if defined(_DEBUG) || defined(ZA_VALIDATE_GPU)
    check_validation(g);
#endif
    return ok && !g->failed;
}

static void release_pages(za_gpu12 *g, za_frame_slot *slot) {
    while (slot->pages) {
        za_upload_page *p = slot->pages;
        slot->pages = p->next;
        g->upload_bytes -= p->size;
        ID3D12Resource_Unmap(p->resource, 0, NULL);
        ZA_RELEASE(p->resource);
        free(p);
    }
}

bool za_finish_upload(za_gpu12 *g) {
    za_frame_slot *slot = &g->slots[g->index];
    if (!za_gpu_idle(g)) return false;
    release_pages(g, slot);
    return true;
}

bool za_finish_stream(za_gpu12 *g) {
    if (!za_gpu_idle(g)) return false;
    for (UINT i = 0; i < ZA_IN_FLIGHT; ++i) release_pages(g, &g->slots[i]);
    return true;
}

void za_gpu_shutdown(za_gpu12 *g) {
    za_gpu_idle(g);
    stop_presenter(g);
    for (UINT i = 0; i < ZA_IN_FLIGHT; ++i) {
        release_pages(g, &g->slots[i]);
        ZA_RELEASE(g->slots[i].allocator);
    }
    ZA_RELEASE(g->cmd);
    ZA_RELEASE(g->root);
    ZA_RELEASE(g->rtv.heap);
    ZA_RELEASE(g->dsv.heap);
    ZA_RELEASE(g->views.heap);
    if (g->frame_gate) CloseHandle(g->frame_gate);
    ZA_RELEASE(g->swap);
    ZA_RELEASE(g->fence);
    ZA_RELEASE(g->queue);
    ZA_RELEASE(g->dev);
    ZA_RELEASE(g->monitor);
    if (g->event) CloseHandle(g->event);
    *g = (za_gpu12){ 0 };
}

bool za_buffer(za_gpu12 *g, ID3D12Resource **out, u64 bytes, D3D12_HEAP_TYPE type,
               D3D12_RESOURCE_STATES state, D3D12_RESOURCE_FLAGS flags) {
    D3D12_HEAP_PROPERTIES heap = { 0 };
    heap.Type = type;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC d = { 0 };
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = bytes;
    d.Height = 1;
    d.DepthOrArraySize = d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    d.Flags = flags;
    return ZA_DX(ID3D12Device_CreateCommittedResource(g->dev, &heap, D3D12_HEAP_FLAG_NONE,
                  &d, state, NULL, &IID_ID3D12Resource, (void **)out));
}

bool za_upload_alloc(za_gpu12 *g, u64 size, UINT align, za_upload *out) {
    za_frame_slot *slot = &g->slots[g->index];
    if (!g->recording || !size) return false;
    za_upload_page *p = slot->pages;
    u64 offset = 0;
    while (p) {
        offset = ZA_ALIGN_UP(p->used, (u64)align);
        if (offset <= p->size && size <= p->size - offset) break;
        p = p->next;
    }
    if (!p) {
        p = calloc(1, sizeof(*p));
        if (!p) return false;
        p->size = ZA_ALIGN_UP(size, 65536ull);
        D3D12_RANGE empty = { 0, 0 };
        if (!za_buffer(g, &p->resource, p->size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ,
                       D3D12_RESOURCE_FLAG_NONE) ||
            !ZA_DX(ID3D12Resource_Map(p->resource, 0, &empty, (void **)&p->mapped))) {
            ZA_RELEASE(p->resource);
            free(p);
            return false;
        }
        g->upload_bytes += p->size;
        g->peak_upload_bytes = ZA_MAX(g->peak_upload_bytes, g->upload_bytes);
        p->next = slot->pages;
        slot->pages = p;
        offset = 0;
    }
    p->used = offset + size;
    *out = (za_upload){ p->resource, offset, ZA_ADDRESS(p->resource) + offset, p->mapped + offset };
    return true;
}

u64 za_constants(za_gpu12 *g, const void *data, size_t size) {
    za_upload slice;
    if (!za_upload_alloc(g, size, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, &slice)) {
        g->failed = true;
        return 0;
    }
    memcpy(slice.cpu, data, size);
    return slice.address;
}

void za_transition(za_gpu12 *g, ID3D12Resource *res, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
    if (from == to) return;
    D3D12_RESOURCE_BARRIER b = { 0 };
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &b);
}

bool za_static_buffer(za_gpu12 *g, ID3D12Resource **out, const void *src, size_t bytes) {
    za_upload slice;
    if (!za_upload_alloc(g, bytes, 16, &slice) ||
        !za_buffer(g, out, bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_FLAG_NONE))
        return false;
    memcpy(slice.cpu, src, bytes);
    ID3D12GraphicsCommandList_CopyBufferRegion(g->cmd, *out, 0, slice.resource, slice.offset, bytes);
    /* Buffers decay to COMMON after this upload submission. The first draw
       or compute pass promotes them to the read state it needs. */
    return true;
}

void za_structured_view(za_gpu12 *g, UINT slot, ID3D12Resource *resource, UINT count, UINT stride) {
    D3D12_SHADER_RESOURCE_VIEW_DESC d = { 0 };
    d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    d.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    d.Buffer.NumElements = count;
    d.Buffer.StructureByteStride = stride;
    ID3D12Device_CreateShaderResourceView(g->dev, resource, &d, za_cpu(&g->views, slot));
}

void za_gpu_start_timing(za_gpu12 *g, bool profile) {
    g->profiling = profile;
    if (profile && g->visible_profile)
        g->display_stats = SUCCEEDED(IDXGISwapChain3_GetFrameStatistics(g->swap, &g->display_start));
}

void za_gpu_report(za_gpu12 *g, UINT frames) {
    if (!frames) return;
    za_log("[cpu] slot_wait=%.5fms present=%.5fms swap=%d flip_wait=%.5fms async_flip=%d presents=%u\n",
           za_time_diff_ms(0, g->wait_ticks) / frames, za_time_diff_ms(0, g->present_ticks) / frames, !!g->swap,
           za_time_diff_ms(0, g->flip_wait_ticks) / frames, !!g->flip.thread, g->presented);
    za_log("[cpu] slot_peak=%.4fms slot_peak_frame=%u present_peak=%.4fms flip_peak=%.4fms\n",
           za_time_diff_ms(0,g->peak_slot_ticks),g->slow_slot,za_time_diff_ms(0,g->peak_present_ticks),
           za_time_diff_ms(0,g->peak_flip_ticks));
    za_log("[cpu] dispatch_peak=%.4fms signal_peak=%.4fms resume_peak=%.4fms\n",
           za_time_diff_ms(0, g->peak_dispatch), za_time_diff_ms(0, g->peak_signal),
           za_time_diff_ms(0, g->peak_resume));
    za_log("[cpu] paced=%d display_wait=%.5fms display_peak=%.4fms\n",
           !!g->frame_gate, za_time_diff_ms(0, g->display_ticks) / frames, za_time_diff_ms(0, g->peak_display));
    if (g->visible_profile) {
        DXGI_FRAME_STATISTICS end = { 0 };
        bool valid = g->display_stats && SUCCEEDED(IDXGISwapChain3_GetFrameStatistics(g->swap, &end)) &&
                     end.PresentCount > g->display_start.PresentCount &&
                     end.PresentRefreshCount > g->display_start.PresentRefreshCount;
        za_log("[display] visible=1 interval=%u refresh_hz=%u stats=%d flips=%u refreshes=%u\n",
               g->flip.interval, g->refresh_hz, valid,
               valid ? end.PresentCount - g->display_start.PresentCount : 0,
               valid ? end.PresentRefreshCount - g->display_start.PresentRefreshCount : 0);
    }
    PROCESS_MEMORY_COUNTERS_EX pm = { 0 };
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pm, sizeof(pm)))
        za_log("[memory] peak_ws_kib=%llu private_kib=%llu upload_kib=%llu peak_upload_kib=%llu\n",
               (u64)pm.PeakWorkingSetSize / 1024, (u64)pm.PrivateUsage / 1024,
               g->upload_bytes / 1024, g->peak_upload_bytes / 1024);
    if (!g->monitor) return;
    DXGI_QUERY_VIDEO_MEMORY_INFO info;
    for (UINT i = 0; i < 2; ++i) {
        if (SUCCEEDED(IDXGIAdapter3_QueryVideoMemoryInfo(g->monitor, 0, (DXGI_MEMORY_SEGMENT_GROUP)i, &info)))
            za_log("[memory] %s_kib=%llu\n", i ? "nonlocal" : "local", info.CurrentUsage / 1024);
    }
}
