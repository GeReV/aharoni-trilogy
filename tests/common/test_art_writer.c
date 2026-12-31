/* test_art_writer: the files of an art folder. */
#include "common/art_writer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/read_file.h"
#include "host/files.h"
#include "tests/common/check.h"

#define ROOT "t_art_writer"

static char error[1024];
static const art_writer_t writer = {ROOT, error, sizeof error};
static uint8_t colors[256][3];

static bool has_text(const char *path, const char *text)
{
    size_t size = 0;
    uint8_t *found = read_file(path, &size);
    bool same = found != NULL && size == strlen(text) && memcmp(found, text, size) == 0;

    free(found);
    return same;
}

/* The VGA's order: every 4th column of all rows, then those from the next column on. */
static void test_unpack(void)
{
    static const uint8_t planar[] = {10, 14, 20, 24, 11, 15, 21, 25, 12, 16, 22, 26, 13, 17, 23, 27};
    static const uint8_t rows[] = {10, 11, 12, 13, 14, 15, 16, 17, 20, 21, 22, 23, 24, 25, 26, 27};
    static const uint8_t odd_planar[] = {1, 5, 2, 3, 4}; /* 5 pixels wide */
    static const uint8_t odd[] = {1, 2, 3, 4, 5};
    uint8_t out[2 * 10];

    memset(out, 99, sizeof out);
    planes_unpack(planar, 8, 2, out, 10);
    CHECK(memcmp(out, rows, 8) == 0 && memcmp(out + 10, rows + 8, 8) == 0 && out[8] == 99 && out[18] == 99);
    planes_unpack(odd_planar, 5, 1, out, 5);
    CHECK(memcmp(out, odd, 5) == 0);
}

static void test_canvas(void)
{
    static const uint8_t planar[] = {1, 2, 3, 4};
    const uint8_t(*palette)[3] = (const uint8_t(*)[3])colors;
    canvas_t canvas;
    image_t image;

    CHECK(!canvas_init(&writer, &canvas, 0, 5) && strcmp(error, "an image of 0x5 pixels is empty") == 0);
    CHECK(canvas_init(&writer, &canvas, 6, 2));
    canvas_put(&canvas, 2, 1, planar, 4, 1);
    CHECK(canvas_write(&writer, &canvas, "one.png", palette, 0) && canvas.pixels == NULL);
    CHECK(indexed_png_load(&image, ROOT "/one.png", palette, error, sizeof error));
    CHECK(image.width == 6 && image.height == 2 && memcmp(image.pixels, "\0\0\0\0\0\0\0\0\1\2\3\4", 12) == 0);
    image_free(&image);

    CHECK(canvas_init(&writer, &canvas, 4, 1));
    CHECK(!canvas_write(&writer, &canvas, "missing/one.png", palette, 0) && canvas.pixels == NULL && error[0] != '\0');
}

/* 16 in a row, so 17 make two rows. */
static void test_grid(void)
{
    static uint8_t tiles[17 * 4];
    const uint8_t(*palette)[3] = (const uint8_t(*)[3])colors;
    image_t image;

    memset(tiles, 7, sizeof tiles);
    memset(tiles + 16 * 4, 9, 4);
    CHECK(art_write_grid(&writer, "grid.png", tiles, 17, 4, 1, palette, -1));
    CHECK(indexed_png_load(&image, ROOT "/grid.png", palette, error, sizeof error));
    CHECK(image.width == 64 && image.height == 2);
    CHECK(image.pixels[63] == 7 && image.pixels[64] == 9 && image.pixels[67] == 9 && image.pixels[68] == 0);
    image_free(&image);
}

static void test_files(void)
{
    static const uint8_t cells[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB}; /* column by column */

    CHECK(art_write_file(&writer, "text.txt", "abc", 3) && has_text(ROOT "/text.txt", "abc"));
    CHECK(!art_write_file(&writer, "missing/text.txt", "abc", 3));
    CHECK(strcmp(error, "cannot write " ROOT "/missing/text.txt") == 0);
    CHECK(art_write_cells(&writer, "cells.txt", cells, 3, 2) && has_text(ROOT "/cells.txt", "01 45 89\n23 67 ab\n"));
    CHECK(art_make_folder(&writer, "new") && files_kind(ROOT "/new") == FILE_KIND_DIRECTORY);
    CHECK(!art_make_folder(&writer, "text.txt/new") && strcmp(error, "cannot make " ROOT "/text.txt/new") == 0);
}

static void test_manifest(void)
{
    cJSON *manifest = cJSON_CreateObject();

    cJSON_AddNumberToObject(manifest, "version", 1);
    CHECK(art_write_manifest(&writer, manifest));
    CHECK(has_text(ROOT "/manifest.jsn", "{\n\t\"version\":\t1\n}\n"));
    cJSON_Delete(manifest);
}

static void test_a_path_that_is_too_long(void)
{
    static char name[600];

    memset(name, 'x', sizeof name - 1);
    CHECK(!art_write_file(&writer, name, "abc", 3) && strstr(error, "the path is too long") != NULL);
}

int main(void)
{
    for (int i = 0; i < 256; i++) {
        colors[i][0] = (uint8_t)i;
    }

    files_remove_tree(ROOT);
    CHECK(files_make_directory(ROOT));
    test_unpack();
    test_canvas();
    test_grid();
    test_files();
    test_manifest();
    test_a_path_that_is_too_long();
    files_remove_tree(ROOT);
    return check_result();
}
