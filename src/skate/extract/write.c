#include "skate/extract/write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/art_writer.h"
#include "common/manifest.h"
#include "skate/render/colors.h"
#include "third_party/cjson/cJSON.h"

enum {
    MAX_FILE_NAME = 32,
    SHEET_WIDTH = 320,
    GAP = 2, /* between the sprites of a sheet */
    TRANSPARENT = 0,
    OPAQUE = -1
};

typedef const uint8_t (*rgb_table_t)[3];

typedef struct writer {
    const game_data_t *data;
    art_writer_t files;
    uint8_t colors[256][3];
} writer_t;

static rgb_table_t colors_of(const writer_t *w)
{
    return (rgb_table_t)w->colors;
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

    return canvas_write(&w->files, &canvas, sheet_infos[sheet].file, colors_of(w), TRANSPARENT);
}

static bool write_panel(writer_t *w, cJSON *manifest)
{
    raw_sprite_t panel;
    canvas_t canvas;

    if (!blocks_panel(w->data, &panel, w->files.error, w->files.error_size) ||
        !canvas_init(&w->files, &canvas, panel.width, panel.height)) {
        return false;
    }

    canvas_put(&canvas, 0, 0, panel.pixels, panel.width, panel.height);
    cJSON_AddStringToObject(manifest, "panel", "panel.png");
    return canvas_write(&w->files, &canvas, "panel.png", colors_of(w), OPAQUE);
}

static bool write_map(writer_t *w, int index, cJSON *maps)
{
    char name[MAX_FILE_NAME], tiles[MAX_FILE_NAME], cells[MAX_FILE_NAME];
    raw_map_t map;

    if (!blocks_map(w->data, index, &map, w->files.error, w->files.error_size)) {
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

    return art_write_grid(&w->files, tiles, map.tiles, map.tile_count, TILE_SIZE, TILE_SIZE, colors_of(w), OPAQUE) &&
           art_write_cells(&w->files, cells, map.cells, map.width, map.height);
}

static bool write_font(writer_t *w, int index, cJSON *fonts)
{
    char file[MAX_FILE_NAME];
    raw_font_t font;

    if (!blocks_font(w->data, index, &font, w->files.error, w->files.error_size)) {
        return false;
    }

    snprintf(file, sizeof file, "fonts/font%d.png", index);
    cJSON *entry = add_object(fonts);
    cJSON_AddStringToObject(entry, "file", file);
    cJSON_AddNumberToObject(entry, "w", font.width);
    cJSON_AddNumberToObject(entry, "h", font.height);
    return art_write_grid(&w->files, file, font.glyphs, GLYPH_COUNT, font.width, font.height, colors_of(w),
                          TRANSPARENT);
}

static bool write_all(writer_t *w, cJSON *manifest)
{
    static const char *const folders[] = {"sprites", "tiles", "levels", "fonts"};
    const data_file_t *song = &w->data->files[DATA_FILE_SONG], *speaker = &w->data->files[DATA_FILE_SPEAKER];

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

    return art_write_file(&w->files, "song.mbk", song->bytes, song->size) &&
           art_write_file(&w->files, "speaker.mus", speaker->bytes, speaker->size) &&
           art_write_manifest(&w->files, manifest);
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
    colors_for_images(w.colors);

    bool written = write_all(&w, manifest);
    cJSON_Delete(manifest);
    return written;
}
