#ifndef ZA_VERTEX_PACK_H
#define ZA_VERTEX_PACK_H

#include "za_asset.h"

/* Four independent indices. Positions, normal + light coordinates,
   UVs and vertex paint are stored with their original bit patterns. */
typedef struct za_vertex_keys { u16 key[4]; } za_vertex_keys;

typedef struct za_vertex_pack {
    u8 *data;       /* IA stream followed by the four aligned tables */
    u32 offsets[4]; /* relative to data, in bytes */
    u32 bytes;
} za_vertex_pack;

/* A false result means the unmodified vertex buffer should be used. */
bool za_pack_vertices(za_vertex_pack *out, const za_mesh_vertex *src, u32 count);

#endif
