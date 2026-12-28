#include <stdbool.h>
#include <string.h>

#include "isle/render/colors.h"
#include "tests/common/check.h"

static colors_t colors;

typedef struct entry {
    int index;
    uint8_t rgb[3];
} entry_t;

static bool is(int index, int r, int g, int b)
{
    const uint8_t *parts = colors.parts[index];

    return parts[0] == r && parts[1] == g && parts[2] == b;
}

static void shows(const entry_t *entries, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (!is(entries[i].index, entries[i].rgb[0], entries[i].rgb[1], entries[i].rgb[2])) {
            fprintf(stderr, "colour %02X\n", (unsigned)entries[i].index);
            CHECK(!"a colour of the palette");
        }
    }
}

static void starts_with_the_games_colors(void)
{
    /* clang-format off */
    static const entry_t expected[] = {
        {0, {0, 0, 0}},       {1, {0, 0, 42}},      {13, {63, 21, 63}},   {14, {63, 63, 21}},   {15, {63, 63, 63}},
        {2, {63, 0, 0}},      {3, {40, 0, 0}},      {4, {50, 0, 0}},      {12, {63, 32, 32}},   {5, {16, 16, 63}},
        {11, {0, 35, 0}},     {16, {0, 0, 0}},      {17, {15, 0, 0}},     {22, {0, 15, 0}},     {52, {0, 0, 15}},
        {0xE2, {0, 63, 63}},  {0xE3, {24, 24, 24}}, {0xE7, {63, 63, 63}}, {0xE8, {63, 53, 43}}, {0xE9, {63, 43, 33}},
        {0xF6, {5, 30, 10}},  {0xFC, {43, 23, 13}}, {0xFF, {22, 2, 0}},
    };
    /* clang-format on */

    colors_init(&colors);
    shows(expected, sizeof expected / sizeof expected[0]);
}

static void the_screen_palette_replaces_a_part(void)
{
    /* clang-format off */
    static const entry_t expected[] = {
        {14, {0, 0, 0}},      {16, {0, 63, 63}},    {17, {0, 62, 63}},    {79, {0, 21, 63}},    {80, {0, 0, 21}},
        {143, {0, 0, 63}},    {0x95, {63, 63, 63}}, {0x9A, {33, 33, 63}}, {0xA3, {63, 32, 16}}, {0xB3, {24, 24, 24}},
    };
    /* clang-format on */
    colors_t game;

    colors_init(&game);
    colors = game;
    colors_set_screen(&colors);
    shows(expected, sizeof expected / sizeof expected[0]);
    CHECK(memcmp(colors.parts[0xB4], game.parts[0xB4], (size_t)(256 - 0xB4) * 3) == 0);
    CHECK(memcmp(colors.parts[0], game.parts[0], (size_t)14 * 3) == 0);

    colors_set_game(&colors);
    CHECK(memcmp(colors.parts[15], game.parts[15], (size_t)(256 - 15) * 3) == 0);
    CHECK(is(14, 0, 0, 0)); /* the game does not set it back */
}

static void a_scheme_colors_the_text(void)
{
    colors_init(&colors);
    colors_set_scheme(&colors, 11);
    CHECK(is(12, 63, 63, 48) && is(2, 63, 63, 0) && is(4, 63, 32, 0) && is(3, 48, 0, 0));
}

static void a_side_has_its_own_skin(void)
{
    colors_init(&colors);
    colors_set_side(&colors, 1, 2);
    CHECK(is(0xFC, 63, 23, 13) && is(0xFD, 56, 26, 6) && is(0xFE, 49, 9, 0) && is(0xFF, 42, 2, 0));
    CHECK(is(0xE9, 63, 43, 33));
    colors_set_side(&colors, 0, 1);
    CHECK(is(0xE9, 43, 23, 13) && is(0xEC, 22, 2, 0) && is(0xFC, 63, 23, 13));
}

static void the_host_gets_0_to_255(void)
{
    static uint8_t rgb[256][3];

    colors_init(&colors);
    colors_set(&colors, 9, 63, 62, 1);
    colors_to_rgb(&colors, rgb);
    CHECK(rgb[9][0] == 255 && rgb[9][1] == 250 && rgb[9][2] == 4);
}

static void images_have_the_palette_they_are_drawn_with(void)
{
    static uint8_t image[256][3], expected[256][3];

    colors_init(&colors);
    colors_to_rgb(&colors, expected);
    colors_for_images(PALETTE_GAME, image);
    CHECK(memcmp(image, expected, sizeof image) == 0);

    colors_set_screen(&colors);
    colors_to_rgb(&colors, expected);
    colors_for_images(PALETTE_SCREEN, image);
    CHECK(memcmp(image, expected, sizeof image) == 0);
}

int main(void)
{
    starts_with_the_games_colors();
    the_screen_palette_replaces_a_part();
    a_scheme_colors_the_text();
    a_side_has_its_own_skin();
    the_host_gets_0_to_255();
    images_have_the_palette_they_are_drawn_with();
    return check_result();
}
