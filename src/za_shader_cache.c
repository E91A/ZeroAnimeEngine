#define COBJMACROS
#include <windows.h>
#include <stdio.h>
#include "za_shader_cache.h"
#include "za_platform.h"

/* Shared container for portable bytecode and adapter-specific pipelines. */
typedef struct za_shader_record {
    u64 key;
    u64 checksum;
    u64 bytes;
} za_shader_record;

u64 za_cache_hash(u64 hash, const void *data, size_t size) {
    const u8 *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

static u64 hash_blob(u64 seed, ID3DBlob *blob) {
    return za_cache_hash(seed, ID3D10Blob_GetBufferPointer(blob), ID3D10Blob_GetBufferSize(blob));
}

/* D3DPreprocess expands the top-level filename to an absolute path in
   #line directives. The release compiler emits no debug info. Hash all
   preprocessed code and pragmas, independent of those diagnostic markers. */
static u64 hash_source(u64 key, ID3DBlob *source) {
    const char *line = ID3D10Blob_GetBufferPointer(source);
    const char *end = line + ID3D10Blob_GetBufferSize(source);
    while (line < end) {
        const char *next = memchr(line, '\n', (size_t)(end - line));
        next = next ? next + 1 : end;
        if (next - line < 6 || memcmp(line, "#line ", 6))
            key = za_cache_hash(key, line, (size_t)(next - line));
        line = next;
    }
    return key;
}

/* Cache files are optional and replaceable. Keep every write private until
   it is complete, including when two instances start in the same folder. */
bool za_cache_path(wchar_t *out, size_t cap, const wchar_t *leaf) {
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, ZA_ARRAY_LEN(exe));
    if (!n || n >= ZA_ARRAY_LEN(exe)) return false;
    wchar_t *tail = wcsrchr(exe, L'\\');
    if (!tail) return false;
    *tail = 0;
    int len = swprintf(out, cap, L"%ls\\shader-cache", exe);
    if (len <= 0 || (size_t)len >= cap) return false;
    CreateDirectoryW(out, NULL);
    len = swprintf(out, cap, L"%ls\\shader-cache\\%ls", exe, leaf);
    return len > 0 && (size_t)len < cap;
}

ID3DBlob *za_cache_read(const wchar_t *path, u64 key) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;
    za_shader_record header;
    ID3DBlob *code = NULL;
    if (fread(&header, sizeof(header), 1, f) == 1 && header.key == key &&
        header.bytes > 0 && header.bytes <= ZA_CACHE_LIMIT &&
        SUCCEEDED(D3DCreateBlob((size_t)header.bytes, &code))) {
        if (fread(ID3D10Blob_GetBufferPointer(code), (size_t)header.bytes, 1, f) != 1 ||
            fgetc(f) != EOF || hash_blob(key, code) != header.checksum) {
            ID3D10Blob_Release(code);
            code = NULL;
        }
    }
    fclose(f);
    return code;
}

bool za_cache_write(const wchar_t *path, u64 key, const void *data, size_t size) {
    if (!size || size > ZA_CACHE_LIMIT) return false;
    wchar_t tmp[600];
    int len = swprintf(tmp, ZA_ARRAY_LEN(tmp), L"%ls.%lu.%lu.tmp", path,
                       GetCurrentProcessId(), GetCurrentThreadId());
    if (len <= 0 || (UINT)len >= ZA_ARRAY_LEN(tmp)) return false;
    FILE *f = _wfopen(tmp, L"wb");
    if (!f) return false;
    za_shader_record header = { key, za_cache_hash(key, data, size), size };
    bool ok = fwrite(&header, sizeof(header), 1, f) == 1 && fwrite(data, size, 1, f) == 1;
    if (fclose(f) == 0 && ok && MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp);
    return false;
}

ID3DBlob *za_compile_hlsl(const char *dir, const char *file, const char *entry, const char *target) {
    const UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3 | D3DCOMPILE_ENABLE_STRICTNESS;
    char path[512];
    wchar_t wpath[512], leaf[256], cache[512];
    bool cacheable = false;
    snprintf(path, sizeof(path), "%s/%s", dir, file);
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, ZA_ARRAY_LEN(wpath))) return NULL;

    /* Preprocess first so changes in nested includes invalidate affected stages. */
    ID3DBlob *source = NULL, *expanded = NULL, *code = NULL, *err = NULL;
    u64 key = 0;
    if (SUCCEEDED(D3DReadFileToBlob(wpath, &source)) &&
        SUCCEEDED(D3DPreprocess(ID3D10Blob_GetBufferPointer(source), ID3D10Blob_GetBufferSize(source),
                                path, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, &expanded, NULL))) {
        key = za_cache_hash(ZA_CACHE_SEED, &flags, sizeof(flags));
        key = za_cache_hash(key, entry, strlen(entry) + 1);
        key = za_cache_hash(key, target, strlen(target) + 1);
        key = hash_source(key, expanded);
        int len = swprintf(leaf, ZA_ARRAY_LEN(leaf), L"%hs.%hs.%hs.bin", file, entry, target);
        cacheable = len > 0 && (UINT)len < ZA_ARRAY_LEN(leaf) && za_cache_path(cache, ZA_ARRAY_LEN(cache), leaf);
        if (cacheable) code = za_cache_read(cache, key);
    }
    if (expanded) ID3D10Blob_Release(expanded);
    if (source) ID3D10Blob_Release(source);
    if (code) return code;

    HRESULT hr = D3DCompileFromFile(wpath, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, entry, target, flags, 0, &code, &err);
    if (FAILED(hr)) {
        const char *msg = err ? ID3D10Blob_GetBufferPointer(err) : "unknown error";
        za_log("[gfx] HLSL failed %s:%s (%08lX): %s\n", file, entry, (unsigned long)hr, msg);
        if (code) ID3D10Blob_Release(code);
        code = NULL;
    } else if (cacheable) {
        za_cache_write(cache, key, ID3D10Blob_GetBufferPointer(code), ID3D10Blob_GetBufferSize(code));
    }
    if (err) ID3D10Blob_Release(err);
    return code;
}
