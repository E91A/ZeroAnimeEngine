#ifndef ZA_TYPES_H
#define ZA_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;
typedef float    f32;
typedef double   f64;

#define ZA_ARRAY_LEN(a) ((u32)(sizeof(a) / sizeof((a)[0])))
#define ZA_INVALID_INDEX 0xFFFFFFFFu
#define ZA_MIN(a, b) ((a) < (b) ? (a) : (b))
#define ZA_MAX(a, b) ((a) > (b) ? (a) : (b))
#define ZA_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define ZA_ALIGN_UP(x, a) (((x) + ((a) - 1)) & ~((a) - 1))

#ifdef _MSC_VER
#define ZA_INLINE static __forceinline
#define ZA_ALIGN(n) __declspec(align(n))
#else
#define ZA_INLINE static inline
#define ZA_ALIGN(n) _Alignas(n)
#endif

typedef struct za_audio_levels {
    f32 music, ambience, effects, speech;
} za_audio_levels;

typedef struct za_str {
    const char *ptr;
    u32 len;
} za_str;

ZA_INLINE za_str za_str_lit(const char *s) {
    za_str out;
    out.ptr = s;
    out.len = s ? (u32)strlen(s) : 0u;
    return out;
}

typedef struct za_handle {
    u32 index;
    u32 gen;
} za_handle;

typedef struct za_rgba8 {
    u8 r, g, b, a;
} za_rgba8;

typedef enum za_result {
    ZA_OK = 0,
    ZA_ERR_IO = 1,
    ZA_ERR_FORMAT = 2,
    ZA_ERR_MEMORY = 3,
    ZA_ERR_GFX = 4,
    ZA_ERR_AUDIO = 5,
    ZA_ERR_NET = 6,
    ZA_ERR_INVALID = 7,
    ZA_ERR_NOT_FOUND = 8
} za_result;

typedef enum za_rt_backend {
    ZA_RT_AUTO = 0,
    ZA_RT_DXR,
    ZA_RT_COMPUTE
} za_rt_backend;

typedef enum za_mood {
    ZA_MOOD_DAY = 0,
    ZA_MOOD_GOLDEN = 1,
    ZA_MOOD_DUSK = 2,
    ZA_MOOD_COUNT = 3
} za_mood;

typedef enum za_app_mode {
    ZA_MODE_TITLE = 0,
    ZA_MODE_PLAY = 1,
    ZA_MODE_DIALOGUE = 2,
    ZA_MODE_PHOTO = 3,
    ZA_MODE_HELP = 4
} za_app_mode;

#endif
