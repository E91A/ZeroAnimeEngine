#define COBJMACROS
#include "za_gpu_scene.h"
#include "za_platform.h"
#include "za_vertex_pack.h"
#include <ctype.h>
#include <float.h>
#include <stdlib.h>

static f32 za_srgb_to_lin_f(f32 c) {
    return (c <= 0.0f) ? 0.0f : powf(c, 2.2f);
}

static za_vec4 za_rgba8_to_linear(za_rgba8 c) {
    return za_v4(
        za_srgb_to_lin_f((f32)c.r / 255.0f),
        za_srgb_to_lin_f((f32)c.g / 255.0f),
        za_srgb_to_lin_f((f32)c.b / 255.0f),
        (f32)c.a / 255.0f
    );
}

static za_vec4 za_u32_tint_to_linear(u32 packed) {
    za_rgba8 c;
    c.r = (u8)(packed & 0xFFu);
    c.g = (u8)((packed >> 8) & 0xFFu);
    c.b = (u8)((packed >> 16) & 0xFFu);
    c.a = (u8)((packed >> 24) & 0xFFu);
    return za_rgba8_to_linear(c);
}

static void za_extract_stem(const char *path, char *out, size_t cap) {
    if (!path || cap == 0) {
        if (cap > 0) out[0] = '\0';
        return;
    }
    const char *base = path;
    for (const char *p = path; *p; ++p) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    size_t n = 0;
    while (base[n] && base[n] != '.' && n + 1 < cap) {
        out[n] = (char)tolower((unsigned char)base[n]);
        ++n;
    }
    out[n] = '\0';
}

static u32 za_find_tex_by_name(const za_gpu_scene *gpu, const char *name) {
    if (!name || !name[0]) return ZA_INVALID_INDEX;
    char stem[64];
    za_extract_stem(name, stem, sizeof(stem));
    for (u32 i = 0; i < gpu->tex_count; ++i) {
        if (strcmp(gpu->textures[i].stem, stem) == 0) return i;
    }
    return ZA_INVALID_INDEX;
}

/* Each mip is rendered from a single-level SRV. The sRGB views handle
   decode/filter/encode. Staging holds only the largest level. */
static void mip_ready(za_gpu12 *g, ID3D12Resource *tex, UINT mip, D3D12_RESOURCE_STATES before) {
    D3D12_RESOURCE_BARRIER b = { 0 };
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = tex;
    b.Transition.Subresource = mip;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    ID3D12GraphicsCommandList_ResourceBarrier(g->cmd, 1, &b);
}

/* One mapped staging page per command allocator. The next batch waits for
   that slot alone. Mip SRVs occupy a disjoint range for the same lifetime. */
enum { UPLOAD_PAGE = 2 * 1024 * 1024, MIP_VIEWS = 128 / ZA_IN_FLIGHT };

typedef struct za_upload_stream {
    za_upload page;
    u64 capacity, used;
    UINT descriptors;
} za_upload_stream;

static bool stage(za_gpu12 *g, za_upload_stream *stream, u64 size, UINT align, UINT views, za_upload *out) {
    if (!stream) return !views && za_upload_alloc(g, size, align, out);
    if (views > MIP_VIEWS) return false;
    u64 offset = ZA_ALIGN_UP(stream->used, (u64)align);
    if (offset + size > stream->capacity || stream->descriptors + views > MIP_VIEWS) {
        if (stream->used && (!za_gpu_submit(g, false, false) || !za_gpu_begin(g))) return false;
        stream->capacity = ZA_MAX((u64)UPLOAD_PAGE, size);
        if (!za_upload_alloc(g, stream->capacity, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT, &stream->page))
            return false;
        stream->descriptors = 0;
        offset = 0;
    }
    *out = stream->page;
    out->offset += offset;
    out->address += offset;
    out->cpu += offset;
    stream->used = offset + size;
    return true;
}

