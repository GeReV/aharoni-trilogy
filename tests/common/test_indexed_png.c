/* PNGs that keep their colour numbers. The files in png_fixtures/ come from tests/common/make_png_fixtures.py. */
#include <stdint.h>
#include <string.h>

#include "common/indexed_png.h"
#include "tests/common/check.h"

enum {
    W = 9,
    H = 5
};

static uint8_t palette[256][3];
static char error[512];

static void make_palette(void)
{
    for (int i = 0; i < 256; i++) {
        palette[i][0] = (uint8_t)i;
        palette[i][1] = (uint8_t)(255 - i);
        palette[i][2] = (uint8_t)(i ^ 85);
    }
}

static bool load(const char *name, image_t *image)
{
    char path[100];

    snprintf(path, sizeof path, "png_fixtures/%s", name);
    error[0] = '\0';
    return indexed_png_load(image, path, palette, error, sizeof error);
}

static void good_files_keep_their_numbers(void)
{
    static const char *const names[] = {"good.png",  "filter1.png", "filter2.png", "filter3.png", "filter4.png",
                                        "mixed.png", "bits4.png",   "short.png",   "split.png"};

    for (size_t n = 0; n < sizeof names / sizeof names[0]; n++) {
        image_t image;
        bool loaded = load(names[n], &image);
        int wrong = 0;

        if (!loaded || image.width != W || image.height != H) {
            fprintf(stderr, "%s: %s\n", names[n], error);
            CHECK(!"a good file loads");
            continue;
        }

        for (int i = 0; i < W * H; i++) {
            wrong += image.pixels[i] != (i % W * 7 + i / W * 31) % 16;
        }

        if (wrong > 0) {
            fprintf(stderr, "%s: %d wrong pixels\n", names[n], wrong);
        }

        CHECK(wrong == 0);
        image_free(&image);
    }
}

static void bad_files_say_what_is_wrong(void)
{
    static const char *const bad[][2] = {
        {"rgb.png", "save it as an indexed PNG"},
        {"grey.png", "save it as an indexed PNG"},
        {"inter.png", "interlaced"},
        {"palette.png", "original palette"},
        {"palette.png", "indexed"},
        {"palette.png", "200"},
        {"beyond.png", "beyond.png"},
        {"cut.png", "cut.png"},
        {"crc.png", "damaged"},
        {"empty.png", "not a PNG"},
        {"huge.png", "size"},
        {"few.png", "damaged"},
        {"many.png", "damaged"},
        {"filter9.png", "damaged"},
        {"noplte.png", "noplte.png"},
        {"nowhere.png", "cannot open"},
    };

    for (size_t n = 0; n < sizeof bad / sizeof bad[0]; n++) {
        image_t image;
        image.pixels = palette[0];
        CHECK(!load(bad[n][0], &image));
        CHECK(image.pixels == NULL);
        CHECK_STR_CONTAINS(error, bad[n][0]);
        CHECK_STR_CONTAINS(error, bad[n][1]);
    }
}

static void what_we_write_comes_back(void)
{
    static uint8_t pixels[300 * 7];

    for (int i = 0; i < 300 * 7; i++) {
        pixels[i] = (uint8_t)(i * 5 / 3);
    }

    for (int transparent = -1; transparent <= 5; transparent += 3) {
        image_t image;
        CHECK(indexed_png_write("round.png", pixels, 300, 7, palette, transparent, error, sizeof error));
        CHECK(indexed_png_load(&image, "round.png", palette, error, sizeof error));
        CHECK(image.width == 300 && image.height == 7);
        CHECK(image.pixels != NULL && memcmp(image.pixels, pixels, sizeof pixels) == 0);
        image_free(&image);
    }

    remove("round.png");
}

static void a_file_that_cannot_be_written_is_named(void)
{
    CHECK(!indexed_png_write("no_folder/x.png", palette[0], 1, 1, palette, 0, error, sizeof error));
    CHECK_STR_CONTAINS(error, "no_folder/x.png");
}

int main(void)
{
    make_palette();
    good_files_keep_their_numbers();
    bad_files_say_what_is_wrong();
    what_we_write_comes_back();
    a_file_that_cannot_be_written_is_named();
    return check_result();
}
