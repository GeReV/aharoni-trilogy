/* blocks.h: the blocks of the game's own files. They have no directory: the places are in the original's code. */
#ifndef SKATE_EXTRACT_BLOCKS_H
#define SKATE_EXTRACT_BLOCKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "skate/render/sheets.h"

typedef enum data_file_id {
    DATA_FILE_1,
    DATA_FILE_2,
    DATA_FILE_3,
    DATA_FILE_SONG,
    DATA_FILE_SPEAKER,
    DATA_FILE_COUNT
} data_file_id_t;

typedef struct data_file {
    uint8_t *bytes;
    size_t size;
} data_file_t;

typedef struct game_data {
    data_file_t files[DATA_FILE_COUNT];
} game_data_t;

/* Pixels in the results point into the file, and are in the VGA's order: see blocks_unpack. */
typedef struct raw_sprite {
    int dx, dy;
    int width, height;
    const uint8_t *pixels;
} raw_sprite_t;

typedef struct raw_map {
    int tile_count;
    const uint8_t *tiles;      /* TILE_SIZE x TILE_SIZE pixels each */
    const uint8_t *attributes; /* 4 bytes for each tile */
    int width, height;
    const uint8_t *cells; /* column by column */
} raw_map_t;

typedef struct raw_font {
    int width, height;
    const uint8_t *glyphs;
} raw_font_t;

/* Reads the five files. False if one is missing, or is not the one we know. */
bool blocks_load(game_data_t *data, const char *folder, char *error, size_t error_size);

void blocks_free(game_data_t *data);

/* Each of these fails if the block does not end exactly where the next one begins. */
bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size);
bool blocks_panel(const game_data_t *data, raw_sprite_t *panel, char *error, size_t error_size);
bool blocks_map(const game_data_t *data, int index, raw_map_t *map, char *error, size_t error_size);
bool blocks_font(const game_data_t *data, int index, raw_font_t *font, char *error, size_t error_size);

/* Puts pixels into rows. The file has every 4th column of all rows, from column 0, then those from column 1, and so on:
 * the VGA's four planes. */
void blocks_unpack(const uint8_t *pixels, int width, int height, uint8_t *out, int stride);

#endif
