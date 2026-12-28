/* colors.h: the VGA's 256 colours as the original sets them, and the palettes of the art's image files. */
#ifndef ISLE_RENDER_COLORS_H
#define ISLE_RENDER_COLORS_H

#include <stdint.h>

/* Red, green and blue go from 0 to 63, as in the VGA. */
typedef struct colors {
    uint8_t parts[256][3];
} colors_t;

/* What an image is drawn with: most with the game's colours, the story and title screens with others. */
typedef enum image_palette {
    PALETTE_GAME,
    PALETTE_SCREEN,
    PALETTE_COUNT
} image_palette_t;

enum {
    COLOR_SCHEME_COUNT = 12,
    SIDE_SCHEME_COUNT = 5
};

/* The BIOS's colours, then colors_set_game. */
void colors_init(colors_t *colors);

/* vga_SetColour, ISLE 1d56:1835 */
void colors_set(colors_t *colors, uint8_t index, uint8_t r, uint8_t g, uint8_t b);

/* Leaves colours 0, 1 and 13 to 15 as they are. vga_SetGamePalette, ISLE 1d56:19ac */
void colors_set_game(colors_t *colors);

/* For the story and title screens: sets colours 14 and 16 to B3h. vga_SetScreenPalette, ISLE 1d56:1c5c */
void colors_set_screen(colors_t *colors);

/* The text's four shades, colours 12, 2, 4 and 3 from light to dark. scheme: 0 to 11, where 4 to 10 are the steps in
 * which text fades. vga_SetColourScheme, ISLE 1d56:18b6 */
void colors_set_scheme(colors_t *colors, int scheme);

/* The skin of side 0 or 1. scheme: 0 to 4, the side's race. eng_SetSideColours, ISLE 1f50:05d9 */
void colors_set_side(colors_t *colors, int side, int scheme);

/* From 0 to 255, as the host takes them. */
void colors_to_rgb(const colors_t *colors, uint8_t rgb[256][3]);

/* The palette of an image file. */
void colors_for_images(image_palette_t palette, uint8_t rgb[256][3]);

#endif
