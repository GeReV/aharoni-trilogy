/* sheets.h: what is in the assets folder, for the extractor that writes it and the loader that reads it. */
#ifndef ISLE_RENDER_SHEETS_H
#define ISLE_RENDER_SHEETS_H

#include "isle/render/colors.h"

#define MANIFEST_GAME "isle"

enum {
    MANIFEST_VERSION = 1,
    ISLAND_COUNT = 10,
    TILE_SIZE = 16,
    TILE_COUNT = 219,
    MAX_TILES = 256,
    MAX_MAP_CELLS = 6000,
    MAX_OBJECTS = 500,
    GLYPH_COUNT = 128, /* from the space on, with the Hebrew letters of code page 862 */
    GLYPH_SIZE = 8,
    MAX_SHEET_SPRITES = 178,
    IMAGE_COUNT = 830 /* in the original's table: the map's pictures, then four sets of the units */
};

/* One image file for each group of pictures that belong together and have one palette. */
typedef enum sheet_id {
    SHEET_MAP, /* what is the same for both sides */
    SHEET_UNITS, /* one side's units, fountains and flags */
    SHEET_SCENES, /* ship, clouds, the dragons' heads and the sun: only on story screens */
    SHEET_WINDOW, /* corners of a window */
    SHEET_DRAGON, /* a shadow, then a dragon */
    SHEET_NEW_GAME,
    SHEET_TITLE,
    SHEET_BAR, /* a purse, a coin, and the bar below the map */
    SHEET_COUNT
} sheet_id_t;

typedef struct sheet_info {
    const char *file;
    int sprite_count;
    image_palette_t palette;
} sheet_info_t;

extern const sheet_info_t sheet_infos[SHEET_COUNT];

/* Width and height in cells. */
extern const int island_sizes[ISLAND_COUNT][2];

#endif
