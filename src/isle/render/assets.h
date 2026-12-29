/* assets.h: the art in memory, from the assets folder that isle/extract writes and players may edit. */
#ifndef ISLE_RENDER_ASSETS_H
#define ISLE_RENDER_ASSETS_H

#include <stddef.h>
#include <stdint.h>

#include "common/image.h"
#include "isle/render/island.h"
#include "isle/render/sheets.h"

enum {
    ASSET_IMAGE_COUNT = SHEET_COUNT + 2,
    MAX_SPRITE_W = 320,
    MAX_SPRITE_H = 240
};

typedef struct sprite {
    image_view_t view;
    int16_t dx, dy; /* added to the place where it is drawn on the map */
    /* The original picture's offsets and size, for the game's rules: an edited picture changes no rule. */
    int16_t box_dx, box_dy, box_w, box_h;
} sprite_t;

typedef struct tile_info {
    int8_t terrain; /* 0 water, 1 rock and trees, 3 sand, 4 grass */
    uint8_t first, length; /* the tiles of its animation; length 0: it stands still */
} tile_info_t;

typedef struct tile_set {
    int count;
    image_view_t tiles[MAX_TILES];
    tile_info_t infos[MAX_TILES];
} tile_set_t;

typedef struct font {
    int width, height;
    image_view_t glyphs[GLYPH_COUNT];
} font_t;

typedef struct assets {
    sprite_t *sheets[SHEET_COUNT]; /* sheet_infos[] has their lengths */
    tile_set_t tiles;
    font_t font;
    island_t islands[ISLAND_COUNT];
    /* what owns the pixels and the sprites */
    image_t images[ASSET_IMAGE_COUNT];
    int image_count;
    sprite_t *sprites;
} assets_t;

/* On failure returns NULL, and error names the file and the field. */
assets_t *assets_load(const char *directory, char *error, size_t error_size);

void assets_free(assets_t *assets);

#endif
