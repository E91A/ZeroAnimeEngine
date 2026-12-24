#ifndef ZA_DXR_H
#define ZA_DXR_H

#include "za_gpu12.h"
#include "za_sun_grid.h"

typedef struct za_ray_scene {
    ID3D12Resource *blas, *tlas;
    ID3D12Resource *nodes, *triangles;
    ID3D12Resource *sun_cells;
    za_sun_grid sun[ZA_MOOD_COUNT];
    UINT opaque_count;
} za_ray_scene;

bool za_ray_scene_build(za_gpu12 *g, za_ray_scene *rt, const za_scene *scene, bool native,
                        const za_sun_data *prepared);
void za_ray_scene_release(za_ray_scene *rt);

#endif
