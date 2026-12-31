#include "common/art_writer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/manifest.h"
#include "host/files.h"

enum {
    MAX_PATH_LENGTH = 512,
    PLANES = 4,
    PER_ROW = 16
};

static bool make_path(const art_writer_t *w, char *path, const char *file)
{
    int length = snprintf(path, MAX_PATH_LENGTH, "%s/%s", w->folder, file);

    if (length < 0 || length >= MAX_PATH_LENGTH) {
        snprintf(w->error, w->error_size, "%s/%s: the path is too long", w->folder, file);
        return false;
    }

    return true;
}

bool art_make_folder(const art_writer_t *w, const char *name)
{
    char path[MAX_PATH_LENGTH];

    if (!make_path(w, path, name)) {
        return false;
    }

    if (!files_make_directory(path)) {
        snprintf(w->error, w->error_size, "cannot make %s", path);
        return false;
    }

    return true;
}

bool art_write_file(const art_writer_t *w, const char *file, const void *bytes, size_t size)
{
    char path[MAX_PATH_LENGTH];

    if (!make_path(w, path, file)) {
        return false;
    }

    FILE *out = fopen(path, "wb");
    bool written = out != NULL && fwrite(bytes, 1, size, out) == size;

    if (out != NULL && fclose(out) != 0) {
        written = false;
    }

    if (!written) {
        snprintf(w->error, w->error_size, "cannot write %s", path);
    }

    return written;
}

/* ---- pictures ---- */

void planes_unpack(const uint8_t *pixels, int width, int height, uint8_t *out, int stride)
{
    for (int plane = 0; plane < PLANES; plane++) {
        for (int y = 0; y < height; y++) {
            for (int x = plane; x < width; x += PLANES) {
                out[(size_t)y * (size_t)stride + (size_t)x] = *pixels++;
            }
        }
    }
}

bool canvas_init(const art_writer_t *w, canvas_t *canvas, int width, int height)
{
    if (width < 1 || height < 1) {
        snprintf(w->error, w->error_size, "an image of %dx%d pixels is empty", width, height);
        return false;
    }

    canvas->width = width;
    canvas->height = height;
    canvas->pixels = calloc((size_t)width, (size_t)height);

    if (canvas->pixels == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for a %dx%d image", width, height);
        return false;
    }

    return true;
}

void canvas_put(canvas_t *canvas, int x, int y, const uint8_t *pixels, int width, int height)
{
    planes_unpack(pixels, width, height, canvas->pixels + (size_t)y * (size_t)canvas->width + x, canvas->width);
}

bool canvas_write(const art_writer_t *w, canvas_t *canvas, const char *file, const uint8_t rgb[256][3], int transparent)
{
    char path[MAX_PATH_LENGTH];
    bool written = make_path(w, path, file) && indexed_png_write(path, canvas->pixels, canvas->width, canvas->height,
                                                                 rgb, transparent, w->error, w->error_size);

    free(canvas->pixels);
    canvas->pixels = NULL;
    return written;
}

bool art_write_grid(const art_writer_t *w,
                    const char *file,
                    const uint8_t *pixels,
                    int count,
                    int width,
                    int height,
                    const uint8_t rgb[256][3],
                    int transparent)
{
    canvas_t canvas;

    if (!canvas_init(w, &canvas, PER_ROW * width, (count + PER_ROW - 1) / PER_ROW * height)) {
        return false;
    }

    for (int i = 0; i < count; i++) {
        canvas_put(&canvas, i % PER_ROW * width, i / PER_ROW * height,
                   pixels + (size_t)i * (size_t)width * (size_t)height, width, height);
    }

    return canvas_write(w, &canvas, file, rgb, transparent);
}

/* ---- texts ---- */

bool art_write_cells(const art_writer_t *w, const char *file, const uint8_t *cells, int width, int height)
{
    static const char digits[] = "0123456789abcdef";
    size_t size = (size_t)width * (size_t)height * 3;
    char *text = malloc(size);
    char *out = text;

    if (text == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for %s", file);
        return false;
    }

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint8_t cell = cells[(size_t)x * (size_t)height + (size_t)y];
            *out++ = digits[cell >> 4];
            *out++ = digits[cell & 15];
            *out++ = (char)(x + 1 < width ? ' ' : '\n');
        }
    }

    bool written = art_write_file(w, file, text, size);
    free(text);
    return written;
}

bool art_write_manifest(const art_writer_t *w, const cJSON *manifest)
{
    char *text = cJSON_Print(manifest);

    if (text == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for " MANIFEST_NAME);
        return false;
    }

    size_t length = strlen(text);
    text[length] = '\n'; /* in place of the 0 */
    bool written = art_write_file(w, MANIFEST_NAME, text, length + 1);
    free(text);
    return written;
}
