#ifndef ZA_SHADER_CACHE_H
#define ZA_SHADER_CACHE_H

#include <windows.h>
struct ID3D10Effect;
#include <d3dcompiler.h>
#include "za_types.h"

#define ZA_CACHE_SEED 14695981039346656037ull
enum { ZA_CACHE_LIMIT = 64 * 1024 * 1024 };
u64 za_cache_hash(u64 hash, const void *data, size_t size);
bool za_cache_path(wchar_t *out, size_t cap, const wchar_t *leaf);
ID3DBlob *za_cache_read(const wchar_t *path, u64 key);
bool za_cache_write(const wchar_t *path, u64 key, const void *data, size_t size);

ID3DBlob *za_compile_hlsl(const char *dir, const char *file, const char *entry, const char *target);

#endif
