#include "isle/extract/write.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/art_writer.h"
#include "common/manifest.h"
#include "isle/render/colors.h"
#include "third_party/cjson/cJSON.h"

enum {
    MAX_FILE_NAME = 32,
    SHEET_WIDTH = 320,
    GAP = 2, /* between the sprites of a sheet */
    TRANSPARENT = 0,
    OPAQUE = -1,
    MAX_ENTRY_TEXT = 640 /* one object or side of an island, as text */
};

typedef const uint8_t (*rgb_table_t)[3];

typedef struct writer {
    const game_data_t *data;
    art_writer_t files;
    uint8_t palettes[PALETTE_COUNT][256][3];
} writer_t;

static rgb_table_t colors_of(const writer_t *w, image_palette_t palette)
{
    return (rgb_table_t)w->palettes[palette];
}

/* ---- the parts of the manifest, each with its files ---- */

static cJSON *add_object(cJSON *array)
{
    cJSON *object = cJSON_CreateObject();

    cJSON_AddItemToArray(array, object);
    return object;
}

static void describe_sprite(cJSON *sprites, const raw_sprite_t *sprite, int x, int y)
{
    cJSON *entry = add_object(sprites);

    cJSON_AddNumberToObject(entry, "x", x);
    cJSON_AddNumberToObject(entry, "y", y);
    cJSON_AddNumberToObject(entry, "w", sprite->width);
    cJSON_AddNumberToObject(entry, "h", sprite->height);
    cJSON_AddNumberToObject(entry, "dx", sprite->dx);
    cJSON_AddNumberToObject(entry, "dy", sprite->dy);
    cJSON_AddNumberToObject(entry, "box_dx", sprite->dx);
    cJSON_AddNumberToObject(entry, "box_dy", sprite->dy);
    cJSON_AddNumberToObject(entry, "box_w", sprite->width);
    cJSON_AddNumberToObject(entry, "box_h", sprite->height);
}

static bool write_sheet(writer_t *w, sheet_id_t sheet, cJSON *sheets)
{
    static raw_sprite_t sprites[MAX_SHEET_SPRITES];
    static int places[MAX_SHEET_SPRITES][2];
    int count = sheet_infos[sheet].sprite_count;
    int x = 0, y = 0, width = 0, height = 0;
    canvas_t canvas;

    if (!blocks_sheet(w->data, sheet, sprites, w->files.error, w->files.error_size)) {
        return false;
    }

    for (int i = 0; i < count; i++) {
        if (x > 0 && x + sprites[i].width > SHEET_WIDTH) {
            x = 0;
            y = height + GAP;
        }

        places[i][0] = x;
        places[i][1] = y;
        x += sprites[i].width;
        width = x > width ? x : width;
        height = y + sprites[i].height > height ? y + sprites[i].height : height;
        x += GAP;
    }

    if (!canvas_init(&w->files, &canvas, width, height)) {
        return false;
    }

    cJSON *entry = add_object(sheets);
    cJSON_AddStringToObject(entry, "file", sheet_infos[sheet].file);
    cJSON *list = cJSON_AddArrayToObject(entry, "sprites");

    for (int i = 0; i < count; i++) {
        canvas_put(&canvas, places[i][0], places[i][1], sprites[i].pixels, sprites[i].width, sprites[i].height);
        describe_sprite(list, &sprites[i], places[i][0], places[i][1]);
    }

    return canvas_write(&w->files, &canvas, sheet_infos[sheet].file, colors_of(w, sheet_infos[sheet].palette),
                        TRANSPARENT);
}

