#ifndef ZA_ARENA_H
#define ZA_ARENA_H

#include "za_types.h"

typedef struct za_arena {
    u8 *base;
    size_t size;
    size_t committed;
    size_t offset;
    size_t peak;
    struct za_arena_mapping *mappings;
} za_arena;

typedef struct za_arena_mark {
    size_t offset;
} za_arena_mark;

za_result za_arena_init(za_arena *arena, size_t size_bytes);
void za_arena_destroy(za_arena *arena);
void *za_arena_push(za_arena *arena, size_t size, size_t align);
void *za_arena_push_zero(za_arena *arena, size_t size, size_t align);
/* Read-only data remains valid until its allocation is popped or the arena is destroyed. */
za_result za_arena_read_file(za_arena *arena, const char *path, const u8 **data, size_t *size);
void za_arena_reset(za_arena *arena);
za_arena_mark za_arena_mark_get(const za_arena *arena);
void za_arena_mark_pop(za_arena *arena, za_arena_mark mark);

#define ZA_PUSH_STRUCT(a, T) ((T *)za_arena_push_zero((a), sizeof(T), _Alignof(T)))
#define ZA_PUSH_ARRAY(a, T, n) ((T *)za_arena_push_zero((a), sizeof(T) * (size_t)(n), _Alignof(T)))

#endif
