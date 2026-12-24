#include "za_arena.h"
#include "za_platform.h"
#include <windows.h>

/* Keep addresses stable without charging the entire capacity to Windows commit. */
#define ZA_COMMIT_STEP ((size_t)64 * 1024)

za_result za_arena_init(za_arena *arena, size_t size_bytes) {
    if (!arena || !size_bytes || size_bytes > SIZE_MAX - ZA_COMMIT_STEP) return ZA_ERR_INVALID;
    *arena = (za_arena){ 0 };
    arena->base = VirtualAlloc(NULL, ZA_ALIGN_UP(size_bytes, ZA_COMMIT_STEP), MEM_RESERVE, PAGE_READWRITE);
    if (!arena->base) return ZA_ERR_MEMORY;
    arena->size = size_bytes;
    return ZA_OK;
}

/* Link views in allocation order. A mark unwinds only the files opened
   after it, including on an error path that abandons a partial upload. */
typedef struct za_arena_mapping {
    const u8 *view;
    struct za_arena_mapping *previous;
} za_arena_mapping;

za_result za_arena_read_file(za_arena *arena, const char *path, const u8 **data, size_t *size) {
    if (!arena || !arena->base || !path || !data || !size) return ZA_ERR_INVALID;
    *data = NULL;
    const u8 *view = za_file_map_read(path, size);
    if (!view) {
        u8 *copy = NULL;
        za_result result = za_file_read_all(arena, path, &copy, size);
        *data = copy;
        return result;
    }
    za_arena_mapping *entry = ZA_PUSH_STRUCT(arena, za_arena_mapping);
    if (!entry) {
        za_file_unmap(view);
        *size = 0;
        return ZA_ERR_MEMORY;
    }
    entry->previous = arena->mappings;
    entry->view = view;
    arena->mappings = entry;
    *data = view;
    return ZA_OK;
}

void za_arena_destroy(za_arena *arena) {
    if (!arena) return;
    za_arena_reset(arena);
    if (arena->base) VirtualFree(arena->base, 0, MEM_RELEASE);
    *arena = (za_arena){ 0 };
}

void *za_arena_push(za_arena *arena, size_t size, size_t align) {
    if (!arena || !arena->base) return NULL;
    if (align == 0) align = 1;
    if ((align & (align - 1)) != 0 || align > ZA_COMMIT_STEP) return NULL;
    size_t aligned = ZA_ALIGN_UP(arena->offset, align);
    if (aligned < arena->offset || aligned > arena->size || size > arena->size - aligned) {
        return NULL;
    }
    size_t end = aligned + size;
    if (end > arena->committed) {
        size_t next = ZA_ALIGN_UP(end, ZA_COMMIT_STEP);
        if (!VirtualAlloc(arena->base + arena->committed, next - arena->committed,
                          MEM_COMMIT, PAGE_READWRITE)) return NULL;
        arena->committed = next;
    }
    void *ptr = arena->base + aligned;
    arena->offset = aligned + size;
    if (arena->offset > arena->peak) arena->peak = arena->offset;
    return ptr;
}

void *za_arena_push_zero(za_arena *arena, size_t size, size_t align) {
    void *ptr = za_arena_push(arena, size, align);
    if (ptr && size > 0) memset(ptr, 0, size);
    return ptr;
}

void za_arena_reset(za_arena *arena) {
    za_arena_mark_pop(arena, (za_arena_mark){ 0 });
}

za_arena_mark za_arena_mark_get(const za_arena *arena) {
    za_arena_mark m;
    m.offset = arena ? arena->offset : 0;
    return m;
}

void za_arena_mark_pop(za_arena *arena, za_arena_mark mark) {
    if (!arena || mark.offset > arena->offset) return;
    while (arena->mappings && (u8 *)arena->mappings >= arena->base + mark.offset) {
        za_arena_mapping *last = arena->mappings;
        arena->mappings = last->previous;
        za_file_unmap(last->view);
    }
    arena->offset = mark.offset;
}
