#include "za_targets.h"
#include "za_png.h"

void za_target_release(za_target *t) {
    ZA_RELEASE(t->tex);
    *t = (za_target){ 0 };
}

void za_target_state(za_gpu12 *g, za_target *t, D3D12_RESOURCE_STATES state) {
    za_transition(g, t->tex, t->state, state);
    t->state = state;
}

/* Group transitions at one producer/consumer boundary. A single pass may
   read several targets while acquiring another as its output. */
void za_use_targets(za_gpu12 *g, const za_target_use *uses, UINT count) {
    D3D12_RESOURCE_BARRIER barriers[4] = { 0 };
    UINT queued = 0;
    for (UINT i = 0; i < count; ++i) {
        za_target *t = uses[i].target;
        if (t->state == uses[i].state) continue;
        D3D12_RESOURCE_BARRIER *b = barriers + queued++;
        b->Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b->Transition.pResource = t->tex;
        b->Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b->Transition.StateBefore = t->state;
        b->Transition.StateAfter = t->state = uses[i].state;
        if (queued == ZA_ARRAY_LEN(barriers)) {
            ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, queued, barriers);
            queued = 0;
        }
    }
    if (queued) ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, queued, barriers);
}

void za_ray_state(za_gpu12 *g, za_target planes[3], D3D12_RESOURCE_STATES state) {
    const za_target_use uses[] = { { planes, state }, { planes + 1, state }, { planes + 2, state } };
    za_use_targets(g, uses, ZA_ARRAY_LEN(uses));
}

static D3D12_RESOURCE_DESC texture_desc(UINT w, UINT h, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags) {
    D3D12_RESOURCE_DESC d = { 0 };
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = w;
    d.Height = h;
    d.DepthOrArraySize = d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Format = (flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) ? DXGI_FORMAT_R32_TYPELESS : format;
    d.Flags = flags;
    return d;
}

static bool make_target(za_gpu12 *g, za_target *t, UINT w, UINT h, DXGI_FORMAT format,
                   D3D12_RESOURCE_FLAGS flags, UINT srv, UINT slot, ID3D12Heap *placed, UINT64 offset,
                   bool reserved) {
    bool depth = flags == D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    bool uav = flags == D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    t->w = w;
    t->h = h;
    t->srv = srv;
    t->state = depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE :
               uav ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_DESC d = texture_desc(w, h, format, flags);
    D3D12_HEAP_PROPERTIES heap = { 0 };
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    D3D12_CLEAR_VALUE clear = { 0 };
    clear.Format = depth ? DXGI_FORMAT_D32_FLOAT : format;
    if (depth) clear.DepthStencil.Depth = 1;
    if (srv == VIEW_NORMAL) {
        clear.Color[0] = clear.Color[1] = 0.5f;
        clear.Color[2] = 1;
    }
    if (srv == VIEW_HDR) clear.Color[3] = 1;
    const D3D12_CLEAR_VALUE *optimized = depth || srv == VIEW_NORMAL || srv == VIEW_HDR ? &clear : NULL;
    if (reserved) {
        d.Layout = D3D12_TEXTURE_LAYOUT_64KB_UNDEFINED_SWIZZLE;
        if (FAILED(ID3D12Device_CreateReservedResource(g->dev, &d, t->state, optimized,
                                                        &IID_ID3D12Resource, (void **)&t->tex)) ||
            !za_shadow_check_layout(g, t->tex)) return false;
    } else if (placed) {
        if (FAILED(ID3D12Device_CreatePlacedResource(g->dev, placed, offset, &d, t->state, optimized,
                                                     &IID_ID3D12Resource, (void **)&t->tex))) return false;
    } else if (!ZA_DX(ID3D12Device_CreateCommittedResource(g->dev, &heap, D3D12_HEAP_FLAG_NONE, &d, t->state,
                                                            optimized, &IID_ID3D12Resource, (void **)&t->tex))) return false;
    if (srv != VIEW_NULL) {
        D3D12_SHADER_RESOURCE_VIEW_DESC s = { 0 };
        s.Format = format;
        s.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        s.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        s.Texture2D.MipLevels = 1;
        ID3D12Device_CreateShaderResourceView(g->dev, t->tex, &s, za_cpu(&g->views, srv));
    }
    if (depth) {
        D3D12_DEPTH_STENCIL_VIEW_DESC v = { 0 };
        v.Format = DXGI_FORMAT_D32_FLOAT;
        v.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        t->view = za_cpu(&g->dsv, slot);
        ID3D12Device_CreateDepthStencilView(g->dev, t->tex, &v, t->view);
    } else if (uav) {
        ID3D12Device_CreateUnorderedAccessView(g->dev, t->tex, NULL, NULL, za_cpu(&g->views, slot));
    } else {
        t->view = za_cpu(&g->rtv, slot);
        ID3D12Device_CreateRenderTargetView(g->dev, t->tex, NULL, t->view);
    }
    return true;
}

