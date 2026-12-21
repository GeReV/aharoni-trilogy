/* assets.h: the art in memory, from the assets folder that skate/extract writes and players may edit. */
#ifndef SKATE_RENDER_ASSETS_H
#define SKATE_RENDER_ASSETS_H

#include <stddef.h>
#include <stdint.h>

#include "common/image.h"
#include "skate/render/sheets.h"

enum {
    FONT_COUNT = FONT_FILE_COUNT + 1, /* the last is the one before it in other colours */
    ASSET_IMAGE_COUNT = SHEET_COUNT + MAP_COUNT + FONT_FILE_COUNT + 1
};

typedef struct sprite {
    image_view_t view;
    int16_t dx, dy;       /* added to the place where it is drawn */
    int16_t box_w, box_h; /* the original picture's size, for the game's rules: an edited picture changes no rule */
} sprite_t;

typedef struct tile_attribute {
    uint8_t half[2]; /* what the tile's left and right halves are to the player */
    uint8_t anim_base, anim_count;
} tile_attribute_t;

typedef struct tile_set {
    int count;
    image_view_t tiles[MAX_TILES];
    tile_attribute_t attributes[MAX_TILES];
} tile_set_t;

typedef struct tile_map {
    int width, height;
    uint8_t cells[MAX_MAP_CELLS]; /* column by column, as in the original */
} tile_map_t;

typedef struct font {
    int width, height;
    image_view_t glyphs[GLYPH_COUNT];
} font_t;

typedef struct assets {
    sprite_t *sheets[SHEET_COUNT]; /* sheet_infos[] has their lengths */
    image_view_t panel;
    tile_set_t tile_sets[MAP_COUNT];
    tile_map_t maps[MAP_COUNT];
    font_t fonts[FONT_COUNT];
    /* what owns the pixels and the sprites */
    image_t images[ASSET_IMAGE_COUNT];
    int image_count;
    uint8_t *recolored;
    sprite_t *sprites;
} assets_t;

/* On failure returns NULL, and error names the file and the field. */
assets_t *assets_load(const char *directory, char *error, size_t error_size);

void assets_free(assets_t *assets);

#endif
