#ifndef ZA_SUN_GRID_H
#define ZA_SUN_GRID_H

#include "za_scene.h"

/* In sun projection all points along a shadow ray share one cell.
   Upper bounds include all geometry or opaque only. Lower bounds
   require a full-cell opaque or foliage cover. Each height is encoded
   as 128 + metres in 1/256 units, with zero reserved for no coverage. */
enum { ZA_SUN_SIDE = 256, ZA_SUN_CELLS = ZA_SUN_SIDE * ZA_SUN_SIDE };
typedef struct za_sun_cell { u16 upper, solid, opaque_top, foliage; } za_sun_cell;
_Static_assert(sizeof(za_sun_cell) == 8, "DXR sun buffer uses uint2 cells");
typedef struct za_sun_grid {
    za_vec3 direction;
    za_vec4 params; /* minimum projected x,z, cells per metre, base index */
} za_sun_grid;

void za_sun_grid_build(const za_scene *scene, za_mood mood, za_sun_grid *grid, za_sun_cell *cells);

/* Caller frees the result. A null result keeps the full BVH active. */
u32 *za_sun_lists(const za_scene *scene, za_sun_grid grids[ZA_MOOD_COUNT], u32 *words);

typedef struct za_sun_data {
    za_sun_grid grids[ZA_MOOD_COUNT];
    void *data;
    u32 count, stride;
    bool native;
} za_sun_data;

/* The caller frees data after staging its copy on the GPU. */
void za_sun_prepare(const za_scene *scene, bool native, za_sun_data *out);

#endif
