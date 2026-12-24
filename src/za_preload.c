#include "za_preload.h"
#include <stdlib.h>

static DWORD WINAPI preload(void *context) {
    za_preload *job = context;
    za_scene *scene = job->scene;
    const za_config *cfg = job->cfg;
    job->start = za_time_now();
    job->result = za_scene_load(job->arena, job->upload, scene, cfg->scene_path);
    if (job->result != ZA_OK) return 0;
    job->loaded = za_time_now();
    scene->mood = cfg->initial_mood;
    scene->rt_enabled = cfg->rt_enabled;
    job->packs = za_pack_scenery(scene);
    job->packed = za_time_now();
    /* The selected adapter may still fall back. The upload verifies the
       actual backend and rebuilds only if this prediction was wrong. */
    if (scene->rt_enabled && scene->bvh.tri_count)
        za_sun_prepare(scene, cfg->rt_backend != ZA_RT_COMPUTE, &job->sunlight);
    job->ready = za_time_now();
    return 0;
}

void za_preload_start(za_preload *job) {
    job->thread = CreateThread(NULL, 0, preload, job, 0, NULL);
    if (!job->thread) preload(job);
}

za_result za_preload_join(za_preload *job) {
    if (job->thread) {
        WaitForSingleObject(job->thread, INFINITE);
        CloseHandle(job->thread);
        job->thread = NULL;
    }
    if (job->result == ZA_OK && job->cfg->profile)
        za_log("[preload] scene_ms=%.2f vertices_ms=%.2f sun_ms=%.2f total_ms=%.2f\n",
               za_time_diff_ms(job->start, job->loaded), za_time_diff_ms(job->loaded, job->packed),
               za_time_diff_ms(job->packed, job->ready), za_time_diff_ms(job->start, job->ready));
    return job->result;
}

void za_preload_release(za_preload *job) {
    za_free_packs(job->packs, job->scene->mesh_count);
    free(job->sunlight.data);
}
