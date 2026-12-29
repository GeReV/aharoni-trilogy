#include "isle/extract/write.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/manifest.h"
#include "host/files.h"
#include "isle/render/colors.h"
#include "third_party/cjson/cJSON.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_FILE_NAME = 32,
    SHEET_WIDTH = 320,
    GAP = 2, /* between the sprites of a sheet */
    PER_ROW = 16, /* tiles or glyphs */
    TRANSPARENT = 0,
    OPAQUE = -1,
    MAX_ENTRY_TEXT = 640 /* one object or side of an island, as text */
};

typedef struct writer {
    const game_data_t *data;
    const char *root;
    char *error;
    size_t error_size;
    uint8_t palettes[PALETTE_COUNT][256][3];
} writer_t;

typedef struct canvas {
    uint8_t *pixels;
    int width, height;
} canvas_t;

/* ---- files ---- */

static bool make_path(writer_t *w, char *path, const char *file)
{
    int length = snprintf(path, MAX_PATH_LENGTH, "%s/%s", w->root, file);

    if (length < 0 || length >= MAX_PATH_LENGTH) {
        snprintf(w->error, w->error_size, "%s/%s: the path is too long", w->root, file);
        return false;
    }

    return true;
}

static bool write_file(writer_t *w, const char *file, const void *bytes, size_t size)
{
    char path[MAX_PATH_LENGTH];

    if (!make_path(w, path, file)) {
        return false;
    }

    FILE *out = fopen(path, "wb");
    bool written = out != NULL && fwrite(bytes, 1, size, out) == size;

    if (out != NULL && fclose(out) != 0) {
        written = false;
    }

    if (!written) {
        snprintf(w->error, w->error_size, "cannot write %s", path);
    }

    return written;
}

static bool canvas_init(writer_t *w, canvas_t *canvas, int width, int height)
{
    if (width < 1 || height < 1) {
        snprintf(w->error, w->error_size, "an image of %dx%d pixels is empty", width, height);
        return false;
    }

    canvas->width = width;
    canvas->height = height;
    canvas->pixels = calloc((size_t)width, (size_t)height);

    if (canvas->pixels == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for a %dx%d image", width, height);
        return false;
    }

    return true;
}

static void canvas_put(canvas_t *canvas, int x, int y, const uint8_t *pixels, int width, int height)
{
    blocks_unpack(pixels, width, height, canvas->pixels + (size_t)y * (size_t)canvas->width + x, canvas->width);
}

/* Writes the canvas and frees its pixels. */
static bool canvas_write(writer_t *w, canvas_t *canvas, const char *file, image_palette_t palette, int transparent)
{
    char path[MAX_PATH_LENGTH];
    bool written = make_path(w, path, file) &&
                   indexed_png_write(path, canvas->pixels, canvas->width, canvas->height,
                                     (const uint8_t(*)[3])w->palettes[palette], transparent, w->error, w->error_size);

    free(canvas->pixels);
    canvas->pixels = NULL;
    return written;
}

