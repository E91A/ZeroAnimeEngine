#ifndef ZA_RENDERER_INTERNAL_H
#define ZA_RENDERER_INTERNAL_H

#include "za_gpu12.h"
#include "za_renderer.h"

#ifdef ZA_VALIDATE_GPU
void za_renderer_force_full_rays(za_renderer *r, bool full);
#endif
za_gpu12 *za_renderer_gpu(za_renderer *r);
bool za_renderer_begin_ui(za_renderer *r, const void *cb, size_t bytes);

#endif