static bool target(za_gpu12 *g, za_target *t, UINT w, UINT h, DXGI_FORMAT format,
                   D3D12_RESOURCE_FLAGS flags, UINT srv, UINT slot) {
    return make_target(g, t, w, h, format, flags, srv, slot, NULL, 0, false);
}

/* The shadow map has no readers after the world is drawn. Place the
   three bloom levels next to one another over that same allocation. Both
   uses are RT/DS textures, including on resource heap tier 1 devices. */
static bool scratch_targets(za_gpu12 *g, za_frame_targets *f, UINT w, UINT h, bool share, bool sparse) {
    const D3D12_RESOURCE_FLAGS color = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    const D3D12_RESOURCE_FLAGS depth = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    const UINT side = ZA_SHADOW_SIZE;
    UINT64 offsets[3] = { 0 };
    if (share) {
        D3D12_RESOURCE_DESC desc = texture_desc(side, side, DXGI_FORMAT_R32_FLOAT, depth);
        D3D12_RESOURCE_ALLOCATION_INFO info;
        ID3D12Device_GetResourceAllocationInfo(g->dev, &info, 0, 1, &desc);
        if (!info.SizeInBytes || info.SizeInBytes == UINT64_MAX) return false;
        D3D12_HEAP_DESC heap = { 0 };
        heap.SizeInBytes = info.SizeInBytes;
        heap.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.Properties.CreationNodeMask = heap.Properties.VisibleNodeMask = 1;
        heap.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_RT_DS_TEXTURES;
        UINT64 end = 0;
        for (UINT i = 0; i < ZA_ARRAY_LEN(f->bloom); ++i) {
            desc = texture_desc(ZA_MAX(1u, w >> (i + 1)), ZA_MAX(1u, h >> (i + 1)), ZA_HDR, color);
            ID3D12Device_GetResourceAllocationInfo(g->dev, &info, 0, 1, &desc);
            if (!info.Alignment || !info.SizeInBytes || info.SizeInBytes == UINT64_MAX) return false;
            offsets[i] = ZA_ALIGN_UP(end, info.Alignment);
            end = offsets[i] + info.SizeInBytes;
        }
        if (sparse) {
            const u64 tile = D3D12_TILED_RESOURCE_TILE_SIZE_IN_BYTES;
            UINT capacity = (UINT)(ZA_ALIGN_UP(end, tile) / tile);
            if (capacity >= ZA_SHADOW_TILES) return false;
            f->pages.capacity = ZA_MAX(ZA_SHADOW_POOL, capacity);
            heap.SizeInBytes = f->pages.capacity * tile;
        } else {
            heap.SizeInBytes = ZA_MAX(heap.SizeInBytes, end);
        }
        if (FAILED(ID3D12Device_CreateHeap(g->dev, &heap, &IID_ID3D12Heap, (void **)&f->scratch))) return false;
    }
    if (!make_target(g, &f->shadow, side, side, DXGI_FORMAT_R32_FLOAT, depth,
                     VIEW_SHADOW, 0, f->scratch, 0, sparse)) return false;
    for (UINT i = 0; i < ZA_ARRAY_LEN(f->bloom); ++i) {
        w = ZA_MAX(1u, w / 2);
        h = ZA_MAX(1u, h / 2);
        if (!make_target(g, f->bloom + i, w, h, ZA_HDR, color, VIEW_BLOOM + i,
                         4 + i, f->scratch, offsets[i], false)) return false;
    }
    return true;
}

