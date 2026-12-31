#include "isle/extract/blocks.h"

enum {
    PLANES = 4,
    TILE_BYTES = TILE_SIZE * TILE_SIZE,
    GLYPH_BYTES = GLYPH_SIZE * GLYPH_SIZE,
    MAX_WIDTH = 320,
    MAX_HEIGHT = 240,
    MAX_GROUP_SPRITES = 296
};

static const known_file_t known_files[DATA_FILE_COUNT] = {
    {"IMAGES.RSC", "0ec95d65b67d295ba21fc001104d4a6d50df7b96a0cd64ae893394522e034be1"},
    {"IMAGE2.RSC", "9310e3509b61f6c41b6bfcb5213d10b7d92d9ef5c1b59d73b5d0dbd7f9fcd473"},
    {"EARTH.RSC", "a6657760bccaf8fdd28d43f7dc65b2ec73984da418d4d47804fc37acf900b19b"},
    {"TERA.RSC", "c749077a537f6211b3a8d27dc63b9574fa9166dabdd138ba0c817f9b0953c74b"},
    {"GSMALL.FNT", "d0ef8c470975981b6cf9d2564143c4f0b20257ab12476edbd5168dbbd28866bb"},
    {"MUSIC.MBK", "a9874ec35d2e48edc506598646c5ff65e5e21dd20536d05a9ac58fec55bf737e"},
};

typedef struct place {
    data_file_id_t file;
    size_t start, end;
} place_t;

/* Pictures that the original loads together. */
typedef struct group {
    place_t place;
    int count;
} group_t;

typedef enum group_id {
    GROUP_IMAGES,
    GROUP_START,
    GROUP_NEW_GAME,
    GROUP_TITLE,
    GROUP_BAR,
    GROUP_COUNT
} group_id_t;

static const group_t groups[GROUP_COUNT] = {
    {{DATA_FILE_IMAGES, 0, 0x14F30}, 296},    {{DATA_FILE_IMAGE2, 0, 0x358E}, 39},
    {{DATA_FILE_IMAGE2, 0x358E, 0x4252}, 6},  {{DATA_FILE_IMAGE2, 0x4252, 0xE10C}, 5},
    {{DATA_FILE_IMAGE2, 0xE10C, 0x12106}, 3},
};

/* The pictures of a sheet are in one group: number "single", if it is not negative, then all from "first" on that the
 * sheet has room for. */
typedef struct selection {
    group_id_t group;
    int single, first;
} selection_t;

static const selection_t selections[SHEET_COUNT] = {
    {GROUP_IMAGES, -1, 0}, {GROUP_IMAGES, -1, 118}, {GROUP_START, 0, 3},  {GROUP_START, -1, 1},
    {GROUP_START, -1, 12}, {GROUP_NEW_GAME, -1, 0}, {GROUP_TITLE, -1, 0}, {GROUP_BAR, -1, 0},
};

static const place_t island_places[ISLAND_COUNT] = {
    {DATA_FILE_EARTH, 0, 3386},      {DATA_FILE_EARTH, 3386, 8565},   {DATA_FILE_EARTH, 8565, 14789},
    {DATA_FILE_EARTH, 14789, 22585}, {DATA_FILE_EARTH, 22585, 30851}, {DATA_FILE_EARTH, 30851, 39131},
    {DATA_FILE_EARTH, 39131, 46867}, {DATA_FILE_EARTH, 46867, 55793}, {DATA_FILE_EARTH, 55793, 65203},
    {DATA_FILE_EARTH, 65203, 67660},
};

static const place_t tiles_place = {DATA_FILE_TERA, 0, 56722};

static const place_t font_place = {DATA_FILE_FONT, 0, 8196};

bool blocks_load(game_data_t *data, const char *folder, char *error, size_t error_size)
{
    return known_files_load(data->files, known_files, DATA_FILE_COUNT, folder, error, error_size);
}

void blocks_free(game_data_t *data)
{
    known_files_free(data->files, DATA_FILE_COUNT);
}

/* ---- reading a block ---- */

static bool
open_block(file_block_t *block, const game_data_t *data, const place_t *place, char *error, size_t error_size)
{
    return file_block_open(block, known_files[place->file].name, &data->files[place->file], place->start, place->end,
                           error, error_size);
}

