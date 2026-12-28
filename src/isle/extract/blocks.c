#include "isle/extract/blocks.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/read_file.h"
#include "common/sha256.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_NAME_LENGTH = 16,
    PLANES = 4,
    TILE_BYTES = TILE_SIZE * TILE_SIZE,
    GLYPH_BYTES = GLYPH_SIZE * GLYPH_SIZE,
    MAX_WIDTH = 320,
    MAX_HEIGHT = 240,
    MAX_GROUP_SPRITES = 296
};

typedef struct known_file {
    const char *name;
    const char *sha256;
} known_file_t;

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

/* ---- the files ---- */

static bool make_path(char *path, const char *folder, const char *name, bool lower)
{
    char file[MAX_NAME_LENGTH];
    size_t length = strlen(name);

    for (size_t i = 0; i <= length; i++) {
        file[i] = (char)(lower ? tolower((unsigned char)name[i]) : name[i]);
    }

    int used = snprintf(path, MAX_PATH_LENGTH, "%s/%s", folder, file);
    return used > 0 && used < MAX_PATH_LENGTH;
}

static bool load_file(data_file_t *file, const known_file_t *known, const char *folder, char *error, size_t error_size)
{
    char path[MAX_PATH_LENGTH];
    uint8_t digest[32];
    char hex[65];

    for (int lower = 0; lower < 2 && file->bytes == NULL; lower++) {
        if (!make_path(path, folder, known->name, lower == 1)) {
            snprintf(error, error_size, "%s: the path is too long", folder);
            return false;
        }

        file->bytes = read_file(path, &file->size);
    }

    if (file->bytes == NULL) {
        snprintf(error, error_size, "cannot read %s in %s", known->name, folder);
        return false;
    }

    sha256(file->bytes, file->size, digest);
    sha256_hex(digest, hex);

    if (strcmp(hex, known->sha256) != 0) {
        snprintf(error, error_size, "%s is not the %s this game knows: sha256 %s, expected %s", path, known->name, hex,
                 known->sha256);
        return false;
    }

    return true;
}

bool blocks_load(game_data_t *data, const char *folder, char *error, size_t error_size)
{
    memset(data, 0, sizeof *data);

    for (int i = 0; i < DATA_FILE_COUNT; i++) {
        if (!load_file(&data->files[i], &known_files[i], folder, error, error_size)) {
            blocks_free(data);
            return false;
        }
    }

    return true;
}

void blocks_free(game_data_t *data)
{
    for (int i = 0; i < DATA_FILE_COUNT; i++) {
        free(data->files[i].bytes);
        data->files[i].bytes = NULL;
    }
}

/* ---- reading a block ---- */

typedef struct reader {
    const char *file;
    const uint8_t *bytes;
    size_t at, end;
    char *error;
    size_t error_size;
} reader_t;

static bool open_block(reader_t *reader, const game_data_t *data, const place_t *place, char *error, size_t error_size)
{
    const data_file_t *file = &data->files[place->file];

    reader->file = known_files[place->file].name;
    reader->bytes = file->bytes;
    reader->at = place->start;
    reader->end = place->end;
    reader->error = error;
    reader->error_size = error_size;

    if (place->end > file->size) {
        snprintf(error, error_size, "%s is too short: %lu bytes", reader->file, (unsigned long)file->size);
        return false;
    }

    return true;
}

static bool fail(reader_t *reader, const char *problem)
{
    snprintf(reader->error, reader->error_size, "%s: %s at %05lX", reader->file, problem, (unsigned long)reader->at);
    return false;
}

/* The next size bytes, or NULL. */
static const uint8_t *take(reader_t *reader, size_t size)
{
    if (size > reader->end - reader->at) {
        fail(reader, "a block is longer than its place");
        return NULL;
    }

    const uint8_t *bytes = reader->bytes + reader->at;
    reader->at += size;
    return bytes;
}

