#include "isle/render/colors.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

enum {
    CUBE_FIRST = 16, /* 6 x 6 x 6 colours */
    CUBE_LAST = 231,
    RAMP_LENGTH = 64,
    SKY_FIRST = 16,
    SEA_FIRST = 80,
    VGA_MAX = 63
};

typedef struct color_entry {
    uint8_t index;
    uint8_t rgb[3];
} color_entry_t;

static const uint8_t cube_levels[6] = {0, 15, 27, 39, 51, 63};

/* The BIOS sets these for mode 13h, and the game's palette has no others in their place. */
static const color_entry_t bios_colors[] = {
    {0, {0, 0, 0}}, {1, {0, 0, 42}}, {13, {63, 21, 63}}, {14, {63, 63, 21}}, {15, {63, 63, 63}},
};

/* Those after the cube, some in place of colours of the cube. */
static const color_entry_t game_colors[] = {
    {5, {16, 16, 63}},    {6, {8, 8, 55}},      {7, {0, 0, 50}},      {8, {0, 0, 45}},      {9, {0, 45, 0}},
    {10, {0, 40, 0}},     {11, {0, 35, 0}},     {0xE3, {24, 24, 24}}, {0xE4, {33, 33, 33}}, {0xE5, {40, 40, 40}},
    {0xE6, {48, 48, 48}}, {0xE8, {63, 53, 43}}, {0xE9, {63, 43, 33}}, {0xEA, {56, 36, 26}}, {0xEB, {49, 29, 19}},
    {0xEC, {42, 22, 12}}, {0xED, {50, 40, 0}},  {0xEE, {45, 36, 0}},  {0xEF, {40, 32, 0}},  {0xF0, {35, 28, 0}},
    {0xF1, {0, 0, 63}},   {0xF2, {0, 0, 53}},   {0xF3, {0, 0, 43}},   {0xF4, {0, 0, 33}},   {0xF5, {0, 33, 63}},
    {0xF6, {5, 30, 10}},  {0xF7, {2, 25, 5}},   {0xF8, {0, 20, 0}},   {0xF9, {35, 17, 0}},  {0xFA, {30, 15, 0}},
    {0xFB, {25, 12, 0}},  {0xFC, {43, 23, 13}}, {0xFD, {36, 16, 6}},  {0xFE, {29, 9, 0}},   {0xFF, {22, 2, 0}},
};

/* Those after the sky and the sea. */
static const color_entry_t screen_colors[] = {
    {14, {0, 0, 0}},      {0x90, {63, 63, 0}},  {0x91, {59, 57, 0}},  {0x92, {55, 51, 0}},  {0x93, {51, 45, 0}},
    {0x94, {47, 39, 0}},  {0x95, {63, 63, 63}}, {0x96, {57, 57, 63}}, {0x97, {51, 51, 63}}, {0x98, {45, 45, 63}},
    {0x99, {39, 39, 63}}, {0x9A, {33, 33, 63}}, {0x9B, {63, 0, 0}},   {0x9C, {57, 0, 0}},   {0x9D, {51, 0, 0}},
    {0x9E, {45, 0, 0}},   {0x9F, {39, 0, 0}},   {0xA0, {0, 63, 0}},   {0xA1, {0, 55, 0}},   {0xA2, {0, 47, 0}},
    {0xA3, {63, 32, 16}}, {0xA4, {55, 24, 8}},  {0xA5, {47, 16, 0}},  {0xA6, {63, 48, 48}}, {0xA7, {55, 40, 40}},
    {0xA8, {47, 32, 32}}, {0xA9, {63, 0, 63}},  {0xAA, {56, 0, 56}},  {0xAB, {49, 0, 49}},  {0xAC, {42, 0, 42}},
    {0xAD, {63, 45, 10}}, {0xAE, {53, 35, 0}},  {0xAF, {43, 25, 0}},  {0xB0, {0, 0, 0}},    {0xB1, {8, 8, 8}},
    {0xB2, {16, 16, 16}}, {0xB3, {24, 24, 24}},
};

