#include "skate/extract/blocks.h"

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
    ATTRIBUTE_BYTES = 4,
    MAX_WIDTH = 320,
    MAX_HEIGHT = 240
};

typedef struct known_file {
    const char *name;
    const char *sha256;
} known_file_t;

static const known_file_t known_files[DATA_FILE_COUNT] = {
    {"DATA1.RSC", "06d78cba7d63d51b1cfaf345a437df13802490f7de378c7bcb9e8bb77e451597"},
    {"DATA2.RSC", "9ba0c0e8ebdc658ab3cac04e74ef078ec358fca05fde9997c4e1bbb74794ad06"},
    {"DATA3.RSC", "0612f536a336839a248aacd03c96c1a42a058302cf45d21146a4ee9ca9a79a2d"},
    {"SONG.MBK", "9dcf0b5862d912be1ec1855b8fc3a60c263cb50818990d8726addf58b4030a82"},
    {"SPEAKER.MUS", "71d0a0be8adcdb0a1612a631b60df595f30f35c698eb9cea623802e6b391d2c2"},
};

typedef struct place {
    data_file_id_t file;
    size_t start, end;
} place_t;

static const place_t sheet_places[SHEET_COUNT] = {
    {DATA_FILE_1, 0x00000, 0x17882}, /* common */
    {DATA_FILE_1, 0x1BE51, 0x27FB3}, /* intro */
    {DATA_FILE_1, 0x27FB3, 0x291D7}, /* menu */
    {DATA_FILE_2, 0x02E76, 0x03822}, /* level 0 */
    {DATA_FILE_2, 0x0ED15, 0x155DD}, /* level 1 */
    {DATA_FILE_2, 0x17597, 0x1BFAB}, /* level 2 */
    {DATA_FILE_2, 0x2DC88, 0x35138}, /* level 3 */
    {DATA_FILE_3, 0x0DD9D, 0x1A0B5}, /* level 4 */
    {DATA_FILE_3, 0x24ABC, 0x2C4EA}, /* level 5 */
    {DATA_FILE_3, 0x36498, 0x3A7AE}, /* level 6 */
    {DATA_FILE_3, 0x3BE47, 0x3E233}, /* level 7 */
};

static const place_t map_places[MAP_COUNT] = {
    {DATA_FILE_2, 0x00000, 0x02E76}, /* level 0 */
    {DATA_FILE_2, 0x03822, 0x0ED15}, /* level 1 */
    {DATA_FILE_2, 0x155DD, 0x17597}, /* level 2 */
    {DATA_FILE_2, 0x1BFAB, 0x2DC88}, /* level 3 */
    {DATA_FILE_3, 0x00000, 0x0DD9D}, /* level 4 */
    {DATA_FILE_3, 0x1A0B5, 0x24ABC}, /* level 5 */
    {DATA_FILE_3, 0x2C4EA, 0x36498}, /* level 6 */
    {DATA_FILE_3, 0x3A7AE, 0x3BE47}, /* level 7 */
    {DATA_FILE_1, 0x1B488, 0x1BE51}, /* intro */
};

static const place_t panel_place = {DATA_FILE_1, 0x17882, 0x1B488};

static const place_t font_places[FONT_FILE_COUNT] = {
    {DATA_FILE_1, 0x291D7, 0x2B09B},
    {DATA_FILE_1, 0x2B09B, 0x2F5CF},
};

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

static int word_at(const uint8_t *bytes)
{
    return bytes[0] | bytes[1] << 8;
}

static int signed_byte(uint8_t byte)
{
    return byte < 128 ? byte : byte - 256;
}

static bool check_size(reader_t *reader, int width, int height)
{
    if (width < PLANES || width > MAX_WIDTH || width % PLANES != 0 || height < 1 || height > MAX_HEIGHT) {
        return fail(reader, "an image has an impossible size");
    }

    return true;
}

static bool read_sprite(reader_t *reader, raw_sprite_t *sprite)
{
    const uint8_t *header = take(reader, 6);

    if (header == NULL) {
        return false;
    }

    sprite->dx = signed_byte(header[0]);
    sprite->dy = signed_byte(header[1]);
    sprite->width = word_at(header + 2);
    sprite->height = word_at(header + 4);

    if (!check_size(reader, sprite->width, sprite->height)) {
        return false;
    }

    sprite->pixels = take(reader, (size_t)sprite->width * (size_t)sprite->height);
    return sprite->pixels != NULL;
}

bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &sheet_places[sheet], error, error_size)) {
        return false;
    }

    for (int i = 0; i < sheet_infos[sheet].sprite_count; i++) {
        if (!read_sprite(&reader, &sprites[i])) {
            return false;
        }
    }

    return finish(&reader);
}

bool blocks_panel(const game_data_t *data, raw_sprite_t *panel, char *error, size_t error_size)
{
    reader_t reader;

    return open_block(&reader, data, &panel_place, error, error_size) && read_sprite(&reader, panel) && finish(&reader);
}

bool blocks_map(const game_data_t *data, int index, raw_map_t *map, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &map_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *count = take(&reader, 1);

    if (count == NULL) {
        return false;
    }

    map->tile_count = *count;
    map->tiles = take(&reader, (size_t)TILE_BYTES * *count);

    if (map->tiles == NULL) {
        return false;
    }

    map->attributes = take(&reader, (size_t)ATTRIBUTE_BYTES * *count);

    if (map->attributes == NULL) {
        return false;
    }

    const uint8_t *size = take(&reader, 4);

    if (size == NULL) {
        return false;
    }

    map->width = word_at(size);
    map->height = word_at(size + 2);

    if (map->tile_count < 1 || map->width < 1 || map->height < 1 || map->height > MAX_MAP_CELLS / map->width) {
        return fail(&reader, "a map has an impossible size");
    }

    map->cells = take(&reader, (size_t)map->width * (size_t)map->height);
    return map->cells != NULL && finish(&reader);
}

bool blocks_font(const game_data_t *data, int index, raw_font_t *font, char *error, size_t error_size)
{
    reader_t reader;

    if (!open_block(&reader, data, &font_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *size = take(&reader, 4);

    if (size == NULL) {
        return false;
    }

    font->width = word_at(size);
    font->height = word_at(size + 2);

    if (!check_size(&reader, font->width, font->height)) {
        return false;
    }

    font->glyphs = take(&reader, (size_t)GLYPH_COUNT * (size_t)font->width * (size_t)font->height);
    return font->glyphs != NULL && finish(&reader);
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
