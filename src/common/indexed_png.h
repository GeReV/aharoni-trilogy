/* indexed_png.h: PNG files whose colour numbers matter, not only their colours. All images of a game have the same
 * palette, and a pixel's number is what the game works with. */
#ifndef COMMON_INDEXED_PNG_H
#define COMMON_INDEXED_PNG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/image.h"

/* Writes 8-bit colour numbers with this palette. transparent: the number that art programs show as transparent, or -1. */
bool indexed_png_write(const char *path,
                       const uint8_t *pixels,
                       int width,
                       int height,
                       const uint8_t rgb[256][3],
                       int transparent,
                       char *error,
                       size_t error_size);

/* Loads the colour numbers. The file's palette must be rgb or, where a program dropped the unused colours at its end,
 * the beginning of rgb. On failure returns false, fills error and leaves the image empty. */
bool indexed_png_load(image_t *image, const char *path, const uint8_t rgb[256][3], char *error, size_t error_size);

#endif