/* From light to dark. vga_ColourSchemes, ISLE 2690:00b4 */
static const uint8_t color_schemes[COLOR_SCHEME_COUNT][4][3] = {
    {{63, 32, 32}, {63, 0, 0}, {50, 0, 0}, {40, 0, 0}},       {{32, 32, 63}, {0, 0, 63}, {0, 0, 50}, {0, 0, 40}},
    {{63, 63, 32}, {63, 63, 0}, {50, 50, 0}, {0, 0, 0}},      {{0, 42, 63}, {0, 42, 63}, {0, 42, 63}, {0, 42, 63}},
    {{8, 41, 59}, {8, 37, 56}, {6, 37, 56}, {5, 37, 56}},     {{16, 40, 55}, {16, 32, 48}, {12, 32, 48}, {10, 32, 48}},
    {{24, 38, 51}, {24, 26, 40}, {18, 26, 40}, {15, 26, 40}}, {{32, 37, 47}, {32, 21, 32}, {25, 21, 32}, {20, 21, 32}},
    {{40, 36, 43}, {40, 15, 24}, {31, 15, 24}, {25, 15, 24}}, {{48, 35, 39}, {48, 10, 16}, {38, 10, 16}, {30, 10, 16}},
    {{56, 34, 35}, {56, 5, 8}, {44, 5, 8}, {35, 5, 8}},       {{63, 63, 48}, {63, 63, 0}, {63, 32, 0}, {48, 0, 0}},
};

static const uint8_t scheme_indexes[4] = {12, 2, 4, 3};

/* eng_SideColour, ISLE 2690:015c */
static const uint8_t side_first[2] = {0xE9, 0xFC};

/* The green of 26 in schemes 2 and 4 breaks the steps of 7, but it is what the game has. */
static const uint8_t side_schemes[SIDE_SCHEME_COUNT][4][3] = {
    {{63, 43, 33}, {56, 36, 26}, {49, 29, 19}, {42, 22, 12}}, {{43, 23, 13}, {36, 16, 6}, {29, 9, 0}, {22, 2, 0}},
    {{63, 23, 13}, {56, 26, 6}, {49, 9, 0}, {42, 2, 0}},      {{63, 50, 0}, {56, 44, 0}, {47, 37, 0}, {38, 30, 0}},
    {{13, 23, 63}, {6, 26, 56}, {0, 9, 49}, {0, 2, 42}},
};

static void set_entries(colors_t *colors, const color_entry_t *entries, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        colors_set(colors, entries[i].index, entries[i].rgb[0], entries[i].rgb[1], entries[i].rgb[2]);
    }
}

void colors_init(colors_t *colors)
{
    memset(colors, 0, sizeof *colors);
    set_entries(colors, bios_colors, sizeof bios_colors / sizeof bios_colors[0]);
    colors_set_game(colors);
}

void colors_set(colors_t *colors, uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    colors->parts[index][0] = r;
    colors->parts[index][1] = g;
    colors->parts[index][2] = b;
}

void colors_set_game(colors_t *colors)
{
    for (int i = CUBE_FIRST; i <= CUBE_LAST; i++) {
        int c = i - CUBE_FIRST;
        colors_set(colors, (uint8_t)i, cube_levels[c % 6], cube_levels[c / 6 % 6], cube_levels[c / 36]);
    }

    set_entries(colors, game_colors, sizeof game_colors / sizeof game_colors[0]);
    colors_set_scheme(colors, 0);
}

void colors_set_screen(colors_t *colors)
{
    for (int i = 0; i < RAMP_LENGTH; i++) {
        colors_set(colors, (uint8_t)(SKY_FIRST + i), 0, (uint8_t)((95 - i) * 63 / 95), 63);
        colors_set(colors, (uint8_t)(SEA_FIRST + i), 0, 0, (uint8_t)(i * 2 / 3 + 21));
    }

    set_entries(colors, screen_colors, sizeof screen_colors / sizeof screen_colors[0]);
}

void colors_set_scheme(colors_t *colors, int scheme)
{
    assert(scheme >= 0 && scheme < COLOR_SCHEME_COUNT);

    for (int i = 0; i < 4; i++) {
        const uint8_t *shade = color_schemes[scheme][i];
        colors_set(colors, scheme_indexes[i], shade[0], shade[1], shade[2]);
    }
}

void colors_set_side(colors_t *colors, int side, int scheme)
{
    assert(side >= 0 && side < 2 && scheme >= 0 && scheme < SIDE_SCHEME_COUNT);

    for (int i = 0; i < 4; i++) {
        const uint8_t *shade = side_schemes[scheme][i];
        colors_set(colors, (uint8_t)(side_first[side] + i), shade[0], shade[1], shade[2]);
    }
}

void colors_to_rgb(const colors_t *colors, uint8_t rgb[256][3])
{
    for (int i = 0; i < 256; i++) {
        for (int part = 0; part < 3; part++) {
            rgb[i][part] = (uint8_t)(colors->parts[i][part] * 255 / VGA_MAX);
        }
    }
}

void colors_for_images(image_palette_t palette, uint8_t rgb[256][3])
{
    colors_t colors;

    colors_init(&colors);

    if (palette == PALETTE_SCREEN) {
        colors_set_screen(&colors);
    }

    colors_to_rgb(&colors, rgb);
}
