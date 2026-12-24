#ifndef ZA_SOUNDBANK_H
#define ZA_SOUNDBANK_H

#include "za_types.h"

/* S16 mono events and stereo IMA WAV blocks share an immutable index.
   Byte offsets are relative to the beginning of the mapping. */
typedef struct za_clip {
    char key[32];
    u32 frames, offset, bytes, channels;
} za_clip;

typedef struct za_bank {
    const u8 *view;
    const za_clip *index;
    u32 count;
} za_bank;

#define ZA_IMA_FRAMES 1017u
typedef struct za_stream {
    const za_clip *clip;
    u32 cursor;
    i16 pcm[ZA_IMA_FRAMES][2];
    f32 gain, balance;
} za_stream;

za_result za_bank_open(za_bank *bank, const char *path, u32 channels);
void za_bank_close(za_bank *bank);
const za_clip *za_bank_find(const za_bank *bank, const char *key);
void za_stream_mix(const za_bank *bank, za_stream *s, f32 (*mix)[2],
                   u32 frames, f32 target, f32 response, f32 pan);
#endif
