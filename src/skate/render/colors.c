#include "skate/render/colors.h"

#include <string.h>

enum {
    CUBE_FIRST = 16, /* 6 x 6 x 6 colours */
    CUBE_LAST = 231,
    VGA_MAX = 63
};

typedef struct color_entry {
    uint8_t index;
    uint8_t rgb[3];
} color_entry_t;

static const uint8_t cube_levels[6] = {0, 15, 27, 39, 51, 63};

static const color_entry_t game_colors[] = {
    /* The game leaves these as the BIOS set them for mode 13h. */
    {0, {0, 0, 0}},
    {1, {0, 0, 42}},
    {2, {0, 42, 0}},
    {13, {63, 21, 63}},
    {14, {63, 63, 21}},
    {15, {63, 63, 63}},
    {0xF2, {11, 16, 13}},
    {0xF3, {11, 16, 15}},
    {0xF4, {11, 16, 16}},
    {0xF5, {11, 15, 16}},
    {0xF6, {11, 13, 16}},
    {0xF7, {11, 12, 16}},
    /* fnt_SetUiPalette, SKATE 1db6:02be */
    {3, {63, 48, 0}},
    {4, {63, 0, 0}},
    {5, {0, 33, 0}},
    {6, {0, 48, 0}},
    {7, {0, 63, 0}},
    {8, {32, 63, 32}},
    {9, {48, 0, 0}},
    {10, {63, 0, 0}},
    {11, {63, 32, 32}},
    {12, {63, 63, 63}},
    /* vga_SetWarmRampPalette, SKATE 1ab3:183d */
    {0xE8, {63, 53, 43}},
    {0xE9, {63, 43, 33}},
    {0xEA, {56, 36, 26}},
    {0xEB, {49, 29, 19}},
    {0xEC, {42, 22, 12}},
    /* vga_SetColorCubePalette, SKATE 1ab3:1892 */
    {0xED, {0, 60, 60}},
    {0xEE, {0, 55, 55}},
    {0xEF, {0, 40, 40}},
    {0xF0, {0, 35, 35}},
    {0xF1, {0, 30, 30}},
};

/* A sky as in the first levels, and what the intro sets. */
static const color_entry_t image_colors[] = {
    {1, {15, 15, 63}}, {0xF2, {40, 40, 45}}, {0xF3, {33, 33, 38}}, {0xF4, {26, 26, 31}}, {0xF5, {15, 15, 20}},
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

    for (int i = CUBE_FIRST; i <= CUBE_LAST; i++) {
        int c = i - CUBE_FIRST;
        colors_set(colors, (uint8_t)i, cube_levels[c % 6], cube_levels[c / 6 % 6], cube_levels[c / 36]);
    }

    set_entries(colors, game_colors, sizeof game_colors / sizeof game_colors[0]);
    memcpy(colors->saved, colors->shown, sizeof colors->saved); /* vga_SavePalette, SKATE 1ab3:1a98 */
}

void colors_set(colors_t *colors, uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    colors->shown[index][0] = r;
    colors->shown[index][1] = g;
    colors->shown[index][2] = b;
}

void colors_set_background(colors_t *colors, uint8_t r, uint8_t g, uint8_t b)
{
    colors->saved[1][0] = r;
    colors->saved[1][1] = g;
    colors->saved[1][2] = b;
}

void colors_set_level(colors_t *colors, uint8_t level, uint8_t first, uint8_t last)
{
    for (int i = first; i <= last; i++) {
        for (int part = 0; part < 3; part++) {
            colors->shown[i][part] = (uint8_t)(colors->saved[i][part] * level >> 8);
        }
    }
}

void colors_to_rgb(const colors_t *colors, uint8_t rgb[256][3])
{
    for (int i = 0; i < 256; i++) {
        for (int part = 0; part < 3; part++) {
            rgb[i][part] = (uint8_t)(colors->shown[i][part] * 255 / VGA_MAX);
        }
    }
}

void colors_for_images(uint8_t rgb[256][3])
{
    colors_t colors;

    colors_init(&colors);
    set_entries(&colors, image_colors, sizeof image_colors / sizeof image_colors[0]);
    colors_to_rgb(&colors, rgb);
}
