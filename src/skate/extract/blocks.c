#include "skate/extract/blocks.h"

enum {
    PLANES = 4,
    TILE_BYTES = TILE_SIZE * TILE_SIZE,
    ATTRIBUTE_BYTES = 4,
    MAX_WIDTH = 320,
    MAX_HEIGHT = 240
};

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

static int word_at(const uint8_t *bytes)
{
    return bytes[0] | bytes[1] << 8;
}

static int signed_byte(uint8_t byte)
{
    return byte < 128 ? byte : byte - 256;
}

static bool check_size(file_block_t *block, int width, int height)
{
    if (width < PLANES || width > MAX_WIDTH || width % PLANES != 0 || height < 1 || height > MAX_HEIGHT) {
        return file_block_fail(block, "an image has an impossible size");
    }

    return true;
}

static bool read_sprite(file_block_t *block, raw_sprite_t *sprite)
{
    const uint8_t *header = file_block_take(block, 6);

    if (header == NULL) {
        return false;
    }

    sprite->dx = signed_byte(header[0]);
    sprite->dy = signed_byte(header[1]);
    sprite->width = word_at(header + 2);
    sprite->height = word_at(header + 4);

    if (!check_size(block, sprite->width, sprite->height)) {
        return false;
    }

    sprite->pixels = file_block_take(block, (size_t)sprite->width * (size_t)sprite->height);
    return sprite->pixels != NULL;
}

bool blocks_sheet(const game_data_t *data, sheet_id_t sheet, raw_sprite_t *sprites, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &sheet_places[sheet], error, error_size)) {
        return false;
    }

    for (int i = 0; i < sheet_infos[sheet].sprite_count; i++) {
        if (!read_sprite(&block, &sprites[i])) {
            return false;
        }
    }

    return file_block_end(&block);
}

bool blocks_panel(const game_data_t *data, raw_sprite_t *panel, char *error, size_t error_size)
{
    file_block_t block;

    return open_block(&block, data, &panel_place, error, error_size) && read_sprite(&block, panel) &&
           file_block_end(&block);
}

bool blocks_map(const game_data_t *data, int index, raw_map_t *map, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &map_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *count = file_block_take(&block, 1);

    if (count == NULL) {
        return false;
    }

    map->tile_count = *count;
    map->tiles = file_block_take(&block, (size_t)TILE_BYTES * *count);

    if (map->tiles == NULL) {
        return false;
    }

    map->attributes = file_block_take(&block, (size_t)ATTRIBUTE_BYTES * *count);

    if (map->attributes == NULL) {
        return false;
    }

    const uint8_t *size = file_block_take(&block, 4);

    if (size == NULL) {
        return false;
    }

    map->width = word_at(size);
    map->height = word_at(size + 2);

    if (map->tile_count < 1 || map->width < 1 || map->height < 1 || map->height > MAX_MAP_CELLS / map->width) {
        return file_block_fail(&block, "a map has an impossible size");
    }

    map->cells = file_block_take(&block, (size_t)map->width * (size_t)map->height);
    return map->cells != NULL && file_block_end(&block);
}

bool blocks_font(const game_data_t *data, int index, raw_font_t *font, char *error, size_t error_size)
{
    file_block_t block;

    if (!open_block(&block, data, &font_places[index], error, error_size)) {
        return false;
    }

    const uint8_t *size = file_block_take(&block, 4);

    if (size == NULL) {
        return false;
    }

    font->width = word_at(size);
    font->height = word_at(size + 2);

    if (!check_size(&block, font->width, font->height)) {
        return false;
    }

    font->glyphs = file_block_take(&block, (size_t)GLYPH_COUNT * (size_t)font->width * (size_t)font->height);
    return font->glyphs != NULL && file_block_end(&block);
}
