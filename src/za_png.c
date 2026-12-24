#include "za_png.h"
#include <stdio.h>

static u32 g_crc32_table[256];
static bool g_crc32_ready = false;

static void za_crc32_init(void) {
    if (g_crc32_ready) return;
    for (u32 i = 0; i < 256u; ++i) {
        u32 c = i;
        for (u32 k = 0; k < 8u; ++k) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1u)) : (c >> 1u);
        }
        g_crc32_table[i] = c;
    }
    g_crc32_ready = true;
}

static u32 za_crc32_update(u32 crc, const u8 *data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        crc = g_crc32_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8u);
    }
    return crc;
}

static u32 za_adler32_update(u32 adler, const u8 *data, size_t len) {
    u32 s1 = adler & 0xFFFFu;
    u32 s2 = (adler >> 16u) & 0xFFFFu;
    size_t i = 0;
    while (i < len) {
        size_t chunk = len - i;
        if (chunk > 5552u) chunk = 5552u;
        for (size_t j = 0; j < chunk; ++j) {
            s1 += data[i + j];
            s2 += s1;
        }
        s1 %= 65521u;
        s2 %= 65521u;
        i += chunk;
    }
    return (s2 << 16u) | s1;
}

static void za_write_be32(u8 *dst, u32 v) {
    dst[0] = (u8)((v >> 24u) & 0xFFu);
    dst[1] = (u8)((v >> 16u) & 0xFFu);
    dst[2] = (u8)((v >> 8u) & 0xFFu);
    dst[3] = (u8)(v & 0xFFu);
}

static bool za_write_chunk(FILE *fp, const char type[4], const u8 *data, u32 len) {
    u8 hdr[8];
    u8 crc_buf[4];
    za_write_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    u32 crc = 0xFFFFFFFFu;
    crc = za_crc32_update(crc, (const u8 *)type, 4);
    if (len > 0u) crc = za_crc32_update(crc, data, len);
    za_write_be32(crc_buf, ~crc);
    if (fwrite(hdr, 1, 8, fp) != 8) return false;
    if (len > 0u && fwrite(data, 1, len, fp) != len) return false;
    return fwrite(crc_buf, 1, 4, fp) == 4;
}

typedef struct za_deflate_writer {
    FILE  *fp;
    u32    crc;
    u32    adler;
    u32    buf_len;
    size_t remaining;
    bool   ok;
    u8     buf[65535];
} za_deflate_writer;

static void za_deflate_flush(za_deflate_writer *dw) {
    if (!dw->ok) return;
    if (dw->buf_len == 0u && dw->remaining > 0u) return;
    u8 hdr[5];
    u16 len = (u16)dw->buf_len;
    u16 nlen = (u16)(~len);
    hdr[0] = (dw->remaining == 0u) ? 1u : 0u;
    hdr[1] = (u8)(len & 0xFFu);
    hdr[2] = (u8)((len >> 8u) & 0xFFu);
    hdr[3] = (u8)(nlen & 0xFFu);
    hdr[4] = (u8)((nlen >> 8u) & 0xFFu);
    dw->crc = za_crc32_update(dw->crc, hdr, 5);
    if (fwrite(hdr, 1, 5, dw->fp) != 5) { dw->ok = false; return; }
    if (dw->buf_len > 0u) {
        dw->crc = za_crc32_update(dw->crc, dw->buf, dw->buf_len);
        if (fwrite(dw->buf, 1, dw->buf_len, dw->fp) != dw->buf_len) {
            dw->ok = false;
            return;
        }
    }
    dw->buf_len = 0u;
}

static void za_deflate_push(za_deflate_writer *dw, const u8 *data, size_t len) {
    size_t off = 0;
    while (off < len && dw->ok) {
        size_t space = sizeof(dw->buf) - dw->buf_len;
        size_t take = len - off;
        if (take > space) take = space;
        memcpy(dw->buf + dw->buf_len, data + off, take);
        dw->buf_len += (u32)take;
        dw->adler = za_adler32_update(dw->adler, data + off, take);
        dw->remaining -= take;
        off += take;
        if (dw->buf_len == sizeof(dw->buf)) za_deflate_flush(dw);
    }
}

