#include "za_vertex_pack.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* Hash exact 32-bit words. Signed zero, NaN payloads, and small differences
   in baked lighting must never be treated as equal by a tolerance test. */
static u32 vertex_hash(const u8 *key, u32 width) {
    u32 h = 0x9e3779b9u;
    for (u32 j = 0; j < width; j+=4) {
        u32 word;
        memcpy(&word,key+j,4);
        h = (h^word)*0x85ebca6bu;
        h ^= h>>13;
    }
    return h;
}

bool za_pack_vertices(za_vertex_pack *out, const za_mesh_vertex *src, u32 count) {
    if (!out) return false;
    *out = (za_vertex_pack){ 0 };
    if (count < 64 || count > 262144 || !src) return false;
    _Static_assert(sizeof(za_mesh_vertex)==48 && sizeof(za_vertex_keys)==8, "indexed VS layout");
    static const u32 start[] = {
        offsetof(za_mesh_vertex,pos), offsetof(za_mesh_vertex,normal), offsetof(za_mesh_vertex,uv),
        offsetof(za_mesh_vertex,color), sizeof(za_mesh_vertex)
    };
    u32 slots = 128;
    while (slots < count*2 && slots < 131072) slots *= 2;
    u32 *index = malloc(slots*sizeof(*index));
    u32 limit = count*(u32)sizeof(*src);
    u8 *data = calloc(1,limit);
    if (!data || !index) goto fallback;
    za_vertex_keys *stream = (za_vertex_keys *)data;
    u32 cursor = count*(u32)sizeof(*stream);
    for (u32 k=0; k<4; ++k) {
        memset(index,0,slots*sizeof(*index));
        u32 width = start[k+1]-start[k];
        cursor = ZA_ALIGN_UP(cursor,16u);
        out->offsets[k] = cursor;
        u32 keys = 0;
        for (u32 i=0; i<count; ++i) {
            const u8 *value = (const u8 *)&src[i]+start[k];
            u32 bucket = vertex_hash(value,width)&(slots-1);
            while (index[bucket]) {
                u32 key = index[bucket]-1;
                if (!memcmp(value,data+out->offsets[k]+key*width,width)) break;
                bucket = (bucket+1)&(slots-1);
            }
            if (!index[bucket]) {
                if (keys > UINT16_MAX || cursor+width >= limit) goto fallback;
                memcpy(data+cursor,value,width);
                cursor += width;
                index[bucket] = ++keys;
            }
            stream[i].key[k] = (u16)(index[bucket]-1);
        }
    }
    free(index);
    out->bytes = cursor;
    out->data = realloc(data,cursor);
    if (!out->data) out->data = data;
    return true;
fallback:
    free(index);
    free(data);
    return false;
}
