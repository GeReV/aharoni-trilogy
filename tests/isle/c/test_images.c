/* The recoloured pictures, with the made-up art of tests/isle/tools/make_fixture.py: there a picture is 16x16 pixels, and
 * colour n is at n % 16, n / 16. */
#include <stdio.h>
#include <string.h>

#include "isle/render/images.h"
#include "tests/common/check.h"

enum {
    PLAYER_DRAGON = FIRST_DRAGON_IMAGE,
    COMPUTER_DRAGON = FIRST_DRAGON_IMAGE + DRAGON_IMAGES,
    DRAGON_TEMPLATES = FIRST_DRAGON_IMAGE + 2 * DRAGON_IMAGES,
    FOUNTAIN = 287
};

static assets_t *assets;
static images_t images;

/* What stands where the file has this colour. */
static int at(const sprite_t *sprite, int color)
{
    return sprite->view.pixels[color / 16 * sprite->view.stride + color % 16];
}

static const sprite_t *of_set(image_set_t set, int number)
{
    return &images.map[number + (int)set * SIDE_IMAGES];
}

static bool shades(const sprite_t *sprite, int light, int middle, int dark)
{
    return at(sprite, 0x4D) == light && at(sprite, 0x22) == middle && at(sprite, 0x1C) == dark;
}

static bool as_in_the_file(const sprite_t *sprite)
{
    for (int i = 0; i < 256; i++) {
        if (at(sprite, i) != i) {
            return false;
        }
    }

    return true;
}

static void begin(void)
{
    char error[200];

    images_free(&images);
    CHECK(images_init(&images, assets, error, sizeof error));
}

static void the_start(void)
{
    begin();
    CHECK(images.map[3].view.pixels == assets->sheets[SHEET_MAP][3].view.pixels && images.map[3].dx == -128);
    CHECK(as_in_the_file(of_set(SET_PLAYER, 118)) && as_in_the_file(of_set(SET_TEMPLATES, 118)));
    CHECK(shades(of_set(SET_HIGHLIGHTED, 118), 0xE7, 0xE7, 0xE7));
    CHECK(shades(of_set(SET_HIGHLIGHTED, 295), 0xE7, 0xE7, 0xE7));

    for (int i = 0; i < 4; i++) {
        CHECK(at(of_set(SET_COMPUTER, 118), 0xE9 + i) == 0xFC + i);
        CHECK(at(of_set(SET_HIGHLIGHTED, 118), 0xE9 + i) == 0xE9 + i);
    }

    CHECK(at(of_set(SET_COMPUTER, 118), 0xE8) == 0xE8 && at(of_set(SET_COMPUTER, 118), 0xED) == 0xED);
    CHECK(as_in_the_file(&images.extra[0]) && as_in_the_file(&images.extra[12]));
    CHECK(shades(&images.extra[PLAYER_DRAGON], 231, 188, 145));
    CHECK(as_in_the_file(&images.extra[COMPUTER_DRAGON]) && as_in_the_file(&images.extra[DRAGON_TEMPLATES]));
    CHECK(images.extra[91].view.pixels == NULL && images.extra[95].view.pixels == NULL);
}

static void side_colors(void)
{
    static uint8_t once[256];

    begin();
    images_color_side(&images, SET_COMPUTER, 2);
    CHECK(shades(of_set(SET_COMPUTER, 118), 21, 20, 19));
    CHECK(shades(of_set(SET_COMPUTER, 295), 21, 20, 19));
    CHECK(as_in_the_file(of_set(SET_PLAYER, 118)) && as_in_the_file(of_set(SET_TEMPLATES, 118)));
    memcpy(once, of_set(SET_COMPUTER, 118)->view.pixels, sizeof once);

    images_color_side(&images, SET_COMPUTER, 0);
    CHECK(shades(of_set(SET_COMPUTER, 118), 231, 188, 145));
    images_color_side(&images, SET_COMPUTER, 2);
    CHECK(memcmp(once, of_set(SET_COMPUTER, 118)->view.pixels, sizeof once) == 0);

    images_color_side(&images, SET_PLAYER, 4);
    CHECK(shades(of_set(SET_PLAYER, 118), 102, 59, 16));
    CHECK(at(of_set(SET_PLAYER, 118), 0x4E) == 0x4E && at(of_set(SET_PLAYER, 118), 0xE9) == 0xE9);
}

static bool fountain_is(image_set_t set, int number, int first, int second, int third)
{
    const sprite_t *sprite = of_set(set, number);

    return at(sprite, 0x8E) == first && at(sprite, 0xB8) == second && at(sprite, 0xE2) == third;
}

