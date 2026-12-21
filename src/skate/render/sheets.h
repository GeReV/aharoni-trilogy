/* sheets.h: what is in the assets folder, for the extractor that writes it and the loader that reads it. */
#ifndef SKATE_RENDER_SHEETS_H
#define SKATE_RENDER_SHEETS_H

#define MANIFEST_NAME "manifest.jsn"
#define MANIFEST_GAME "skate"

enum {
    MANIFEST_VERSION = 1,
    LEVEL_COUNT = 8,
    MAP_INTRO = LEVEL_COUNT, /* the intro's map comes after the levels' */
    MAP_COUNT = LEVEL_COUNT + 1,
    FONT_FILE_COUNT = 2,
    GLYPH_COUNT = 123, /* from the space on: ASCII, then the Hebrew letters of code page 862 */
    TILE_SIZE = 16,
    MAX_TILES = 256,
    MAX_MAP_CELLS = 10000,
    MAX_SHEET_SPRITES = 125
};

/* One image file for each run of sprites that the original loads together. */
typedef enum sheet_id {
    SHEET_COMMON,
    SHEET_INTRO,
    SHEET_MENU,
    SHEET_LEVEL0,
    SHEET_LEVEL1,
    SHEET_LEVEL2,
    SHEET_LEVEL3,
    SHEET_LEVEL4,
    SHEET_LEVEL5,
    SHEET_LEVEL6,
    SHEET_LEVEL7,
    SHEET_COUNT
} sheet_id_t;

typedef struct sheet_info {
    const char *file;
    int sprite_count;
} sheet_info_t;

extern const sheet_info_t sheet_infos[SHEET_COUNT];

#endif
