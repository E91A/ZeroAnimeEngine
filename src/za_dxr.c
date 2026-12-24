#include "za_dxr.h"
#include "za_asset.h"
#include <stdlib.h>

void za_ray_scene_release(za_ray_scene *rt) {
    ZA_RELEASE(rt->sun_cells);
    ZA_RELEASE(rt->tlas);
    ZA_RELEASE(rt->blas);
    ZA_RELEASE(rt->nodes);
    ZA_RELEASE(rt->triangles);
    rt->opaque_count = 0;
}

static bool allocate_as(za_gpu12 *g, ID3D12Device5 *device, D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC *build,
                        ID3D12Resource **resource, u64 *scratch_size) {
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO sizes = { 0 };
    ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(device, &build->Inputs, &sizes);
    if (!sizes.ResultDataMaxSizeInBytes || !za_buffer(g, resource, sizes.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT,
        D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)) return false;
    build->DestAccelerationStructureData = ZA_ADDRESS(*resource);
    *scratch_size = ZA_MAX(*scratch_size, sizes.ScratchDataSizeInBytes);
    return true;
}

static void upload_sun_grid(za_gpu12 *g, za_ray_scene *rt, const za_scene *scene, const za_sun_data *prepared) {
    bool native = rt->tlas != NULL;
    za_sun_data local = { 0 };
    if (!prepared || prepared->native != native) {
        za_sun_prepare(scene, native, &local);
        prepared = &local;
    }
    memset(rt->sun, 0, sizeof(rt->sun));
    if (prepared->data && za_static_buffer(g, &rt->sun_cells, prepared->data,
                                           (size_t)prepared->count * prepared->stride))
        memcpy(rt->sun, prepared->grids, sizeof(rt->sun));
    free(local.data);
    za_structured_view(g, VIEW_SUN_CELLS, rt->sun_cells, rt->sun_cells ? prepared->count : 1, prepared->stride);
    if (!native) za_log("[gfx] projected sun index: %u KiB\n", rt->sun_cells ? prepared->count / 256u : 0u);
}

/* DXR traverses the actual positions in the BLAS. The hit shader only
   needs the two original edges for exact normals and the surface colour
   and emission. The compute fallback retains the full 48-byte triangle. */
typedef struct za_dxr_hit {
    f32 e1[3];
    u32 color_pack;
    f32 e2[3];
    f32 emissive;
} za_dxr_hit;
_Static_assert(sizeof(za_dxr_hit) == 32, "DXIL hit data stride");

