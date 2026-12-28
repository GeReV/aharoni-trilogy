/* images.h: the original's two tables of pictures. The map's has the units four times over, in the colours of each side. */
#ifndef ISLE_RENDER_IMAGES_H
#define ISLE_RENDER_IMAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "isle/render/assets.h"

/* The numbers of pictures are the original's: objects have them, and so do the rules. */
enum {
    FIRST_SIDE_IMAGE = 118,
    SIDE_IMAGES = 178,
    FIRST_FLAG = 292,
    FIRST_DRAGON_IMAGE = 13, /* in the other table: the player's, the computer's and the templates */
    DRAGON_IMAGES = 26,
    FIRST_LOADED = 90,
    EXTRA_COUNT = 96,
    FLAG_COLORS = 6 /* 0 to 4 for the sides, 5 for highlighted units */
};

/* The sets of side images, SIDE_IMAGES each, from FIRST_SIDE_IMAGE on. */
typedef enum image_set {
    SET_PLAYER,
    SET_COMPUTER,
    SET_HIGHLIGHTED,
    SET_TEMPLATES,
    SET_COUNT
} image_set_t;

/* What the original loads when it needs it, always to the same place. */
typedef enum extra_group {
    EXTRA_NEW_GAME,
    EXTRA_TITLE,
    EXTRA_ISLAND
} extra_group_t;

typedef struct images {
    sprite_t map[IMAGE_COUNT];
    sprite_t extra[EXTRA_COUNT]; /* a place without a picture has no pixels: view.pixels == NULL */
    uint8_t *pixels; /* of the pictures that were copied; the others are the art's own */
    bool extra_loaded;
} images_t;

/* The light, the middle and the dark shade of each flag colour. eng_ColourShades, ISLE 2690:014a */
extern const uint8_t color_shades[FLAG_COLORS][3];

/* As the start of the program leaves them, ISLE 1000:c193. The art must stay as long as the images. False after filling
 * error if there is not enough memory. */
bool images_init(images_t *images, const assets_t *assets, char *error, size_t error_size);

void images_free(images_t *images);

/* Puts a group at FIRST_LOADED, in place of the one before it. eng_LoadExtraImages, ISLE 1f50:2f6a */
void images_load_extra(images_t *images, const assets_t *assets, extra_group_t group);

/* Paints the flags and clothes of a set. eng_ColourSide, ISLE 1f50:28c9 */
void images_color_side(images_t *images, image_set_t set, uint8_t color);

/* Paints the dragon of side 0 or 1, and the clothes of its rider in a flag colour. eng_ColourDragon, ISLE 1f50:29f6 */
void images_color_dragon(images_t *images, int side, uint8_t color);

#endif