static void scratch_release(za_frame_targets *f) {
    za_target_release(&f->shadow);
    for (UINT i = 0; i < ZA_ARRAY_LEN(f->bloom); ++i) za_target_release(f->bloom + i);
    ZA_RELEASE(f->scratch);
    ZA_RELEASE(f->pages.overflow);
    f->pages = (za_shadow_pages){ 0 };
}

void za_activate_scratch(za_gpu12 *g, za_frame_targets *f, bool bloom) {
    if (!f->scratch) return;
    za_target *targets = bloom ? f->bloom : &f->shadow;
    UINT count = bloom ? ZA_ARRAY_LEN(f->bloom) : 1;
    za_alias_targets(g, targets, count);
    /* Depth is cleared on bind. Initialize each aliased color target before
       its first full overwrite, keeping all three live for the upsample. */
    if (bloom) {
        za_target_use uses[3];
        for (UINT i = 0; i < count; ++i)
            uses[i] = (za_target_use){ targets + i, D3D12_RESOURCE_STATE_RENDER_TARGET };
        za_use_targets(g, uses, count);
        for (UINT i = 0; i < count; ++i)
            ID3D12GraphicsCommandList_DiscardResource(g->cmd, targets[i].tex, NULL);
    }
}

void za_alias_targets(za_gpu12 *g, za_target *targets, UINT count) {
    D3D12_RESOURCE_BARRIER barriers[3] = { 0 };
    for (UINT i = 0; i < count; ++i) {
        barriers[i].Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
        barriers[i].Aliasing.pResourceAfter = targets[i].tex;
    }
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, count, barriers);
}

/* DXR has no inter-frame raw ray history. The HDR color pass begins
   after denoising and clears every pixel, so these lifetimes are disjoint.
   Keep the ordinary allocation if the device cannot mix UAVs and RTVs. */
static bool lighting_target(za_gpu12 *g, za_frame_targets *f, UINT w, UINT h) {
    const D3D12_RESOURCE_FLAGS color = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (g->alias_rays) {
        D3D12_RESOURCE_DESC d = texture_desc(w, h, ZA_HDR, color);
        D3D12_RESOURCE_ALLOCATION_INFO info;
        ID3D12Device_GetResourceAllocationInfo(g->dev, &info, 0, 1, &d);
        D3D12_HEAP_DESC heap = { 0 };
        heap.SizeInBytes = info.SizeInBytes;
        heap.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.Properties.CreationNodeMask = heap.Properties.VisibleNodeMask = 1;
        if (info.SizeInBytes && info.SizeInBytes != UINT64_MAX &&
            SUCCEEDED(ID3D12Device_CreateHeap(g->dev, &heap, &IID_ID3D12Heap, (void **)&f->lighting))) {
            if (make_target(g, &f->hdr, w, h, ZA_HDR, color, VIEW_HDR, 3, f->lighting, 0, false)) {
                f->lighting_bytes = info.SizeInBytes;
                return true;
            }
            ZA_RELEASE(f->lighting);
        }
    }
    return target(g, &f->hdr, w, h, ZA_HDR, color, VIEW_HDR, 3);
}