static bool write_tiles(writer_t *w, cJSON *manifest)
{
    raw_tiles_t tiles;

    if (!blocks_tiles(w->data, &tiles, w->files.error, w->files.error_size)) {
        return false;
    }

    cJSON *entry = cJSON_AddObjectToObject(manifest, "tiles");
    cJSON_AddStringToObject(entry, "file", "tiles.png");
    cJSON *table = cJSON_AddArrayToObject(entry, "table");

    for (int i = 0; i < tiles.count; i++) {
        const uint8_t *bytes = tiles.table + (size_t)i * TILE_ENTRY_BYTES;
        int numbers[TILE_ENTRY_BYTES];

        numbers[0] = blocks_signed_byte(bytes[0]);
        numbers[1] = bytes[1];
        numbers[2] = bytes[2];
        cJSON_AddItemToArray(table, cJSON_CreateIntArray(numbers, TILE_ENTRY_BYTES));
    }

    return art_write_grid(&w->files, "tiles.png", tiles.pixels, tiles.count, TILE_SIZE, TILE_SIZE,
                          colors_of(w, PALETTE_GAME), OPAQUE);
}

static bool write_font(writer_t *w, cJSON *manifest)
{
    const uint8_t *glyphs;

    if (!blocks_font(w->data, &glyphs, w->files.error, w->files.error_size)) {
        return false;
    }

    cJSON *entry = cJSON_AddObjectToObject(manifest, "font");
    cJSON_AddStringToObject(entry, "file", "font.png");
    cJSON_AddNumberToObject(entry, "w", GLYPH_SIZE);
    cJSON_AddNumberToObject(entry, "h", GLYPH_SIZE);
    return art_write_grid(&w->files, "font.png", glyphs, GLYPH_COUNT, GLYPH_SIZE, GLYPH_SIZE,
                          colors_of(w, PALETTE_GAME), TRANSPARENT);
}

/* ---- islands ---- */

/* One line of text. Returns its length. The layout of the 44 bytes is in the reconstruction's docs/formats/EARTH.md. */
static int print_object(char *text, const uint8_t *bytes, bool last)
{
    char extra[2 * 16 + 1];

    for (int i = 0; i < 16; i++) {
        snprintf(extra + (ptrdiff_t)2 * i, 3, "%02x", (unsigned)bytes[26 + i]);
    }

    return snprintf(text, MAX_ENTRY_TEXT,
                    "{\"x\": %d, \"y\": %d, \"owner\": %d, \"kind\": %d, \"order\": %d, \"step\": [%d, %d], "
                    "\"dest\": [%d, %d], \"mode\": %d, \"image\": %d, \"frame\": %d, \"building\": %d, "
                    "\"facing\": %d, \"full_hp\": %d, \"hp\": %d, \"extra\": \"%s\", \"strength\": %d}%s\n",
                    blocks_word(bytes), blocks_word(bytes + 2), bytes[4], blocks_signed_byte(bytes[5]),
                    blocks_signed_byte(bytes[6]), blocks_word(bytes + 7), blocks_word(bytes + 9),
                    blocks_word(bytes + 11), blocks_word(bytes + 13), bytes[15], blocks_word(bytes + 16),
                    blocks_word(bytes + 18), bytes[20], blocks_signed_byte(bytes[21]), blocks_word(bytes + 22),
                    blocks_word(bytes + 24), extra, blocks_word(bytes + 42), last ? "" : ",");
}

static int print_side(char *text, const uint8_t *bytes, bool last)
{
    int length = snprintf(text, MAX_ENTRY_TEXT, "{\"grow_limit\": %d, \"home\": [%d, %d], \"count\": [",
                          blocks_word(bytes), blocks_word(bytes + 2), blocks_word(bytes + 4));

    for (int at = 6; at < SIDE_BYTES; at += 2) {
        length += snprintf(text + length, (size_t)(MAX_ENTRY_TEXT - length), "%s%d", at > 6 ? ", " : "",
                           blocks_word(bytes + at));
    }

    return length + snprintf(text + length, (size_t)(MAX_ENTRY_TEXT - length), "]}%s\n", last ? "" : ",");
}