/* Images of one size, PER_ROW in a row. */
static bool
write_grid(writer_t *w, const char *file, const uint8_t *pixels, int count, int width, int height, int transparent)
{
    canvas_t canvas;

    if (!canvas_init(w, &canvas, PER_ROW * width, (count + PER_ROW - 1) / PER_ROW * height)) {
        return false;
    }

    for (int i = 0; i < count; i++) {
        canvas_put(&canvas, i % PER_ROW * width, i / PER_ROW * height,
                   pixels + (size_t)i * (size_t)width * (size_t)height, width, height);
    }

    return canvas_write(w, &canvas, file, PALETTE_GAME, transparent);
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

    if (!blocks_sheet(w->data, sheet, sprites, w->error, w->error_size)) {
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

    if (!canvas_init(w, &canvas, width, height)) {
        return false;
    }

    cJSON *entry = add_object(sheets);
    cJSON_AddStringToObject(entry, "file", sheet_infos[sheet].file);
    cJSON *list = cJSON_AddArrayToObject(entry, "sprites");

    for (int i = 0; i < count; i++) {
        canvas_put(&canvas, places[i][0], places[i][1], sprites[i].pixels, sprites[i].width, sprites[i].height);
        describe_sprite(list, &sprites[i], places[i][0], places[i][1]);
    }

    return canvas_write(w, &canvas, sheet_infos[sheet].file, sheet_infos[sheet].palette, TRANSPARENT);
}

/* The cells as a text of rows: two hex digits each, spaces between. */
static bool write_cells(writer_t *w, const char *file, const raw_island_t *island)
{
    static const char digits[] = "0123456789abcdef";
    size_t size = (size_t)island->width * (size_t)island->height * 3;
    char *text = malloc(size);
    char *out = text;

    if (text == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for %s", file);
        return false;
    }

    for (int y = 0; y < island->height; y++) {
        for (int x = 0; x < island->width; x++) {
            uint8_t cell = island->cells[(size_t)x * (size_t)island->height + (size_t)y];
            *out++ = digits[cell >> 4];
            *out++ = digits[cell & 15];
            *out++ = (char)(x + 1 < island->width ? ' ' : '\n');
        }
    }

    bool written = write_file(w, file, text, size);
    free(text);
    return written;
}

static bool write_tiles(writer_t *w, cJSON *manifest)
{
    raw_tiles_t tiles;

    if (!blocks_tiles(w->data, &tiles, w->error, w->error_size)) {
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

    return write_grid(w, "tiles.png", tiles.pixels, tiles.count, TILE_SIZE, TILE_SIZE, OPAQUE);
}

static bool write_font(writer_t *w, cJSON *manifest)
{
    const uint8_t *glyphs;

    if (!blocks_font(w->data, &glyphs, w->error, w->error_size)) {
        return false;
    }

    cJSON *entry = cJSON_AddObjectToObject(manifest, "font");
    cJSON_AddStringToObject(entry, "file", "font.png");
    cJSON_AddNumberToObject(entry, "w", GLYPH_SIZE);
    cJSON_AddNumberToObject(entry, "h", GLYPH_SIZE);
    return write_grid(w, "font.png", glyphs, GLYPH_COUNT, GLYPH_SIZE, GLYPH_SIZE, TRANSPARENT);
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
        snprintf(w->error, w->error_size, "not enough memory for %s", file);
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

    bool written = write_file(w, file, text, length);
    free(text);
    return written;
}

static bool write_island(writer_t *w, int index, cJSON *islands)
{
    char cells[MAX_FILE_NAME], start[MAX_FILE_NAME];
    raw_island_t island;

    if (!blocks_island(w->data, index, &island, w->error, w->error_size)) {
        return false;
    }

    snprintf(cells, sizeof cells, "islands/island%d.txt", index + 1);
    snprintf(start, sizeof start, "islands/island%d.jsn", index + 1);

    cJSON *entry = add_object(islands);
    cJSON_AddStringToObject(entry, "map", cells);
    cJSON_AddStringToObject(entry, "start", start);
    cJSON_AddNumberToObject(entry, "width", island.width);
    cJSON_AddNumberToObject(entry, "height", island.height);
    return write_cells(w, cells, &island) && write_start(w, start, &island);
}

/* ---- the whole folder ---- */

static bool write_manifest(writer_t *w, const cJSON *manifest)
{
    char *text = cJSON_Print(manifest);

    if (text == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for " MANIFEST_NAME);
        return false;
    }

    size_t length = strlen(text);
    text[length] = '\n'; /* in place of the 0 */
    bool written = write_file(w, MANIFEST_NAME, text, length + 1);
    free(text);
    return written;
}

static bool write_all(writer_t *w, cJSON *manifest)
{
    static const char *const folders[] = {"sprites", "islands"};
    const data_file_t *music = &w->data->files[DATA_FILE_MUSIC];
    char path[MAX_PATH_LENGTH];

    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) {
        if (!make_path(w, path, folders[i])) {
            return false;
        }

        if (!files_make_directory(path)) {
            snprintf(w->error, w->error_size, "cannot make %s", path);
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

    return write_file(w, "music.mbk", music->bytes, music->size) && write_manifest(w, manifest);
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
    w.root = root;
    w.error = error;
    w.error_size = error_size;

    for (int i = 0; i < PALETTE_COUNT; i++) {
        colors_for_images((image_palette_t)i, w.palettes[i]);
    }

    bool written = write_all(&w, manifest);
    cJSON_Delete(manifest);
    return written;
}