bool za_frame_create(za_gpu12 *g, za_frame_targets *f, UINT w, UINT h) {
    const D3D12_RESOURCE_FLAGS color = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (g->swap) {
        for (UINT i = 0; i < ZA_BUFFERS; ++i) {
            za_target *back = &f->back[i];
            if (!ZA_DX(IDXGISwapChain3_GetBuffer(g->swap, i, &IID_ID3D12Resource, (void **)&back->tex))) goto fail;
            back->w = w;
            back->h = h;
            back->state = D3D12_RESOURCE_STATE_PRESENT;
            back->view = za_cpu(&g->rtv, i);
            ID3D12Device_CreateRenderTargetView(g->dev, back->tex, NULL, back->view);
        }
    } else if (!target(g, f->back, w, h, ZA_LDR, color, VIEW_NULL, 0)) goto fail;
    if (!target(g, &f->depth, w, h, DXGI_FORMAT_R32_FLOAT, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, VIEW_DEPTH, 1) ||
        !target(g, &f->normal, w, h, ZA_HDR, color, VIEW_NORMAL, 2) ||
        !lighting_target(g, f, w, h)) goto fail;
    if (g->sparse) {
        if (scratch_targets(g, f, w, h, true, true)) return true;
        scratch_release(f);
    }
    if (!scratch_targets(g, f, w, h, true, false)) {
        scratch_release(f);
        if (!scratch_targets(g, f, w, h, false, false)) goto fail;
    }
    return true;
fail:
    za_frame_release(f);
    return false;
}

void za_frame_release(za_frame_targets *f) {
    for (UINT i = 0; i < ZA_BUFFERS; ++i) za_target_release(f->back + i);
    za_target_release(&f->depth);
    za_target_release(&f->normal);
    za_target_release(&f->hdr);
    ZA_RELEASE(f->lighting);
    f->lighting_bytes = 0;
    scratch_release(f);
}

static bool raw_targets(za_gpu12 *g, za_ray_targets *rays, const za_frame_targets *frame, UINT w, UINT h) {
    const D3D12_RESOURCE_FLAGS uav = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    u64 end = 0;
    for (UINT i = 0; i < 3; ++i) {
        UINT scale = i ? 2 : 1;
        DXGI_FORMAT fmt = i ? ZA_HDR : DXGI_FORMAT_R16_FLOAT;
        u64 offset = 0;
        if (frame) {
            D3D12_RESOURCE_DESC d = texture_desc(w / scale, h / scale, fmt, uav);
            D3D12_RESOURCE_ALLOCATION_INFO info;
            ID3D12Device_GetResourceAllocationInfo(g->dev, &info, 0, 1, &d);
            if (!info.Alignment || !info.SizeInBytes) return false;
            offset = ZA_ALIGN_UP(end, info.Alignment);
            if (offset > frame->lighting_bytes || info.SizeInBytes > frame->lighting_bytes - offset) return false;
            end = offset + info.SizeInBytes;
        }
        if (!make_target(g, rays->raw + i, w / scale, h / scale, fmt, uav, VIEW_RAW + i, VIEW_RAW_UAV + i,
                         frame ? frame->lighting : NULL, offset, false)) return false;
    }
    if (frame) za_log("[gfx] transient ray targets share %llu KiB with HDR\n", end / 1024);
    rays->shared = frame != NULL;
    return true;
}

bool za_rays_create(za_gpu12 *g, za_ray_targets *rays, const za_frame_targets *frame, UINT divisor, bool reuse) {
    const D3D12_RESOURCE_FLAGS uav = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    UINT w = ZA_MAX(2u, frame->hdr.w / divisor), h = ZA_MAX(2u, frame->hdr.h / divisor);
    if (!reuse && frame->lighting && !raw_targets(g, rays, frame, w, h)) za_rays_release(rays);
    if (!rays->shared && !raw_targets(g, rays, NULL, w, h)) {
        za_rays_release(rays);
        return false;
    }
    for (UINT i = 0; i < 3; ++i) {
        UINT scale = i ? 2 : 1;
        DXGI_FORMAT fmt = i ? ZA_HDR : DXGI_FORMAT_R16_FLOAT;
        if (!target(g, rays->filtered + i, w / scale, h / scale, fmt, uav, VIEW_FILTERED + i, VIEW_FILTERED_UAV + i)) {
            za_rays_release(rays);
            return false;
        }
    }
    /* Bind a separate null descriptor while moving. Older command lists may
       still be reading it when the real history is first allocated. */
    UINT elements = w * h + (w / 2) * (h / 2);
    rays->history_elements = reuse && (u64)elements * 12 <= 8ull * 1024 * 1024 ? elements : 0;
    D3D12_UNORDERED_ACCESS_VIEW_DESC view = { 0 };
    view.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    view.Buffer.NumElements = elements;
    view.Buffer.StructureByteStride = 12;
    ID3D12Device_CreateUnorderedAccessView(g->dev, NULL, NULL, &view, za_cpu(&g->views, VIEW_NULL_HISTORY));
    return true;
}