static bool finish(reader_t *reader)
{
    return reader->at == reader->end || fail(reader, "a block ends too early");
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
static bool read_sprite(reader_t *reader, raw_sprite_t *sprite)
{
    const uint8_t *header = take(reader, 6);

    if (header == NULL) {
        return false;
    }

    sprite->dx = blocks_signed_byte(header[0]);
    sprite->dy = blocks_signed_byte(header[1]);
    sprite->width = blocks_word(header + 2);
    sprite->height = blocks_word(header + 4);

    if (sprite->width < PLANES || sprite->width > MAX_WIDTH || sprite->width % PLANES != 0 || sprite->height < 1 ||
        sprite->height > MAX_HEIGHT) {
        return fail(reader, "an image has an impossible size");
    }

    sprite->pixels = take(reader, (size_t)sprite->width * (size_t)sprite->height);
    return sprite->pixels != NULL;
}

bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size)
{
    static raw_sprite_t all[MAX_GROUP_SPRITES];
    const selection_t *selection = &selections[sheet];
    const group_t *group = &groups[selection->group];
    reader_t reader;

    if (!open_block(&reader, data, &group->place, error, error_size)) {
        return false;
    }

    for (int i = 0; i < group->count; i++) {
        if (!read_sprite(&reader, &all[i])) {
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

    return finish(&reader);
}

/* eng_LoadTiles, ISLE 1f50:2455 */
bool blocks_tiles(const game_data_t *data, raw_tiles_t *tiles, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &tiles_place, error, error_size)) {
        return false;
    }

    const uint8_t *count = take(&reader, 1);

    if (count == NULL) {
        return false;
    }

    tiles->count = *count;
    tiles->pixels = take(&reader, (size_t)TILE_BYTES * *count);

    if (tiles->pixels == NULL) {
        return false;
    }

    tiles->table = take(&reader, (size_t)TILE_ENTRY_BYTES * *count);
    return tiles->table != NULL && finish(&reader);
}

/* eng_LoadIsland, ISLE 1f50:2549 */
bool blocks_island(const game_data_t *data, int index, raw_island_t *island, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &island_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *size = take(&reader, 4);

    if (size == NULL) {
        return false;
    }

    island->width = blocks_word(size);
    island->height = blocks_word(size + 2);

    if (island->width != island_sizes[index][0] || island->height != island_sizes[index][1]) {
        return fail(&reader, "an island has another size");
    }

    island->cells = take(&reader, (size_t)island->width * (size_t)island->height);

    if (island->cells == NULL) {
        return false;
    }

    const uint8_t *count = take(&reader, 2);

    if (count == NULL) {
        return false;
    }

    island->object_count = blocks_word(count);

    if (island->object_count < 0 || island->object_count > MAX_OBJECTS) {
        return fail(&reader, "an island has too many objects");
    }

    island->objects = take(&reader, (size_t)OBJECT_BYTES * (size_t)island->object_count);

    if (island->objects == NULL) {
        return false;
    }

    island->sides = take(&reader, (size_t)2 * SIDE_BYTES);
    return island->sides != NULL && finish(&reader);
}

/* eng_LoadFont, ISLE 1f50:30b5 */
bool blocks_font(const game_data_t *data, const uint8_t **glyphs, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &font_place, error, error_size)) {
        return false;
    }

    const uint8_t *size = take(&reader, 4);

    if (size == NULL) {
        return false;
    }

    if (blocks_word(size) != GLYPH_SIZE || blocks_word(size + 2) != GLYPH_SIZE) {
        return fail(&reader, "the font has another size");
    }

    *glyphs = take(&reader, (size_t)GLYPH_COUNT * GLYPH_BYTES);
    return *glyphs != NULL && finish(&reader);
}

void blocks_unpack(const uint8_t *pixels, int width, int height, uint8_t *out, int stride)
{
    for (int plane = 0; plane < PLANES; plane++) {
        for (int y = 0; y < height; y++) {
            for (int x = plane; x < width; x += PLANES) {
                out[(size_t)y * (size_t)stride + (size_t)x] = *pixels++;
            }
        }
    }
}