static za_result za_png_encode_file(const char *path, const u8 *pixels, i32 w, i32 h, u8 color_type, u32 bpp, size_t pitch) {
    if (!path || !pixels || w <= 0 || h <= 0) return ZA_ERR_INVALID;
    za_crc32_init();

    size_t row_bytes = (size_t)w * (size_t)bpp;
    if (pitch < row_bytes) return ZA_ERR_INVALID;
    size_t raw_bytes = (size_t)h * (row_bytes + 1u);
    if (raw_bytes == 0u) return ZA_ERR_INVALID;

    size_t block_count = (raw_bytes + 65534u) / 65535u;
    size_t idat_len64 = 2u + block_count * 5u + raw_bytes + 4u;
    if (idat_len64 > 0xFFFFFFFFu) return ZA_ERR_INVALID;

    FILE *fp = NULL;
    if (fopen_s(&fp, path, "wb") != 0 || !fp) return ZA_ERR_IO;

    static const u8 sig[8] = { 137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u };
    if (fwrite(sig, 1, 8, fp) != 8) { fclose(fp); return ZA_ERR_IO; }

    u8 ihdr[13];
    za_write_be32(ihdr + 0, (u32)w);
    za_write_be32(ihdr + 4, (u32)h);
    ihdr[8] = 8u;
    ihdr[9] = color_type;
    ihdr[10] = 0u;
    ihdr[11] = 0u;
    ihdr[12] = 0u;
    if (!za_write_chunk(fp, "IHDR", ihdr, 13u)) { fclose(fp); return ZA_ERR_IO; }

    u8 idat_hdr[8];
    za_write_be32(idat_hdr, (u32)idat_len64);
    memcpy(idat_hdr + 4, "IDAT", 4);
    if (fwrite(idat_hdr, 1, 8, fp) != 8) { fclose(fp); return ZA_ERR_IO; }

    /* Stored-block zlib stream: CMF=0x78, FLG=0x01 satisfies (CMF*256+FLG)%31 == 0. */
    static const u8 zhdr[2] = { 0x78u, 0x01u };
    za_deflate_writer dw;
    dw.fp = fp;
    dw.crc = 0xFFFFFFFFu;
    dw.adler = 1u;
    dw.buf_len = 0u;
    dw.remaining = raw_bytes;
    dw.ok = true;
    dw.crc = za_crc32_update(dw.crc, (const u8 *)"IDAT", 4);
    dw.crc = za_crc32_update(dw.crc, zhdr, 2);
    if (fwrite(zhdr, 1, 2, fp) != 2) { fclose(fp); return ZA_ERR_IO; }

    u8 filter = 0u;
    for (i32 y = 0; y < h && dw.ok; ++y) {
        za_deflate_push(&dw, &filter, 1u);
        za_deflate_push(&dw, pixels + (size_t)y * pitch, row_bytes);
    }
    if (dw.ok && dw.buf_len > 0u) za_deflate_flush(&dw);

    u8 adler_buf[4];
    za_write_be32(adler_buf, dw.adler);
    dw.crc = za_crc32_update(dw.crc, adler_buf, 4);
    u8 crc_buf[4];
    za_write_be32(crc_buf, ~dw.crc);

    bool ok = dw.ok
        && fwrite(adler_buf, 1, 4, fp) == 4
        && fwrite(crc_buf, 1, 4, fp) == 4
        && za_write_chunk(fp, "IEND", NULL, 0u);

    if (fclose(fp) != 0) ok = false;
    return ok ? ZA_OK : ZA_ERR_IO;
}

za_result za_png_write(const char *path, const u8 *rgba, i32 w, i32 h) {
    return za_png_write_strided(path, rgba, w, h, (size_t)w * 4u);
}

za_result za_png_write_strided(const char *path, const u8 *rgba, i32 w, i32 h, size_t pitch) {
    return za_png_encode_file(path, rgba, w, h, 6u, 4u, pitch);
}

za_result za_png_write_rgb(const char *path, const u8 *rgb, i32 w, i32 h) {
    return za_png_encode_file(path, rgb, w, h, 2u, 3u, (size_t)w * 3u);
}
