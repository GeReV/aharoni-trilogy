#include "common/indexed_png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "third_party/stb/stb_image.h"

/* In stb_image_write.c, but not in its header. The result is freed with free(). */
unsigned char *stbi_zlib_compress(unsigned char *data, int data_len, int *out_len, int quality);

enum {
    SIGNATURE_SIZE = 8,
    HEADER_SIZE = 13,
    CHUNK_EXTRA = 12, /* a chunk's length, name and check sum */
    MAX_SIDE = 4096,
    COLOR_COUNT = 256,
    KIND_GREY = 0,
    KIND_RGB = 2,
    KIND_INDEXED = 3,
    FILTER_COUNT = 5,
    COMPRESSION = 5 /* the least stb has: a 386 writes these too */
};

static const uint8_t signature[SIGNATURE_SIZE] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

/* ---- both ways ---- */

static uint32_t crc32_of(const uint8_t *data, size_t size)
{
    static uint32_t table[256];
    uint32_t crc = 0xFFFFFFFFu;

    if (table[1] == 0) {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t value = n;
            for (int bit = 0; bit < 8; bit++) {
                value = (value & 1) != 0 ? 0xEDB88320u ^ (value >> 1) : value >> 1;
            }
            table[n] = value;
        }
    }

    for (size_t i = 0; i < size; i++) {
        crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }

    return crc ^ 0xFFFFFFFFu;
}

static uint32_t get_u32(const uint8_t *at)
{
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static void put_u32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)(value >> 24);
    at[1] = (uint8_t)(value >> 16);
    at[2] = (uint8_t)(value >> 8);
    at[3] = (uint8_t)value;
}

/* ---- writing ---- */

static bool write_chunk(FILE *file, const char *name, const uint8_t *data, size_t size)
{
    uint8_t *chunk = malloc(size + CHUNK_EXTRA);

    if (chunk == NULL) {
        return false;
    }

    put_u32(chunk, (uint32_t)size);
    memcpy(chunk + 4, name, 4);

    if (size > 0) {
        memcpy(chunk + 8, data, size);
    }

    put_u32(chunk + 8 + size, crc32_of(chunk + 4, size + 4));
    bool written = fwrite(chunk, size + CHUNK_EXTRA, 1, file) == 1;
    free(chunk);
    return written;
}

/* The rows, each with a 0 before it (no filter), compressed. NULL when memory runs out. */
static uint8_t *pack_rows(const uint8_t *pixels, int width, int height, int *packed_size)
{
    size_t stride = (size_t)width + 1;
    uint8_t *rows = malloc(stride * (size_t)height);

    if (rows == NULL) {
        return NULL;
    }

    for (int y = 0; y < height; y++) {
        rows[(size_t)y * stride] = 0;
        memcpy(rows + (size_t)y * stride + 1, pixels + (size_t)y * (size_t)width, (size_t)width);
    }

    uint8_t *packed = stbi_zlib_compress(rows, (int)(stride * (size_t)height), packed_size, COMPRESSION);
    free(rows);
    return packed;
}

static bool write_chunks(FILE *file,
                         const uint8_t *packed,
                         int packed_size,
                         int width,
                         int height,
                         const uint8_t rgb[256][3],
                         int transparent)
{
    uint8_t header[HEADER_SIZE] = {0};
    uint8_t alpha[COLOR_COUNT];

    put_u32(header, (uint32_t)width);
    put_u32(header + 4, (uint32_t)height);
    header[8] = 8; /* bits per pixel */
    header[9] = KIND_INDEXED;

    if (fwrite(signature, sizeof signature, 1, file) != 1 || !write_chunk(file, "IHDR", header, sizeof header) ||
        !write_chunk(file, "PLTE", rgb[0], (size_t)COLOR_COUNT * 3)) {
        return false;
    }

    if (transparent >= 0) {
        memset(alpha, 255, sizeof alpha);
        alpha[transparent] = 0;

        if (!write_chunk(file, "tRNS", alpha, (size_t)transparent + 1)) {
            return false;
        }
    }

    return write_chunk(file, "IDAT", packed, (size_t)packed_size) && write_chunk(file, "IEND", NULL, 0);
}

