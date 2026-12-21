/* colors.h: the VGA's 256 colours as the original sets them, and the palette of the art's image files. */
#ifndef SKATE_RENDER_COLORS_H
#define SKATE_RENDER_COLORS_H

#include <stdint.h>

/* Red, green and blue go from 0 to 63, as in the VGA. */
typedef struct colors {
    uint8_t shown[256][3];
    uint8_t saved[256][3]; /* vga_SavedPal: what fades start from and return to */
} colors_t;

/* As eng_InitGame leaves them. */
void colors_init(colors_t *colors);

/* vga_SetDacColor, SKATE 1ab3:17f6 */
void colors_set(colors_t *colors, uint8_t index, uint8_t r, uint8_t g, uint8_t b);

/* The background of a level, colour 1. It shows with the next fade. eng_SetBgColor, SKATE 1c62:0cf0 */
void colors_set_background(colors_t *colors, uint8_t r, uint8_t g, uint8_t b);

/* Shows first to last at level / 256 of their saved brightness. vga_SetPaletteLevel, SKATE 1ab3:19e3 */
void colors_set_level(colors_t *colors, uint8_t level, uint8_t first, uint8_t last);

/* The shown colours, from 0 to 255 as the host takes them. */
void colors_to_rgb(const colors_t *colors, uint8_t rgb[256][3]);

/* The palette of every image file: the game's colours, with a typical background, and the greys of the intro where the
 * game has none until then. */
void colors_for_images(uint8_t rgb[256][3]);

#endif
