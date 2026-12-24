#ifndef ZA_PNG_H
#define ZA_PNG_H

#include "za_types.h"

za_result za_png_write(const char *path, const u8 *rgba, i32 w, i32 h);
za_result za_png_write_strided(const char *path, const u8 *rgba, i32 w, i32 h, size_t pitch);
za_result za_png_write_rgb(const char *path, const u8 *rgb, i32 w, i32 h);

#endif
