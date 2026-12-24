#include "za_soundbank.h"
#include "za_audio.h"
#include <windows.h>

#define BLOCK 1024u
_Static_assert(sizeof(za_clip) == 48, "Sound index layout");

static bool validate(za_bank *b, u32 size, u32 channels) {
    const u32 *h = (const u32 *)b->view;
    if (memcmp(h,"ZAS1",4) || h[1] != ZA_AUDIO_SR || !h[2] ||
        h[2] > (size-16)/sizeof(za_clip) || h[3] != size) return false;
    b->index = (const za_clip *)(h+4);
    b->count = h[2];
    for (u32 i=0; i<b->count; ++i) {
        const za_clip *c = b->index+i;
        u64 frames = c->frames;
        u64 bytes = channels == 1 ? frames*2 : ((frames+ZA_IMA_FRAMES-1)/ZA_IMA_FRAMES)*BLOCK;
        if (!c->key[0] || c->key[31] || (i && strcmp(c[-1].key,c->key)>=0) ||
            !frames || c->channels != channels || c->bytes != bytes ||
            c->offset < 16+b->count*sizeof(za_clip) || c->offset%2 ||
            c->offset > size || bytes > size-c->offset) return false;
    }
    return true;
}

za_result za_bank_open(za_bank *bank, const char *path, u32 channels) {
    *bank = (za_bank){0};
    HANDLE file = CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                              NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file == INVALID_HANDLE_VALUE) return ZA_ERR_IO;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file,&size) || size.QuadPart<16 || size.QuadPart>UINT32_MAX) {
        CloseHandle(file);
        return ZA_ERR_FORMAT;
    }
    HANDLE mapping = CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
    CloseHandle(file);
    if (!mapping) return ZA_ERR_IO;
    bank->view = MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
    CloseHandle(mapping);
    if (!bank->view) return ZA_ERR_IO;
    if (validate(bank,size.LowPart,channels)) return ZA_OK;
    za_bank_close(bank);
    return ZA_ERR_FORMAT;
}

void za_bank_close(za_bank *bank) {
    if (bank->view) UnmapViewOfFile(bank->view);
    *bank = (za_bank){0};
}

const za_clip *za_bank_find(const za_bank *bank, const char *key) {
    u32 lo=0, hi=bank->count;
    while (lo<hi) {
        u32 mid = lo+(hi-lo)/2;
        int order = strcmp(bank->index[mid].key,key);
        if (!order) return bank->index+mid;
        if (order<0) lo=mid+1;
        else hi=mid;
    }
    return NULL;
}

/* Stereo Microsoft IMA ADPCM. Each block carries a fresh predictor and
   step index per channel, then alternating four-byte channel groups. */
static void decode(za_stream *s, const u8 *block) {
    static const int step[89] = {
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,
        80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,
        494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,
        2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,
        8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
        27086,29794,32767
    };
    static const int change[] = {-1,-1,-1,-1,2,4,6,8};
    for (int c=0; c<2; ++c) {
        const u8 *p = block+c*4;
        int sample = (i16)(p[0] | p[1]<<8);
        int level = ZA_MIN(88,p[2]);
        s->pcm[0][c] = (i16)sample;
        for (u32 i=1; i<ZA_IMA_FRAMES; i+=8) {
            p+=8;
            for (int j=0; j<8; ++j) {
                int code = (p[j/2] >> ((j&1)*4)) & 15;
                int diff = ((2*(code&7)+1)*step[level]) >> 3;
                sample += code&8 ? -diff : diff;
                sample = ZA_CLAMP(sample,-32768,32767);
                level = ZA_CLAMP(level+change[code&7],0,88);
                s->pcm[i+j][c] = (i16)sample;
            }
        }
    }
}

void za_stream_mix(const za_bank *bank, za_stream *s, f32 (*mix)[2],
                   u32 frames, f32 target, f32 response, f32 pan) {
    if (s->gain==0 && target==0) return;
    const za_clip *clip = s->clip;
    while (frames) {
        u32 base = s->cursor % ZA_IMA_FRAMES;
        if (!base) decode(s,bank->view+clip->offset+(s->cursor/ZA_IMA_FRAMES)*BLOCK);
        u32 n = ZA_MIN(frames,ZA_IMA_FRAMES-base);
        n = ZA_MIN(n,clip->frames-s->cursor);
        for (u32 i=0; i<n; ++i) {
            s->gain += (target-s->gain)*response;
            s->balance += (pan-s->balance)*.0004f;
            mix[i][0] += (1-s->balance)*s->gain*s->pcm[base+i][0];
            mix[i][1] += (1+s->balance)*s->gain*s->pcm[base+i][1];
        }
        mix += n;
        frames -= n;
        s->cursor += n;
        if (s->cursor==clip->frames) s->cursor=0;
    }
    if (!target && s->gain<.00008f) s->gain=0;
}
