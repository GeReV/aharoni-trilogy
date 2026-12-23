#include <stdbool.h>
#include <string.h>

#include "skate/render/colors.h"
#include "tests/common/check.h"

static colors_t colors;

typedef struct entry {
    int index;
    uint8_t rgb[3];
} entry_t;

static void starts_with_the_games_colors(void)
{
    /* clang-format off */
    static const entry_t expected[] = {
        {0, {0, 0, 0}},       {1, {0, 0, 42}},      {2, {0, 42, 0}},      {3, {63, 48, 0}},     {4, {63, 0, 0}},
        {5, {0, 33, 0}},      {6, {0, 48, 0}},      {7, {0, 63, 0}},      {8, {32, 63, 32}},    {9, {48, 0, 0}},
        {10, {63, 0, 0}},     {11, {63, 32, 32}},   {12, {63, 63, 63}},   {13, {63, 21, 63}},   {14, {63, 63, 21}},
        {15, {63, 63, 63}},   {16, {0, 0, 0}},      {17, {15, 0, 0}},     {18, {27, 0, 0}},     {22, {0, 15, 0}},
        {52, {0, 0, 15}},     {231, {63, 63, 63}},  {0xE8, {63, 53, 43}}, {0xE9, {63, 43, 33}}, {0xEA, {56, 36, 26}},
        {0xEB, {49, 29, 19}}, {0xEC, {42, 22, 12}}, {0xED, {0, 60, 60}},  {0xEE, {0, 55, 55}},  {0xEF, {0, 40, 40}},
        {0xF0, {0, 35, 35}},  {0xF1, {0, 30, 30}},  {0xF2, {11, 16, 13}}, {0xF3, {11, 16, 15}}, {0xF4, {11, 16, 16}},
        {0xF5, {11, 15, 16}}, {0xF6, {11, 13, 16}}, {0xF7, {11, 12, 16}}, {0xF8, {0, 0, 0}},    {0xFF, {0, 0, 0}},
    };
    /* clang-format on */

    colors_init(&colors);
    CHECK(memcmp(colors.shown, colors.saved, sizeof colors.shown) == 0);

    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        if (memcmp(colors.shown[expected[i].index], expected[i].rgb, 3) != 0) {
            fprintf(stderr, "colour %d\n", expected[i].index);
            CHECK(!"a colour of the game");
        }
    }
}

static bool is(const uint8_t color[3], int r, int g, int b)
{
    return color[0] == r && color[1] == g && color[2] == b;
}

static void a_background_waits_for_the_fade(void)
{
    colors_init(&colors);
    colors_set_background(&colors, 15, 15, 63);
    CHECK(is(colors.saved[1], 15, 15, 63));
    CHECK(is(colors.shown[1], 0, 0, 42));
}

static void a_color_can_be_set_alone(void)
{
    colors_init(&colors);
    colors_set(&colors, 0xF2, 40, 41, 45);
    CHECK(is(colors.shown[0xF2], 40, 41, 45));
    CHECK(is(colors.saved[0xF2], 11, 16, 13));
}

static void fades_end_one_step_short(void)
{
    colors_init(&colors);
    colors_set(&colors, 0, 9, 9, 9);
    colors_set_background(&colors, 15, 15, 63);
    colors_set_level(&colors, 0, 1, 236);
    CHECK(is(colors.shown[1], 0, 0, 0) && is(colors.shown[236], 0, 0, 0));
    CHECK(is(colors.shown[0], 9, 9, 9) && is(colors.shown[237], 0, 60, 60));

    colors_set_level(&colors, 252, 1, 236);
    CHECK(is(colors.shown[1], 14, 14, 62));
    CHECK(is(colors.shown[12], 62, 62, 62));
    CHECK(is(colors.shown[0], 9, 9, 9) && is(colors.shown[237], 0, 60, 60));
}

static void the_host_gets_0_to_255(void)
{
    static uint8_t rgb[256][3];

    colors_init(&colors);
    colors_set(&colors, 9, 63, 62, 1);
    colors_to_rgb(&colors, rgb);
    CHECK(is(rgb[9], 255, 250, 4));
    CHECK(is(rgb[0], 0, 0, 0));
}

static void images_show_what_the_game_sets_later(void)
{
    static uint8_t images[256][3], game[256][3];

    colors_for_images(images);
    colors_init(&colors);
    colors_to_rgb(&colors, game);
    CHECK(is(images[1], 60, 60, 255));
    CHECK(is(images[0xF2], 161, 161, 182) && is(images[0xF3], 133, 133, 153));
    CHECK(is(images[0xF4], 105, 105, 125) && is(images[0xF5], 60, 60, 80));

    for (int i = 0; i < 256; i++) {
        if (i != 1 && (i < 0xF2 || i > 0xF5)) {
            CHECK(memcmp(images[i], game[i], 3) == 0);
        }
    }
}

/* Colours 15 and 0 are the mode keys' sign and its edge. No part of the game sets either. */
static void the_sign_can_be_read(void)
{
    colors_t colors;

    colors_init(&colors);

    for (int i = 0; i < 3; i++) {
        CHECK(colors.shown[15][i] >= 48 && colors.shown[0][i] <= 8);
    }
}

int main(void)
{
    the_sign_can_be_read();
    starts_with_the_games_colors();
    a_background_waits_for_the_fade();
    a_color_can_be_set_alone();
    fades_end_one_step_short();
    the_host_gets_0_to_255();
    images_show_what_the_game_sets_later();
    return check_result();
}
