/* blocks.h: the blocks of the game's own files. They have no directory: the places are in the original's code. */
#ifndef ISLE_EXTRACT_BLOCKS_H
#define ISLE_EXTRACT_BLOCKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "isle/render/sheets.h"

enum {
    OBJECT_BYTES = 44,
    SIDE_BYTES = 44,
    TILE_ENTRY_BYTES = 3
};

typedef enum data_file_id {
    DATA_FILE_IMAGES,
    DATA_FILE_IMAGE2,
    DATA_FILE_EARTH,
    DATA_FILE_TERA,
    DATA_FILE_FONT,
    DATA_FILE_MUSIC,
    DATA_FILE_COUNT
} data_file_id_t;

typedef struct data_file {
    uint8_t *bytes;
    size_t size;
} data_file_t;

typedef struct game_data {
    data_file_t files[DATA_FILE_COUNT];
} game_data_t;

/* What the results point to is in the file. Pixels are in the VGA's order: see blocks_unpack. */
typedef struct raw_sprite {
    int dx, dy;
    int width, height;
    const uint8_t *pixels;
} raw_sprite_t;

typedef struct raw_tiles {
    int count;
    const uint8_t *pixels; /* TILE_SIZE x TILE_SIZE each */
    const uint8_t *table; /* TILE_ENTRY_BYTES each */
} raw_tiles_t;

typedef struct raw_island {
    int width, height;
    const uint8_t *cells; /* column by column */
    int object_count;
    const uint8_t *objects; /* OBJECT_BYTES each */
    const uint8_t *sides; /* two of SIDE_BYTES */
} raw_island_t;

/* Reads the six files. False if one is missing, or is not the one we know. */
bool blocks_load(game_data_t *data, const char *folder, char *error, size_t error_size);

void blocks_free(game_data_t *data);

/* Each of these fails if the block does not end exactly where the next one begins. */
bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size);
bool blocks_tiles(const game_data_t *data, raw_tiles_t *tiles, char *error, size_t error_size);
bool blocks_island(const game_data_t *data, int index, raw_island_t *island, char *error, size_t error_size);

/* GLYPH_COUNT characters of GLYPH_SIZE x GLYPH_SIZE pixels. */
bool blocks_font(const game_data_t *data, const uint8_t **glyphs, char *error, size_t error_size);

/* Little-endian, signed. */
int blocks_word(const uint8_t *bytes);
int blocks_signed_byte(uint8_t byte);

/* Puts pixels into rows. The file has every 4th column of all rows, from column 0, then those from column 1, and so on:
 * the VGA's four planes. */
void blocks_unpack(const uint8_t *pixels, int width, int height, uint8_t *out, int stride);

#endif
