#ifndef ZA_PRELOAD_H
#define ZA_PRELOAD_H

#include "za_gpu_scene.h"
#include "za_sun_grid.h"

/* Until the join, the loader exclusively owns both arenas and the scene.
   Window operations and queue submission stay on the owner thread. */
typedef struct za_preload {
    za_arena *arena, *upload;
    za_scene *scene;
    const za_config *cfg;
    HANDLE thread;
    za_vertex_pack *packs;
    za_sun_data sunlight;
    za_result result;
    u64 start, loaded, packed, ready;
} za_preload;

void za_preload_start(za_preload *job);
za_result za_preload_join(za_preload *job);
void za_preload_release(za_preload *job);

#endif