bool za_history_ready(za_gpu12 *g, za_ray_targets *rays, bool stable) {
    if (!rays->history_elements) return false;
    if (!stable) {
        /* Retain the cache for short camera adjustments. Retire it during
           sustained movement without stalling or recycling an in-flight UAV. */
        if (rays->history && g->submitted >= rays->history_submission + 120 &&
            ID3D12Fence_GetCompletedValue(g->fence) >= rays->history_submission) {
            ZA_RELEASE(rays->history);
        }
        return false;
    }
    if (!rays->history) {
        if (!za_buffer(g, &rays->history, (u64)rays->history_elements * 12, D3D12_HEAP_TYPE_DEFAULT,
                       D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)) {
            rays->history_elements = 0;
            return false;
        }
        D3D12_UNORDERED_ACCESS_VIEW_DESC view = { 0 };
        view.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
        view.Buffer.NumElements = rays->history_elements;
        view.Buffer.StructureByteStride = 12;
        ID3D12Device_CreateUnorderedAccessView(g->dev, rays->history, NULL, &view, za_cpu(&g->views, VIEW_HISTORY));
    }
    rays->history_submission = g->submitted + 1;
    return true;
}

void za_rays_release(za_ray_targets *rays) {
    ZA_RELEASE(rays->history);
    rays->history_elements = 0;
    rays->history_submission = 0;
    rays->primed = rays->shared = false;
    for (UINT i = 0; i < 3; ++i) {
        za_target_release(rays->raw + i);
        za_target_release(rays->filtered + i);
    }
}

za_result za_target_read(za_gpu12 *g, za_target *back, u8 *dst, const char *path) {
    if (!back || !back->tex || (!dst && !path)) return ZA_ERR_INVALID;
    UINT pitch = ZA_ALIGN_UP(back->w * 4u, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    ID3D12Resource *read = NULL;
    if (!za_gpu_begin(g) || !za_buffer(g, &read, (u64)pitch * back->h, D3D12_HEAP_TYPE_READBACK,
                                      D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE)) return ZA_ERR_GFX;
    D3D12_TEXTURE_COPY_LOCATION src = { 0 }, dest = { 0 };
    src.pResource = back->tex;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dest.pResource = read;
    dest.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dest.PlacedFootprint.Footprint = (D3D12_SUBRESOURCE_FOOTPRINT){ ZA_LDR, back->w, back->h, 1, pitch };
    D3D12_RESOURCE_STATES state = back->state;
    za_target_state(g, back, D3D12_RESOURCE_STATE_COPY_SOURCE);
    ID3D12GraphicsCommandList_CopyTextureRegion(g->cmd, &dest, 0, 0, 0, &src, NULL);
    za_target_state(g, back, state);
    za_result result = ZA_ERR_GFX;
    u8 *pixels = NULL;
    if (za_gpu_idle(g) && ZA_DX(ID3D12Resource_Map(read, 0, NULL, (void **)&pixels))) {
        if (path) result = za_png_write_strided(path, pixels, back->w, back->h, pitch);
        else {
            for (UINT i = 0; i < back->h; ++i)
                memcpy(dst + (size_t)i * back->w * 4, pixels + (size_t)i * pitch, (size_t)back->w * 4);
            result = ZA_OK;
        }
        D3D12_RANGE empty = { 0, 0 };
        ID3D12Resource_Unmap(read, 0, &empty);
    }
    ZA_RELEASE(read);
    return result;
}