/* What stands on the island at the start: JSON with a line for each object and side. */
static bool write_start(writer_t *w, const char *file, const raw_island_t *island)
{
    static const char begin[] = "{\"objects\": [\n", middle[] = "], \"sides\": [\n", end[] = "]}\n";
    char *text = malloc((size_t)MAX_ENTRY_TEXT * ((size_t)island->object_count + 3));

    if (text == NULL) {
        snprintf(w->files.error, w->files.error_size, "not enough memory for %s", file);
        return false;
    }

    size_t length = strlen(begin);
    memcpy(text, begin, sizeof begin);

    for (int i = 0; i < island->object_count; i++) {
        length += (size_t)print_object(text + length, island->objects + (size_t)i * OBJECT_BYTES,
                                       i + 1 == island->object_count);
    }

    memcpy(text + length, middle, sizeof middle);
    length += strlen(middle);

    for (int i = 0; i < 2; i++) {
        length += (size_t)print_side(text + length, island->sides + (size_t)i * SIDE_BYTES, i == 1);
    }

    memcpy(text + length, end, sizeof end);
    length += strlen(end);

    bool written = art_write_file(&w->files, file, text, length);
    free(text);
    return written;
}

static bool write_island(writer_t *w, int index, cJSON *islands)
{
    char cells[MAX_FILE_NAME], start[MAX_FILE_NAME];
    raw_island_t island;

    if (!blocks_island(w->data, index, &island, w->files.error, w->files.error_size)) {
        return false;
    }

    snprintf(cells, sizeof cells, "islands/island%d.txt", index + 1);
    snprintf(start, sizeof start, "islands/island%d.jsn", index + 1);

    cJSON *entry = add_object(islands);
    cJSON_AddStringToObject(entry, "map", cells);
    cJSON_AddStringToObject(entry, "start", start);
    cJSON_AddNumberToObject(entry, "width", island.width);
    cJSON_AddNumberToObject(entry, "height", island.height);
    return art_write_cells(&w->files, cells, island.cells, island.width, island.height) &&
           write_start(w, start, &island);
}

/* ---- the whole folder ---- */

static bool write_all(writer_t *w, cJSON *manifest)
{
    static const char *const folders[] = {"sprites", "islands"};
    const data_file_t *music = &w->data->files[DATA_FILE_MUSIC];

    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        if (!art_make_folder(&w->files, folders[i])) {
            return false;
        }
    }

    cJSON_AddNumberToObject(manifest, "version", MANIFEST_VERSION);
    cJSON_AddStringToObject(manifest, "game", MANIFEST_GAME);
    cJSON *sheets = cJSON_AddArrayToObject(manifest, "sheets");

    for (int i = 0; i < SHEET_COUNT; i++) {
        if (!write_sheet(w, (sheet_id_t)i, sheets)) {
            return false;
        }
    }

    if (!write_tiles(w, manifest) || !write_font(w, manifest)) {
        return false;
    }

    cJSON *islands = cJSON_AddArrayToObject(manifest, "islands");

    for (int i = 0; i < ISLAND_COUNT; i++) {
        if (!write_island(w, i, islands)) {
            return false;
        }
    }

    return art_write_file(&w->files, "music.mbk", music->bytes, music->size) && art_write_manifest(&w->files, manifest);
}

bool write_assets(const game_data_t *data, const char *root, char *error, size_t error_size)
{
    writer_t w;
    cJSON *manifest = cJSON_CreateObject();

    if (manifest == NULL) {
        snprintf(error, error_size, "not enough memory for " MANIFEST_NAME);
        return false;
    }

    w.data = data;
    w.files.folder = root;
    w.files.error = error;
    w.files.error_size = error_size;

    for (int i = 0; i < PALETTE_COUNT; i++) {
        colors_for_images((image_palette_t)i, w.palettes[i]);
    }

    bool written = write_all(&w, manifest);
    cJSON_Delete(manifest);
    return written;
}