static bool copy_texture(za_gpu12 *g, za_upload_stream *stream, ID3D12Resource *texture,
                          const u8 *pixels, UINT w, UINT h, UINT row, DXGI_FORMAT fmt, UINT mip_views) {
    UINT pitch = ZA_ALIGN_UP(row, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    UINT rows = stream ? ZA_MAX(1u, UPLOAD_PAGE / pitch) : h;
    D3D12_TEXTURE_COPY_LOCATION src = { 0 }, dst = { 0 };
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.pResource = texture;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    for (UINT y = 0; y < h; ) {
        UINT lines = ZA_MIN(h - y, rows);
        za_upload data;
        if (!stage(g, stream, (u64)pitch * lines, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT,
                   y + lines == h ? mip_views : 0, &data)) return false;
        if (pitch == row) {
            memcpy(data.cpu, pixels, (size_t)lines * row);
        } else {
            for (UINT i = 0; i < lines; ++i)
                memcpy(data.cpu + (size_t)i * pitch, pixels + (size_t)i * row, row);
        }
        src.pResource = data.resource;
        src.PlacedFootprint.Offset = data.offset;
        src.PlacedFootprint.Footprint = (D3D12_SUBRESOURCE_FOOTPRINT){ fmt, w, lines, 1, pitch };
        ID3D12GraphicsCommandList_CopyTextureRegion(g->cmd, &dst, 0, y, 0, &src, NULL);
        pixels += (size_t)lines * row;
        y += lines;
    }
    return true;
}

static bool za_texture(za_gpu12 *g, UINT slot, ID3D12Resource **out, const u8 *pixels, UINT w, UINT h,
                       DXGI_FORMAT fmt, ID3D12PipelineState *mip_pso, za_upload_stream *stream, za_gpu_tex *material) {
    UINT bpp = fmt == DXGI_FORMAT_R8_UNORM ? 1u : 4u;
    if (!pixels || !w || !h) return false;
    UINT levels = 1;
    if (mip_pso) for (UINT n = ZA_MAX(w,h); n > 1; n /= 2) ++levels;
    D3D12_HEAP_PROPERTIES heap = { 0 };
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC d = { 0 };
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = w;
    d.Height = h;
    d.DepthOrArraySize = 1;
    d.MipLevels = (UINT16)levels;
    d.Format = fmt;
    d.SampleDesc.Count = 1;
    if (levels > 1) d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if ((!material || !za_sparse_material(g, material, &d, pixels)) &&
        !ZA_DX(ID3D12Device_CreateCommittedResource(g->dev, &heap, D3D12_HEAP_FLAG_NONE, &d,
                 D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)out))) return false;
    ID3D12Resource *tex = *out;
    ID3D12GraphicsCommandList *cmd = g->cmd;
    if (!copy_texture(g, stream, tex, pixels, w, h, w * bpp, fmt, levels - 1)) return false;
    mip_ready(g, tex, 0, D3D12_RESOURCE_STATE_COPY_DEST);
    for (UINT i = 1; i < levels; ++i) {
        UINT temp = ZA_MAX_VIEWS - 128 + g->index * MIP_VIEWS + stream->descriptors++;
        D3D12_SHADER_RESOURCE_VIEW_DESC s = { 0 };
        s.Format = fmt;
        s.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        s.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        s.Texture2D.MostDetailedMip = i - 1;
        s.Texture2D.MipLevels = 1;
        ID3D12Device_CreateShaderResourceView(g->dev, tex, &s, za_cpu(&g->views, temp));
        D3D12_RENDER_TARGET_VIEW_DESC v = { 0 };
        v.Format = fmt;
        v.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        v.Texture2D.MipSlice = i;
        D3D12_CPU_DESCRIPTOR_HANDLE rtv = za_cpu(&g->rtv, 7);
        ID3D12Device_CreateRenderTargetView(g->dev, tex, &v, rtv);
        D3D12_RESOURCE_BARRIER b = { 0 };
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = tex;
        b.Transition.Subresource = i;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        ID3D12GraphicsCommandList_ResourceBarrier(cmd, 1, &b);
        w = ZA_MAX(w / 2, 1u);
        h = ZA_MAX(h / 2, 1u);
        D3D12_VIEWPORT vp = { 0, 0, (f32)w, (f32)h, 0, 1 };
        D3D12_RECT rect = { 0, 0, (LONG)w, (LONG)h };
        ID3D12GraphicsCommandList_RSSetViewports(cmd, 1, &vp);
        ID3D12GraphicsCommandList_RSSetScissorRects(cmd, 1, &rect);
        ID3D12GraphicsCommandList_OMSetRenderTargets(cmd, 1, &rtv, FALSE, NULL);
        ID3D12GraphicsCommandList_SetPipelineState(cmd, mip_pso);
        ID3D12GraphicsCommandList_IASetPrimitiveTopology(cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        za_bind_srv(g, ROOT_TEXTURE, temp);
        ID3D12GraphicsCommandList_DrawInstanced(cmd, 3, 1, 0, 0);
        mip_ready(g, tex, i, D3D12_RESOURCE_STATE_RENDER_TARGET);
    }
    ID3D12Device_CreateShaderResourceView(g->dev, tex, NULL, za_cpu(&g->views, slot));
    return true;
}

bool za_font_atlas(za_gpu12 *g, ID3D12Resource **out, const u8 *pixels, UINT w, UINT h) {
    return za_texture(g, VIEW_FONT, out, pixels, w, h, DXGI_FORMAT_R8_UNORM, NULL, NULL, NULL);
}

/* All meshes survive until the scene is released. Suballocate their static
   views in one default-heap buffer to avoid two 64 KiB allocations per prop.
   Align the next vertex fetch and keep the packed indices after each VB. */
static u64 geometry_bytes(u32 vertices, UINT stride, u32 indices, const za_vertex_pack *pack) {
    u64 index_stride = vertices <= UINT16_MAX + 1u ? 2 : 4;
    u64 bytes = pack && pack->data ? pack->bytes : (u64)vertices * stride;
    return vertices && indices ? ZA_ALIGN_UP(bytes + indices * index_stride, 16ull) : 0;
}

static bool za_upload_mesh(const za_gpu_scene *gpu, za_gpu12 *g, za_upload_stream *stream,
                           za_gpu_mesh *mesh, u64 *at,
                           const void *verts, u32 vertex_count, UINT stride,
                           const u32 *indices, u32 index_count,
                           const za_mesh_submesh *parts, u32 part_count, const za_vertex_pack *pack) {
    if (!index_count || !vertex_count) return true;
    if (!verts || !indices || vertex_count > UINT32_MAX / stride || index_count > UINT32_MAX / 4u)
        return false;
    bool narrow = vertex_count <= UINT16_MAX + 1u;
    bool indexed = pack && pack->data;
    UINT vb = indexed ? pack->bytes : vertex_count * stride;
    UINT ib = index_count * (narrow ? 2u : 4u);
    u64 bytes = (u64)vb + ib;
    za_upload data;
    if (!stage(g, stream, bytes, 16, 0, &data)) return false;
    memcpy(data.cpu, indexed ? pack->data : verts, vb);
    u8 *dst_indices = (u8 *)data.cpu + vb;
    if (narrow) {
        u16 *packed = (u16 *)dst_indices;
        for (u32 i = 0; i < index_count; ++i) packed[i] = (u16)indices[i];
    } else memcpy(dst_indices, indices, ib);
    ID3D12GraphicsCommandList_CopyBufferRegion(g->cmd, gpu->geometry, *at, data.resource, data.offset, bytes);
    D3D12_GPU_VIRTUAL_ADDRESS address = ZA_ADDRESS(gpu->geometry) + *at;
    if (indexed) {
        mesh->vertices = (D3D12_VERTEX_BUFFER_VIEW){ address, vertex_count*8u, sizeof(za_vertex_keys) };
        mesh->attributes = address+pack->offsets[0];
        for (u32 j=0; j<3; ++j) mesh->offsets[j] = pack->offsets[j+1]-pack->offsets[0];
    } else {
        mesh->vertices = (D3D12_VERTEX_BUFFER_VIEW){ address, vb, stride };
    }
    mesh->indices = (D3D12_INDEX_BUFFER_VIEW){ address+vb, ib, narrow ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT };
    *at += geometry_bytes(vertex_count,stride,index_count,pack);
    mesh->submesh_count = ZA_MAX(1u, part_count);
    mesh->submeshes = calloc(mesh->submesh_count, sizeof(za_gpu_submesh));
    if (!mesh->submeshes) return false;
    if (!part_count) {
        mesh->submeshes[0].index_count = index_count;
        mesh->submeshes[0].tint = za_v4(1, 1, 1, 1);
        mesh->submeshes[0].tex_idx = ZA_INVALID_INDEX;
    }
    for (u32 s = 0; s < part_count; ++s) {
        const za_mesh_submesh *src = &parts[s];
        za_gpu_submesh *dst = &mesh->submeshes[s];
        dst->index_offset = src->index_offset;
        dst->index_count = src->index_count;
        dst->mat_type = src->mat_type;
        dst->required_outfit = src->flags & ZA_CHAR_OUTFIT;
        dst->tint = za_v4(src->tint[0], src->tint[1], src->tint[2], src->tint[3]);
        dst->tex_idx = za_find_tex_by_name(gpu, src->tex_name);
    }
    return true;
}

static void za_mesh_release(za_gpu_mesh *mesh) {
    free(mesh->submeshes);
}

static za_aabb empty_box(void) {
    za_aabb box = { { FLT_MAX, FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX, -FLT_MAX } };
    return box;
}

static void grow_box(za_aabb *box, za_vec3 p) {
    box->min = za_v3_min(box->min, p);
    box->max = za_v3_max(box->max, p);
}

static void za_prepare_rig(za_gpu_rig *gr, const za_rig_data *rd) {
    gr->hair_color  = za_rgba8_to_linear(rd->header->palette.hair_color);
    gr->skin_color  = za_rgba8_to_linear(rd->header->palette.skin_color);
    gr->cloth_color = za_rgba8_to_linear(rd->header->palette.cloth_color);
    gr->trim_color  = za_rgba8_to_linear(rd->header->palette.trim_color);
    gr->eye_color   = za_rgba8_to_linear(rd->header->palette.eye_color);
    gr->shoe_color  = za_rgba8_to_linear(rd->header->palette.shoe_color);
    gr->height = rd->header->height > 0.2f ? rd->header->height : 1.68f;
    gr->head_y = gr->height * 0.875f;
    for (u32 b = 0; b < rd->header->bone_count; ++b) {
        char nm[32];
        za_extract_stem(rd->bones[b].name, nm, sizeof(nm));
        if (strstr(nm, "head") != NULL) {
            f32 py = 0.0f;
            i32 cur = (i32)b;
            u32 guard = 0;
            while (cur >= 0 && (u32)cur < rd->header->bone_count && guard++ < 64u) {
                py += rd->bones[cur].bind_pos[1];
                cur = rd->bones[cur].parent;
            }
            if (py > 0.5f && py < 2.5f) gr->head_y = py + 0.06f;
            break;
        }
    }
    gr->hair_style = rd->header->hair_style;
    gr->eye_variant = rd->header->eye_variant;

    gr->palette_size = 1;
    for (u32 b = 0; b <= ZA_MAX_BONES; ++b) gr->influence[b] = empty_box();
    for (u32 i = 0; i < rd->header->vertex_count; ++i) {
        const za_rig_vertex *v = &rd->vertices[i];
        za_vec3 p = za_v3(v->pos[0], v->pos[1], v->pos[2]);
        bool weighted = false;
        for (u32 k = 0; k < 4; ++k) {
            /* The blended vertex path may load all four matrices, even
               where a corresponding weight is zero. Match its clamp. */
            u32 bone = ZA_MIN(v->bones[k], ZA_MAX_BONES - 1u);
            gr->palette_size = ZA_MAX(gr->palette_size, bone + 1u);
            if (!v->weights[k]) continue;
            grow_box(&gr->influence[bone], p);
            weighted = true;
        }
        if (!weighted) grow_box(&gr->influence[ZA_MAX_BONES], p);
    }
}

/* Normalized skin weights form a convex combination. The union of the
   transformed influence boxes encloses the pose even during transitions. */
za_aabb za_gpu_rig_bounds(const za_gpu_rig *rig, const za_char_runtime *ch) {
    za_aabb box = rig->influence[ZA_MAX_BONES];
    for (u32 b = 0; b < rig->palette_size; ++b) {
        za_aabb local = rig->influence[b];
        if (local.min.x > local.max.x) continue;
        za_aabb posed = za_aabb_transform(local, ch->bone_mats[b]);
        grow_box(&box, posed.min);
        grow_box(&box, posed.max);
    }
    za_aabb world = za_aabb_transform(box, ch->world);
    za_vec3 pad = za_v3(0.02f, 0.02f, 0.02f); /* Include outline extrusion. */
    world.min = za_v3_sub(world.min, pad);
    world.max = za_v3_add(world.max, pad);
    return world;
}

void za_gpu_scene_release(za_gpu_scene *gpu) {
    ZA_RELEASE(gpu->white);
    ZA_RELEASE(gpu->geometry);
    for (u32 i = 0; i < gpu->tex_count; ++i) {
        ZA_RELEASE(gpu->textures[i].texture);
        ZA_RELEASE(gpu->textures[i].backing);
    }
    for (u32 i = 0; i < gpu->mesh_count; ++i) za_mesh_release(&gpu->meshes[i]);
    for (u32 i = 0; i < gpu->rig_count; ++i) za_mesh_release(&gpu->rigs[i].mesh);
    free(gpu->textures);
    free(gpu->meshes);
    free(gpu->rigs);
    free(gpu->tints);
    *gpu = (za_gpu_scene){ 0 };
}

static bool upload_material(za_gpu12 *g, za_gpu_tex *tex, UINT slot, const char *path, const za_tex_data *td,
                            ID3D12PipelineState *linear, ID3D12PipelineState *srgb, za_upload_stream *stream) {
    za_tex_data mapped = { 0 };
    if (!td->pixels) {
        if (za_asset_map_tex(path, &mapped) != ZA_OK) return false;
        if (memcmp(td->header, mapped.header, sizeof(*td->header))) {
            za_asset_unmap_tex(&mapped);
            return false;
        }
        td = &mapped;
    }
    za_extract_stem(path, tex->stem, sizeof(tex->stem));
    tex->flags = td->header->flags;
    tex->solid_white = !(tex->flags & ZA_TEX_CUTOUT) && td->header->data_bytes <= 128u;
    for (u32 j = 0; tex->solid_white && j < td->header->data_bytes; ++j)
        if (td->pixels[j] != 255) tex->solid_white = false;
    bool gamma = (tex->flags & ZA_TEX_SRGB) != 0;
    ID3D12PipelineState *mip = (tex->flags & ZA_TEX_NO_MIPS) ? NULL : gamma ? srgb : linear;
    bool ok = za_texture(g, slot, &tex->texture, td->pixels, td->header->width, td->header->height,
                         gamma ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : ZA_LDR, mip, stream, tex);
    za_asset_unmap_tex(&mapped);
    return ok;
}

za_vertex_pack *za_pack_scenery(const za_scene *s) {
    if (!s->asset.rooms) return NULL;
    za_vertex_pack *packs = calloc(s->mesh_count,sizeof(*packs));
    u8 *eligible = calloc(s->mesh_count,1);
    if (!packs || !eligible) {
        free(eligible);
        free(packs);
        return NULL;
    }
    const u32 fixed = ZA_INST_SCENERY | ZA_INST_NO_OUTLINE;
    for (u32 i=0; i<s->inst_count; ++i) {
        u32 mesh = s->inst_mesh_idx[i];
        if (mesh<s->mesh_count) eligible[mesh] |= (s->inst_flags[i]&~ZA_INST_INTERIOR)==fixed ? 1 : 2;
    }
    u64 saved = 0;
    for (u32 i=0; i<s->mesh_count; ++i) {
        if (eligible[i]!=1) continue;
        const za_mesh_data *m = s->meshes+i;
        za_mesh_data view = { 0 };
        if (!m->vertices) {
            if (za_asset_map_mesh(s->asset.mesh_refs[i].path,&view)!=ZA_OK) continue;
            m = &view;
        }
        bool simple = !memcmp(m->header,s->meshes[i].header,sizeof(*m->header));
        for (u32 k=0; k<m->header->submesh_count; ++k) {
            u32 type = m->submeshes[k].mat_type;
            if (type==ZA_MAT_WATER || type==ZA_MAT_FOLIAGE) simple = false;
        }
        if (simple && za_pack_vertices(&packs[i],m->vertices,m->header->vertex_count))
            saved += m->header->vertex_count*sizeof(za_mesh_vertex)-packs[i].bytes;
        za_asset_unmap_mesh(&view);
    }
    free(eligible);
    za_log("[gfx] static vertex tables saved %llu KiB\n",(unsigned long long)(saved/1024));
    return packs;
}

void za_free_packs(za_vertex_pack *packs, u32 count) {
    if (!packs) return;
    for (u32 i=0; i<count; ++i) free(packs[i].data);
    free(packs);
}

za_result za_gpu_scene_load(za_gpu_scene *gpu, za_gpu12 *g, za_scene *scene,
                             ID3D12PipelineState *linear, ID3D12PipelineState *srgb, za_vertex_pack *packs) {
    if (scene->tex_count > ZA_MAX_VIEWS - VIEW_MATERIALS - 128u) return ZA_ERR_FORMAT;
    gpu->textures = calloc(scene->tex_count, sizeof(za_gpu_tex));
    gpu->meshes = calloc(scene->mesh_count, sizeof(za_gpu_mesh));
    gpu->rigs = calloc(scene->rig_count, sizeof(za_gpu_rig));
    gpu->tints = calloc(scene->inst_count, sizeof(za_vec4));
    if ((scene->tex_count && !gpu->textures) || (scene->mesh_count && !gpu->meshes) ||
        (scene->rig_count && !gpu->rigs) || (scene->inst_count && !gpu->tints)) {
        za_gpu_scene_release(gpu);
        return ZA_ERR_MEMORY;
    }
    za_upload_stream stream = { 0 };
    u32 white = UINT32_MAX;
    if (!za_gpu_begin(g) || !za_texture(g, VIEW_WHITE, &gpu->white, (const u8 *)&white, 1, 1, ZA_LDR, NULL, &stream, NULL))
        goto fail;
    gpu->tex_count = scene->tex_count;
    gpu->mesh_count = scene->mesh_count;
    gpu->rig_count = scene->rig_count;
    for (u32 i = 0; i < scene->inst_count; ++i) gpu->tints[i] = za_u32_tint_to_linear(scene->inst_tint[i]);
    UINT blanks = 0;
    for (u32 i = 0; i < gpu->tex_count; ++i) {
        if (!upload_material(g, &gpu->textures[i], VIEW_MATERIALS + i, scene->asset.tex_refs[i].path,
                             &scene->textures[i], linear, srgb, &stream)) goto fail;
        scene->textures[i].gpu_id = i;
        blanks += gpu->textures[i].blank_tiles;
    }
    if (blanks) za_log("[gfx] zero texture tiles saved %u KiB\n", blanks * 64);
    gpu->cloud_idx = za_find_tex_by_name(gpu, "AF_Cumulus");
    gpu->street_light_idx = za_find_tex_by_name(gpu, "AF_Light");
    gpu->room_light_idx = za_find_tex_by_name(gpu, "AF_Indoor");
    u64 capacity = 0, at = 0;
    for (u32 i = 0; i < gpu->mesh_count; ++i) {
        const za_mesh_header *h = scene->meshes[i].header;
        capacity += geometry_bytes(h->vertex_count, sizeof(za_mesh_vertex), h->index_count, packs ? &packs[i] : NULL);
    }
    for (u32 i = 0; i < gpu->rig_count; ++i) {
        const za_rig_header *h = scene->rigs[i].header;
        capacity += geometry_bytes(h->vertex_count, sizeof(za_rig_vertex), h->index_count, NULL);
    }
    if (capacity && !za_buffer(g, &gpu->geometry, capacity, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON,
                               D3D12_RESOURCE_FLAG_NONE)) goto fail;
    for (u32 i = 0; i < gpu->mesh_count; ++i) {
        za_mesh_data *m = &scene->meshes[i];
        const za_mesh_header *h = m->header;
        za_mesh_data mapped = {0};
        const za_mesh_data *src = m;
        if (!m->vertices) {
            if (za_asset_map_mesh(scene->asset.mesh_refs[i].path, &mapped) != ZA_OK) goto fail;
            src = &mapped;
        }
        bool ok = !memcmp(h, src->header, sizeof(*h)) &&
                  za_upload_mesh(gpu, g, &stream, &gpu->meshes[i], &at, src->vertices, h->vertex_count, sizeof(za_mesh_vertex),
                                 src->indices, h->index_count, src->submeshes, h->submesh_count, packs ? &packs[i] : NULL);
        za_asset_unmap_mesh(&mapped);
        if (!ok) goto fail;
        m->gpu_id = i;
        if (packs) {
            free(packs[i].data);
            packs[i].data = NULL;
        }
    }
    for (u32 i = 0; i < gpu->rig_count; ++i) {
        za_rig_data *rig = &scene->rigs[i];
        const za_rig_header *h = rig->header;
        if (!za_upload_mesh(gpu, g, &stream, &gpu->rigs[i].mesh, &at, rig->vertices, h->vertex_count, sizeof(za_rig_vertex),
                            rig->indices, h->index_count, rig->submeshes, h->submesh_count, NULL)) goto fail;
        za_prepare_rig(&gpu->rigs[i], rig);
        rig->gpu_id = i;
    }
    if (at != capacity || !za_finish_stream(g)) goto fail;
    return ZA_OK;
fail:
    za_finish_stream(g);
    za_gpu_scene_release(gpu);
    return ZA_ERR_GFX;
}