static void variants(void)
{
    begin();

    for (int i = FOUNTAIN; i < FOUNTAIN + 5; i++) {
        CHECK(fountain_is(SET_PLAYER, i, 0x8E, 0xB8, 0xE2));
        CHECK(fountain_is(SET_COMPUTER, i, 0x25, 0x2C, 0x33));
        CHECK(fountain_is(SET_HIGHLIGHTED, i, 0x7F, 0xA4, 0xC9));
        CHECK(fountain_is(SET_TEMPLATES, i, 0x34, 0x58, 0x7C));
    }

    CHECK(fountain_is(SET_COMPUTER, FOUNTAIN - 1, 0x8E, 0xB8, 0xE2));
    CHECK(fountain_is(SET_COMPUTER, FOUNTAIN + 5, 0x8E, 0xB8, 0xE2));
}

static bool dragon_is(int number, const int expected[5])
{
    static const uint8_t keys[5] = {0x4B, 0x20, 0x19, 0xB1, 0x86};

    for (int i = 0; i < 5; i++) {
        if (at(&images.extra[number], keys[i]) != expected[i]) {
            return false;
        }
    }

    return true;
}

static void dragon_colors(void)
{
    static const int player[5] = {21, 20, 19, 177, 134}, computer[5] = {124, 88, 52, 177, 134};

    begin();
    CHECK(dragon_is(PLAYER_DRAGON, player) && dragon_is(PLAYER_DRAGON + 25, player));
    images_color_dragon(&images, 0, 3);
    images_color_dragon(&images, 1, 1);
    CHECK(dragon_is(PLAYER_DRAGON, player) && shades(&images.extra[PLAYER_DRAGON], 196, 160, 124));
    CHECK(dragon_is(COMPUTER_DRAGON, computer) && shades(&images.extra[COMPUTER_DRAGON], 201, 164, 127));
    CHECK(dragon_is(COMPUTER_DRAGON + 25, computer));
}

/* Its template is where the extra groups go. */
static void the_last_dragon_picture(void)
{
    begin();
    images_load_extra(&images, assets, EXTRA_ISLAND);
    images_color_dragon(&images, 0, 2);
    images_color_dragon(&images, 1, 2);
    CHECK(shades(&images.extra[37], 21, 20, 19) && shades(&images.extra[38], 231, 188, 145));
    CHECK(shades(&images.extra[63], 21, 20, 19) && as_in_the_file(&images.extra[64]));
}

static void the_assets_do_not_change(void)
{
    begin();
    images_color_side(&images, SET_PLAYER, 1);
    images_color_side(&images, SET_COMPUTER, 2);
    images_color_dragon(&images, 0, 3);
    images_color_dragon(&images, 1, 4);

    for (int i = 0; i < SHEET_COUNT; i++) {
        CHECK(as_in_the_file(&assets->sheets[i][sheet_infos[i].sprite_count - 1]));
    }
}

static void edited_art(void)
{
    begin();
    images_color_side(&images, SET_COMPUTER, 2);

    const sprite_t *plain = of_set(SET_COMPUTER, 138), *large = of_set(SET_COMPUTER, 139);
    CHECK(plain->view.width == 16 && plain->view.height == 1);
    CHECK(plain->view.pixels[0] == 0x80 && plain->view.pixels[15] == 0x8F);
    CHECK(plain->view.pixels != assets->sheets[SHEET_UNITS][20].view.pixels);
    CHECK(large->view.width == 16 && large->view.height == 16 && large->box_w == 8 && large->box_h == 4);
    CHECK(shades(large, 21, 20, 19) && at(large, 0xFF) == 0xFF);
}

static void has_loaded(int count)
{
    for (int i = 0; i < EXTRA_COUNT - FIRST_LOADED; i++) {
        CHECK((images.extra[FIRST_LOADED + i].view.pixels != NULL) == (i < count));
    }
}

static void extra_groups(void)
{
    begin();
    images_load_extra(&images, assets, EXTRA_NEW_GAME);
    has_loaded(6);
    images_load_extra(&images, assets, EXTRA_TITLE);
    has_loaded(5);
    CHECK(images.extra[FIRST_LOADED].view.pixels == assets->sheets[SHEET_TITLE][0].view.pixels);
    images_load_extra(&images, assets, EXTRA_ISLAND);
    has_loaded(3);
}

int main(void)
{
    char error[512];

    assets = assets_load("fixtures/valid", error, sizeof error);

    if (assets == NULL) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }

    the_start();
    side_colors();
    variants();
    dragon_colors();
    the_last_dragon_picture();
    the_assets_do_not_change();
    edited_art();
    extra_groups();
    images_free(&images);
    assets_free(assets);
    return check_result();
}