int blocks_word(const uint8_t *bytes)
{
    int word = bytes[0] | bytes[1] << 8;

    return word < 0x8000 ? word : word - 0x10000;
}

int blocks_signed_byte(uint8_t byte)
{
    return byte < 128 ? byte : byte - 256;
}

/* eng_LoadImages, ISLE 1f50:2dd5 */
static bool read_sprite(file_block_t *block, raw_sprite_t *sprite)
{
    const uint8_t *header = file_block_take(block, 6);

    if (header == NULL) {
        return false;
    }

    sprite->dx = blocks_signed_byte(header[0]);
    sprite->dy = blocks_signed_byte(header[1]);
    sprite->width = blocks_word(header + 2);
    sprite->height = blocks_word(header + 4);

    if (sprite->width < PLANES || sprite->width > MAX_WIDTH || sprite->width % PLANES != 0 || sprite->height < 1 ||
        sprite->height > MAX_HEIGHT) {
        return file_block_fail(block, "an image has an impossible size");
    }

    sprite->pixels = file_block_take(block, (size_t)sprite->width * (size_t)sprite->height);
    return sprite->pixels != NULL;
}

bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size)
{
    static raw_sprite_t all[MAX_GROUP_SPRITES];
    const selection_t *selection = &selections[sheet];
    const group_t *group = &groups[selection->group];
    file_block_t block;

    if (!open_block(&block, data, &group->place, error, error_size)) {
        return false;
    }

    for (int i = 0; i < group->count; i++) {
        if (!read_sprite(&block, &all[i])) {
            return false;
        }
    }

    int used = 0;

    if (selection->single >= 0) {
        sprites[used++] = all[selection->single];
    }

    for (int i = selection->first; used < sheet_infos[sheet].sprite_count; i++) {
        sprites[used++] = all[i];
    }

    return file_block_end(&block);
}

/* eng_LoadTiles, ISLE 1f50:2455 */
bool blocks_tiles(const game_data_t *data, raw_tiles_t *tiles, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &tiles_place, error, error_size)) {
        return false;
    }

    const uint8_t *count = file_block_take(&block, 1);

    if (count == NULL) {
        return false;
    }

    tiles->count = *count;
    tiles->pixels = file_block_take(&block, (size_t)TILE_BYTES * *count);

    if (tiles->pixels == NULL) {
        return false;
    }

    tiles->table = file_block_take(&block, (size_t)TILE_ENTRY_BYTES * *count);
    return tiles->table != NULL && file_block_end(&block);
}

/* eng_LoadIsland, ISLE 1f50:2549 */
bool blocks_island(const game_data_t *data, int index, raw_island_t *island, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &island_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *size = file_block_take(&block, 4);

    if (size == NULL) {
        return false;
    }

    island->width = blocks_word(size);
    island->height = blocks_word(size + 2);

    if (island->width != island_sizes[index][0] || island->height != island_sizes[index][1]) {
        return file_block_fail(&block, "an island has another size");
    }

    island->cells = file_block_take(&block, (size_t)island->width * (size_t)island->height);

    if (island->cells == NULL) {
        return false;
    }

    const uint8_t *count = file_block_take(&block, 2);

    if (count == NULL) {
        return false;
    }

    island->object_count = blocks_word(count);

    if (island->object_count < 0 || island->object_count > MAX_OBJECTS) {
        return file_block_fail(&block, "an island has too many objects");
    }

    island->objects = file_block_take(&block, (size_t)OBJECT_BYTES * (size_t)island->object_count);

    if (island->objects == NULL) {
        return false;
    }

    island->sides = file_block_take(&block, (size_t)2 * SIDE_BYTES);
    return island->sides != NULL && file_block_end(&block);
}

/* eng_LoadFont, ISLE 1f50:30b5 */
bool blocks_font(const game_data_t *data, const uint8_t **glyphs, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &font_place, error, error_size)) {
        return false;
    }

    const uint8_t *size = file_block_take(&block, 4);

    if (size == NULL) {
        return false;
    }

    if (blocks_word(size) != GLYPH_SIZE || blocks_word(size + 2) != GLYPH_SIZE) {
        return file_block_fail(&block, "the font has another size");
    }

    *glyphs = file_block_take(&block, (size_t)GLYPH_COUNT * GLYPH_BYTES);
    return *glyphs != NULL && file_block_end(&block);
}
