#ifndef ZA_JOBS_H
#define ZA_JOBS_H

#include "za_types.h"

/* A bounded, synchronous batch for independent startup work. The caller
   owns job zero and completes the batch even if no workers can be created. */
typedef void (*za_job_fn)(void *context, u32 index);
void za_run_jobs(za_job_fn run, void *context, u32 count, u32 parallelism);

#endif
