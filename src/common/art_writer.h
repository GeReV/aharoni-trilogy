/* art_writer.h: writes the files of an art folder: pictures put together from those in a game's own files, maps, and the
 * manifest. */
#ifndef COMMON_ART_WRITER_H
#define COMMON_ART_WRITER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "third_party/cjson/cJSON.h"

typedef struct art_writer {
    const char *folder; /* files are named from here */
    char *error;
    size_t error_size;
} art_writer_t;

typedef struct canvas {
    uint8_t *pixels;
    int width, height;
} canvas_t;

/* Puts pixels into rows. The games' files have every 4th column of all rows, from column 0, then those from column 1, and
 * so on: the VGA's four planes. */
void planes_unpack(const uint8_t *pixels, int width, int height, uint8_t *out, int stride);

/* All that return bool fill the writer's error before they return false. */

bool art_make_folder(const art_writer_t *w, const char *name);
bool art_write_file(const art_writer_t *w, const char *file, const void *bytes, size_t size);

/* All pixels are 0. */
bool canvas_init(const art_writer_t *w, canvas_t *canvas, int width, int height);

/* Pixels in the VGA's order. They must fit. */
void canvas_put(canvas_t *canvas, int x, int y, const uint8_t *pixels, int width, int height);

/* Writes a PNG and frees the canvas's pixels, also on failure. transparent: as in indexed_png_write. */
bool canvas_write(const art_writer_t *w,
                  canvas_t *canvas,
                  const char *file,
                  const uint8_t rgb[256][3],
                  int transparent);

/* Pictures of one size as a PNG, 16 in a row. */
bool art_write_grid(const art_writer_t *w,
                    const char *file,
                    const uint8_t *pixels,
                    int count,
                    int width,
                    int height,
                    const uint8_t rgb[256][3],
                    int transparent);

/* The cells of a map, which come column by column, as a text of rows: two hex digits each, spaces between. */
bool art_write_cells(const art_writer_t *w, const char *file, const uint8_t *cells, int width, int height);

/* As MANIFEST_NAME. */
bool art_write_manifest(const art_writer_t *w, const cJSON *manifest);

#endif