static bool build_native(za_gpu12 *g, za_ray_scene *rt, const za_scene *scene, const za_sun_data *prepared) {
    const za_bvh *bvh = &scene->bvh;
    if (!bvh->tris || !bvh->tri_count || bvh->tri_count > UINT32_MAX / 3u) return false;
    const u64 metadata_bytes = (u64)bvh->tri_count * sizeof(za_dxr_hit);
    const u64 vertex_bytes = (u64)bvh->tri_count * 9 * sizeof(f32);
    const u64 instance_offset = ZA_ALIGN_UP(metadata_bytes + vertex_bytes, 16ull);
    ID3D12Resource *scratch = NULL;
    ID3D12Device5 *device = NULL;
    ID3D12GraphicsCommandList4 *cmd = NULL;
    za_upload data;
    bool ok = false;
    if (!za_gpu_begin(g)) return false;
    if (!ZA_DX(ID3D12Device_QueryInterface(g->dev, &IID_ID3D12Device5, (void **)&device)) ||
        !ZA_DX(ID3D12GraphicsCommandList_QueryInterface(g->cmd, &IID_ID3D12GraphicsCommandList4, (void **)&cmd)) ||
        !za_upload_alloc(g, instance_offset + sizeof(D3D12_RAYTRACING_INSTANCE_DESC), 16, &data)) goto finish;
    u8 *mapped = data.cpu;
    /* The TLAS references one static BLAS with two disjoint material ranges.
       Geometry IDs and primitive indices address the reordered shader buffer. */
    za_dxr_hit *materials = (za_dxr_hit *)mapped;
    f32 *vertices = (f32 *)(mapped + metadata_bytes);
    D3D12_RAYTRACING_GEOMETRY_DESC ranges[2] = { 0 };
    UINT written = 0, range_count = 0;
    for (UINT foliage = 0; foliage < 2; ++foliage) {
        UINT start = written;
        for (u32 i = 0; i < bvh->tri_count; ++i) {
            const za_bvh_tri *t = &bvh->tris[i];
            if ((t->mat_type == ZA_MAT_FOLIAGE) != (foliage != 0)) continue;
            za_dxr_hit *hit = materials + written++;
            memcpy(hit->e1, t->e1, sizeof(hit->e1));
            memcpy(hit->e2, t->e2, sizeof(hit->e2));
            hit->color_pack = t->color_pack;
            hit->emissive = t->mat_type == ZA_MAT_EMISSIVE ? ZA_MAX(1.35f, t->emissive) : t->emissive;
            for (UINT j = 0; j < 3; ++j) {
                vertices[j] = t->v0[j];
                vertices[j + 3] = t->v0[j] + t->e1[j];
                vertices[j + 6] = t->v0[j] + t->e2[j];
            }
            vertices += 9;
        }
        if (!foliage) rt->opaque_count = written;
        if (written == start) continue;
        D3D12_RAYTRACING_GEOMETRY_DESC *range = &ranges[range_count++];
        range->Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
        range->Flags = foliage ? D3D12_RAYTRACING_GEOMETRY_FLAG_NONE : D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
        range->Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
        range->Triangles.VertexCount = (written - start) * 3;
        range->Triangles.VertexBuffer.StartAddress = data.address + metadata_bytes + (u64)start * 36;
        range->Triangles.VertexBuffer.StrideInBytes = 12;
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bottom = { 0 }, top = { 0 };
    bottom.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    bottom.Inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
    bottom.Inputs.NumDescs = range_count;
    bottom.Inputs.pGeometryDescs = ranges;
    top.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    top.Inputs.Flags = bottom.Inputs.Flags;
    top.Inputs.NumDescs = 1;
    top.Inputs.InstanceDescs = data.address + instance_offset;
    u64 scratch_size = 0;
    if (!allocate_as(g, device, &bottom, &rt->blas, &scratch_size) ||
        !allocate_as(g, device, &top, &rt->tlas, &scratch_size) ||
        !za_buffer(g, &scratch, scratch_size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON,
                D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS) ||
        !za_buffer(g, &rt->triangles, metadata_bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON,
                D3D12_RESOURCE_FLAG_NONE)) goto finish;

    D3D12_RAYTRACING_INSTANCE_DESC instance = { 0 };
    instance.Transform[0][0] = instance.Transform[1][1] = instance.Transform[2][2] = 1;
    instance.InstanceMask = 0xff;
    instance.AccelerationStructure = bottom.DestAccelerationStructureData;
    memcpy(mapped + instance_offset, &instance, sizeof(instance));
    ID3D12GraphicsCommandList4_CopyBufferRegion(cmd, rt->triangles, 0, data.resource, data.offset, metadata_bytes);
    D3D12_RESOURCE_BARRIER barrier = { 0 };
    bottom.ScratchAccelerationStructureData = top.ScratchAccelerationStructureData = ZA_ADDRESS(scratch);
    ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(cmd, &bottom, 0, NULL);
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    barrier.UAV.pResource = NULL; /* Order both the BLAS write and shared scratch reuse. */
    ID3D12GraphicsCommandList4_ResourceBarrier(cmd, 1, &barrier);
    ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(cmd, &top, 0, NULL);
    barrier.UAV.pResource = rt->tlas;
    ID3D12GraphicsCommandList4_ResourceBarrier(cmd, 1, &barrier);
    upload_sun_grid(g, rt, scene, prepared);
    ok = true;
finish:
    if (!za_finish_upload(g)) ok = false;
    ZA_RELEASE(cmd);
    ZA_RELEASE(device);
    ZA_RELEASE(scratch);
    if (!ok) return false;
    D3D12_SHADER_RESOURCE_VIEW_DESC s = { 0 };
    s.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    s.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
    s.RaytracingAccelerationStructure.Location = ZA_ADDRESS(rt->tlas);
    ID3D12Device_CreateShaderResourceView(g->dev, NULL, &s, za_cpu(&g->views, VIEW_WORLD));
    za_log("[dxr] native BLAS + TLAS built: %u opaque, %u foliage triangles\n",
           rt->opaque_count, bvh->tri_count - rt->opaque_count);
    return true;
}

bool za_ray_scene_build(za_gpu12 *g, za_ray_scene *rt, const za_scene *scene, bool native,
                        const za_sun_data *prepared) {
    const za_bvh *bvh = &scene->bvh;
    if (!bvh->node_count || !bvh->tri_count) return false;
    if (native && !build_native(g, rt, scene, prepared)) {
        za_ray_scene_release(rt);
        za_log("[gfx] DXR build failed, using compute fallback\n");
    }
    if (!rt->tlas) {
        if (!za_gpu_begin(g)) return false;
        bool ok = za_static_buffer(g, &rt->nodes, bvh->nodes, (size_t)bvh->node_count * sizeof(za_bvh_node)) &&
                  za_static_buffer(g, &rt->triangles, bvh->tris, (size_t)bvh->tri_count * sizeof(za_bvh_tri));
        if (ok) upload_sun_grid(g, rt, scene, prepared);
        if (!za_finish_upload(g) || !ok) {
            za_ray_scene_release(rt);
            return false;
        }
        za_structured_view(g, VIEW_WORLD, rt->nodes, bvh->node_count, sizeof(za_bvh_node));
    }
    za_structured_view(g, VIEW_TRIANGLES, rt->triangles, bvh->tri_count,
                       rt->tlas ? sizeof(za_dxr_hit) : sizeof(za_bvh_tri));
    return true;
}