bool indexed_png_write(const char *path,
                       const uint8_t *pixels,
                       int width,
                       int height,
                       const uint8_t rgb[256][3],
                       int transparent,
                       char *error,
                       size_t error_size)
{
    int packed_size = 0;
    uint8_t *packed = pack_rows(pixels, width, height, &packed_size);

    if (packed == NULL) {
        snprintf(error, error_size, "%s: not enough memory", path);
        return false;
    }

    FILE *file = fopen(path, "wb");
    bool written = file != NULL && write_chunks(file, packed, packed_size, width, height, rgb, transparent);

    if (file != NULL && fclose(file) != 0) {
        written = false;
    }

    free(packed);

    if (!written) {
        snprintf(error, error_size, "cannot write %s", path);
    }

    return written;
}

/* ---- loading ---- */

typedef struct png {
    int width, height, depth;
    int color_count;
    uint8_t *packed; /* the contents of all IDAT chunks */
    size_t packed_size;
    char *problem;
    size_t problem_size;
} png_t;

static bool fail(png_t *png, const char *problem)
{
    snprintf(png->problem, png->problem_size, "%s", problem);
    return false;
}

static bool damaged(png_t *png)
{
    return fail(png, "the file is damaged");
}

static bool read_header(png_t *png, const uint8_t *data, size_t size)
{
    if (size != HEADER_SIZE) {
        return damaged(png);
    }

    uint32_t width = get_u32(data), height = get_u32(data + 4);
    int depth = data[8], kind = data[9];

    if (width < 1 || height < 1 || width > MAX_SIDE || height > MAX_SIDE) {
        return fail(png, "its size is not between 1x1 and 4096x4096 pixels");
    }

    if (kind != KIND_INDEXED) {
        const char *name = kind == KIND_GREY ? "grey" : kind == KIND_RGB ? "RGB" : "not indexed";
        snprintf(png->problem, png->problem_size,
                 "save it as an indexed PNG with the original palette (this one is %s)", name);
        return false;
    }

    if (depth != 1 && depth != 2 && depth != 4 && depth != 8) {
        return damaged(png);
    }

    if (data[12] != 0) {
        return fail(png, "save it without interlacing (this one is interlaced)");
    }

    png->width = (int)width;
    png->height = (int)height;
    png->depth = depth;
    return true;
}

static bool check_palette(png_t *png, const uint8_t *data, size_t size, const uint8_t rgb[256][3])
{
    if (size == 0 || size % 3 != 0 || size > (size_t)COLOR_COUNT * 3) {
        return damaged(png);
    }

    png->color_count = (int)(size / 3);

    for (int i = 0; i < png->color_count; i++) {
        if (memcmp(data + (size_t)i * 3, rgb[i], 3) != 0) {
            snprintf(png->problem, png->problem_size,
                     "save it as an indexed PNG with the original palette (colour %d is not the original's)", i);
            return false;
        }
    }

    return true;
}

static bool add_packed(png_t *png, const uint8_t *data, size_t size)
{
    if (size == 0) {
        return true;
    }

    uint8_t *grown = realloc(png->packed, png->packed_size + size);

    if (grown == NULL) {
        return fail(png, "not enough memory");
    }

    memcpy(grown + png->packed_size, data, size);
    png->packed = grown;
    png->packed_size += size;
    return true;
}

static bool read_chunks(png_t *png, const uint8_t *data, size_t size, const uint8_t rgb[256][3])
{
    size_t at = SIGNATURE_SIZE;

    if (size < SIGNATURE_SIZE || memcmp(data, signature, SIGNATURE_SIZE) != 0) {
        return fail(png, "this is not a PNG");
    }

    for (;;) {
        if (size - at < CHUNK_EXTRA) {
            return damaged(png);
        }

        const uint8_t *name = data + at + 4, *body = data + at + 8;
        size_t length = get_u32(data + at);

        if (length > size - at - CHUNK_EXTRA || crc32_of(name, length + 4) != get_u32(body + length)) {
            return damaged(png);
        }

        bool is_header = memcmp(name, "IHDR", 4) == 0;

        if (is_header != (at == SIGNATURE_SIZE)) { /* it comes first, and once */
            return damaged(png);
        }

        if (is_header && !read_header(png, body, length)) {
            return false;
        }

        if (memcmp(name, "PLTE", 4) == 0 && !check_palette(png, body, length, rgb)) {
            return false;
        }

        if (memcmp(name, "IDAT", 4) == 0 && !add_packed(png, body, length)) {
            return false;
        }

        if (memcmp(name, "IEND", 4) == 0) {
            break;
        }

        at += length + CHUNK_EXTRA;
    }

    if (png->color_count == 0) {
        return fail(png, "it has no palette");
    }

    return png->packed != NULL || damaged(png);
}

