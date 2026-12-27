#include "skate/extract/write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/manifest.h"
#include "host/files.h"
#include "skate/render/colors.h"
#include "third_party/cjson/cJSON.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_FILE_NAME = 32,
    SHEET_WIDTH = 320,
    GAP = 2, /* between the sprites of a sheet */
    PER_ROW = 16, /* tiles or glyphs */
    TRANSPARENT = 0,
    OPAQUE = -1
};

typedef struct writer {
    const game_data_t *data;
    const char *root;
    char *error;
    size_t error_size;
    uint8_t palette[256][3];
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
static bool canvas_write(writer_t *w, canvas_t *canvas, const char *file, int transparent)
{
    char path[MAX_PATH_LENGTH];
    bool written = make_path(w, path, file) &&
                   indexed_png_write(path, canvas->pixels, canvas->width, canvas->height,
                                     (const uint8_t(*)[3])w->palette, transparent, w->error, w->error_size);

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

    return canvas_write(w, &canvas, file, transparent);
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

    return canvas_write(w, &canvas, sheet_infos[sheet].file, TRANSPARENT);
}

static bool write_panel(writer_t *w, cJSON *manifest)
{
    raw_sprite_t panel;
    canvas_t canvas;

    if (!blocks_panel(w->data, &panel, w->error, w->error_size) ||
        !canvas_init(w, &canvas, panel.width, panel.height)) {
        return false;
    }

    canvas_put(&canvas, 0, 0, panel.pixels, panel.width, panel.height);
    cJSON_AddStringToObject(manifest, "panel", "panel.png");
    return canvas_write(w, &canvas, "panel.png", OPAQUE);
}

/* The cells as a text of rows: two hex digits each, spaces between. */
static bool write_cells(writer_t *w, const char *file, const raw_map_t *map)
{
    static const char digits[] = "0123456789abcdef";
    size_t size = (size_t)map->width * (size_t)map->height * 3;
    char *text = malloc(size);
    char *out = text;

    if (text == NULL) {
        snprintf(w->error, w->error_size, "not enough memory for %s", file);
        return false;
    }

    for (int y = 0; y < map->height; y++) {
        for (int x = 0; x < map->width; x++) {
            uint8_t cell = map->cells[(size_t)x * (size_t)map->height + (size_t)y];
            *out++ = digits[cell >> 4];
            *out++ = digits[cell & 15];
            *out++ = (char)(x + 1 < map->width ? ' ' : '\n');
        }
    }

    bool written = write_file(w, file, text, size);
    free(text);
    return written;
}

static bool write_map(writer_t *w, int index, cJSON *maps)
{
    char name[MAX_FILE_NAME], tiles[MAX_FILE_NAME], cells[MAX_FILE_NAME];
    raw_map_t map;

    if (!blocks_map(w->data, index, &map, w->error, w->error_size)) {
        return false;
    }

    snprintf(name, sizeof name, index == MAP_INTRO ? "intro" : "level%d", index);
    snprintf(tiles, sizeof tiles, "tiles/%.20s.png", name);
    snprintf(cells, sizeof cells, "levels/%.20s.txt", name);

    cJSON *entry = add_object(maps);
    cJSON_AddStringToObject(entry, "tiles", tiles);
    cJSON_AddStringToObject(entry, "map", cells);
    cJSON_AddNumberToObject(entry, "width", map.width);
    cJSON_AddNumberToObject(entry, "height", map.height);
    cJSON *attributes = cJSON_AddArrayToObject(entry, "attributes");

    for (int i = 0; i < map.tile_count; i++) {
        const uint8_t *bytes = map.attributes + (size_t)i * 4;
        int numbers[4];

        for (int k = 0; k < 4; k++) {
            numbers[k] = bytes[k];
        }

        cJSON_AddItemToArray(attributes, cJSON_CreateIntArray(numbers, 4));
    }

    return write_grid(w, tiles, map.tiles, map.tile_count, TILE_SIZE, TILE_SIZE, OPAQUE) && write_cells(w, cells, &map);
}

static bool write_font(writer_t *w, int index, cJSON *fonts)
{
    char file[MAX_FILE_NAME];
    raw_font_t font;

    if (!blocks_font(w->data, index, &font, w->error, w->error_size)) {
        return false;
    }

    snprintf(file, sizeof file, "fonts/font%d.png", index);
    cJSON *entry = add_object(fonts);
    cJSON_AddStringToObject(entry, "file", file);
    cJSON_AddNumberToObject(entry, "w", font.width);
    cJSON_AddNumberToObject(entry, "h", font.height);
    return write_grid(w, file, font.glyphs, GLYPH_COUNT, font.width, font.height, TRANSPARENT);
}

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
    static const char *const folders[] = {"sprites", "tiles", "levels", "fonts"};
    const data_file_t *song = &w->data->files[DATA_FILE_SONG], *speaker = &w->data->files[DATA_FILE_SPEAKER];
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

    if (!write_panel(w, manifest)) {
        return false;
    }

    cJSON *maps = cJSON_AddArrayToObject(manifest, "maps");

    for (int i = 0; i < MAP_COUNT; i++) {
        if (!write_map(w, i, maps)) {
            return false;
        }
    }

    cJSON *fonts = cJSON_AddArrayToObject(manifest, "fonts");

    for (int i = 0; i < FONT_FILE_COUNT; i++) {
        if (!write_font(w, i, fonts)) {
            return false;
        }
    }

    return write_file(w, "song.mbk", song->bytes, song->size) &&
           write_file(w, "speaker.mus", speaker->bytes, speaker->size) && write_manifest(w, manifest);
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
    colors_for_images(w.palette);

    bool written = write_all(&w, manifest);
    cJSON_Delete(manifest);
    return written;
}
