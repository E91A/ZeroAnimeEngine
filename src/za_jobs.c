#include <windows.h>
#include "za_jobs.h"

typedef struct za_batch {
    za_job_fn run;
    void *context;
    u32 count;
    volatile LONG next;
} za_batch;

static DWORD WINAPI run_batch(void *context) {
    za_batch *batch = context;
    for (;;) {
        u32 i = (u32)InterlockedIncrement(&batch->next) - 1;
        if (i >= batch->count) return 0;
        batch->run(batch->context, i);
    }
}

void za_run_jobs(za_job_fn run, void *context, u32 count, u32 parallelism) {
    HANDLE workers[5];
    DWORD active = 0;
    if (!count) return;
    za_batch batch = { run, context, count, 1 };
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    u32 limit = ZA_MIN(ZA_MIN(parallelism, count), info.dwNumberOfProcessors);
    for (u32 i = 1; i < limit && active < ZA_ARRAY_LEN(workers); ++i) {
        HANDLE worker = CreateThread(NULL, 0, run_batch, &batch, 0, NULL);
        if (!worker) break;
        workers[active++] = worker;
    }
    run(context, 0);
    run_batch(&batch);
    for (DWORD i = 0; i < active; ++i) {
        WaitForSingleObject(workers[i], INFINITE);
        CloseHandle(workers[i]);
    }
}