static uint8_t paeth(int left, int above, int corner)
{
    int guess = left + above - corner;
    int to_left = abs(guess - left), to_above = abs(guess - above), to_corner = abs(guess - corner);

    if (to_left <= to_above && to_left <= to_corner) {
        return (uint8_t)left;
    }

    return (uint8_t)(to_above <= to_corner ? above : corner);
}

/* Undoes a row's filter in place. above is the row before it, already undone, or NULL. A pixel is a byte or less, so
 * its left neighbour is always the byte before. */
static bool undo_filter(uint8_t *row, const uint8_t *above, size_t size, int filter)
{
    if (filter >= FILTER_COUNT) {
        return false;
    }

    if (filter == 0) {
        return true; /* as in the files we write */
    }

    for (size_t x = 0; x < size; x++) {
        int left = x > 0 ? row[x - 1] : 0;
        int up = above != NULL ? above[x] : 0;
        int corner = x > 0 && above != NULL ? above[x - 1] : 0;
        int guesses[FILTER_COUNT];

        guesses[0] = 0;
        guesses[1] = left;
        guesses[2] = up;
        guesses[3] = (left + up) / 2;
        guesses[4] = paeth(left, up, corner);
        row[x] = (uint8_t)(row[x] + guesses[filter]);
    }

    return true;
}

static bool unpack_rows(png_t *png, uint8_t *rows, size_t stride, uint8_t *pixels)
{
    size_t expected = stride * (size_t)png->height;
    int mask = (1 << png->depth) - 1;

    if (stbi_zlib_decode_buffer((char *)rows, (int)expected, (const char *)png->packed, (int)png->packed_size) !=
        (int)expected) {
        return damaged(png);
    }

    for (int y = 0; y < png->height; y++) {
        uint8_t *row = rows + (size_t)y * stride;

        if (!undo_filter(row + 1, y > 0 ? row - stride + 1 : NULL, stride - 1, row[0])) {
            return damaged(png);
        }

        for (int x = 0; x < png->width; x++) {
            int bit = x * png->depth;
            int number = row[1 + bit / 8] >> (8 - png->depth - bit % 8) & mask;

            if (number >= png->color_count) {
                return fail(png, "a pixel has a colour number that its palette does not have");
            }

            *pixels++ = (uint8_t)number;
        }
    }

    return true;
}

static bool unpack(png_t *png, image_t *image)
{
    size_t stride = 1 + ((size_t)png->width * (size_t)png->depth + 7) / 8;
    uint8_t *rows = malloc(stride * (size_t)png->height);
    uint8_t *pixels = malloc((size_t)png->width * (size_t)png->height);
    bool ok = rows != NULL && pixels != NULL ? unpack_rows(png, rows, stride, pixels) : fail(png, "not enough memory");

    free(rows);

    if (!ok) {
        free(pixels);
        return false;
    }

    image->pixels = pixels;
    image->width = png->width;
    image->height = png->height;
    return true;
}

/* NULL if it cannot be read; an empty file is not NULL. */
static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = NULL;

    if (file == NULL) {
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) == 0) {
        long length = ftell(file);

        if (length >= 0 && fseek(file, 0, SEEK_SET) == 0) {
            data = malloc((size_t)length + 1);

            if (data != NULL && fread(data, 1, (size_t)length, file) != (size_t)length) {
                free(data);
                data = NULL;
            }

            *size = (size_t)length;
        }
    }

    fclose(file);
    return data;
}

bool indexed_png_load(image_t *image, const char *path, const uint8_t rgb[256][3], char *error, size_t error_size)
{
    char problem[160] = "";
    size_t size = 0;
    png_t png;

    memset(image, 0, sizeof *image);
    memset(&png, 0, sizeof png);
    png.problem = problem;
    png.problem_size = sizeof problem;

    uint8_t *data = read_file(path, &size);

    if (data == NULL) {
        snprintf(error, error_size, "%s: cannot open it", path);
        return false;
    }

    bool ok = read_chunks(&png, data, size, rgb) && unpack(&png, image);

    free(data);
    free(png.packed);

    if (!ok) {
        snprintf(error, error_size, "%s: %s", path, problem);
    }

    return ok;
}
