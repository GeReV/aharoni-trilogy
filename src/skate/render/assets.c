#include "skate/render/assets.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/read_file.h"
#include "skate/render/colors.h"
#include "third_party/cjson/cJSON.h"

enum {
    MAX_PATH_TEXT = 512,
    MAX_FIELD_TEXT = 80,
    MAX_COORDINATE = 4096,
    MAX_SPRITE_W = 320, /* eng_DrawSprite, SKATE 1c62:013b, stops the game at larger ones */
    MAX_SPRITE_H = 149,
    MIN_MAP_W = 20, /* a screen */
    MIN_MAP_H = 12,
    PER_ROW = 16,    /* tiles or glyphs */
    MAX_GLYPH = 32,  /* pixels a side; the original's are 8 and 12 */
    PANEL_W = 320,
    PANEL_H = 48,
    FONT_COLOR_STEP = 4
};

typedef struct loader {
    assets_t *assets;
    const char *directory;
    char *error;
    size_t error_size;
    uint8_t palette[256][3];
} loader_t;

/* ---- errors, paths and files ---- */

/* Records the problem and returns false, so callers can write "return fail(...)". */
static bool fail(loader_t *loader, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(loader->error, loader->error_size, format, args);
    va_end(args);
    return false;
}

static bool fail_field(loader_t *loader, const char *field, const char *problem)
{
    return fail(loader, "%s/%s: %s %s", loader->directory, MANIFEST_NAME, field, problem);
}

static bool make_path(loader_t *loader, char path[MAX_PATH_TEXT], const char *file)
{
    int length = snprintf(path, MAX_PATH_TEXT, "%s/%s", loader->directory, file);

    if (length < 0 || length >= MAX_PATH_TEXT) {
        return fail(loader, "%s: the path is too long", file);
    }

    return true;
}

static bool load_image(loader_t *loader, const char *file, const image_t **result)
{
    assets_t *assets = loader->assets;
    image_t *image = &assets->images[assets->image_count];
    char path[MAX_PATH_TEXT];

    if (!make_path(loader, path, file) ||
        !indexed_png_load(image, path, (const uint8_t(*)[3])loader->palette, loader->error, loader->error_size)) {
        return false;
    }

    assets->image_count++;
    *result = image;
    return true;
}

/* ---- manifest fields: "parent" is an entry's full name for messages, such as sheets[0].sprites[3] ---- */

static void name_field(char field[MAX_FIELD_TEXT], const char *parent, const char *name)
{
    snprintf(field, MAX_FIELD_TEXT, "%s%s%s", parent, parent[0] != '\0' ? "." : "", name);
}

static bool
get_int(loader_t *loader, const cJSON *object, const char *parent, const char *name, int min, int max, int *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    char field[MAX_FIELD_TEXT], problem[MAX_FIELD_TEXT];

    if (cJSON_IsNumber(item) && item->valuedouble >= min && item->valuedouble <= max &&
        item->valuedouble == (double)(int)item->valuedouble) {
        *value = (int)item->valuedouble;
        return true;
    }

    name_field(field, parent, name);
    snprintf(problem, sizeof problem, "must be a whole number from %d to %d", min, max);
    return fail_field(loader, field, problem);
}

/* The file name in an object's field, or NULL after recording the problem. */
static const char *get_file_name(loader_t *loader, const cJSON *object, const char *parent, const char *name)
{
    const char *file = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, name));
    char field[MAX_FIELD_TEXT];

    if (file == NULL || file[0] == '\0') {
        name_field(field, parent, name);
        fail_field(loader, field, "must be a file name in quotes");
        return NULL;
    }

    return file;
}

/* A list with min to max entries, or NULL after recording the problem. */
static const cJSON *
get_list(loader_t *loader, const cJSON *object, const char *parent, const char *name, int min, int max)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(object, name);
    char field[MAX_FIELD_TEXT], problem[MAX_FIELD_TEXT];
    int count = cJSON_GetArraySize(list);

    if (cJSON_IsArray(list) && count >= min && count <= max) {
        return list;
    }

    name_field(field, parent, name);

    if (!cJSON_IsArray(list)) {
        snprintf(problem, sizeof problem, "is missing or not a list");
    } else if (min == max) {
        snprintf(problem, sizeof problem, "must have %d entries, not %d", max, count);
    } else {
        snprintf(problem, sizeof problem, "must have %d to %d entries, not %d", min, max, count);
    }

    fail_field(loader, field, problem);
    return NULL;
}

/* ---- images ---- */

static bool make_view(const image_t *sheet, int x, int y, int width, int height, image_view_t *view)
{
    if (width > sheet->width - x || height > sheet->height - y) {
        return false;
    }

    view->pixels = sheet->pixels + (size_t)y * (size_t)sheet->width + (size_t)x;
    view->stride = sheet->width;
    view->width = width;
    view->height = height;
    return true;
}

static bool load_sprite(loader_t *loader,
                        const cJSON *json,
                        const char *parent,
                        const char *file,
                        const image_t *sheet,
                        sprite_t *sprite)
{
    int x = 0, y = 0, width = 0, height = 0, dx = 0, dy = 0, box_w = 0, box_h = 0;

    if (!get_int(loader, json, parent, "x", 0, MAX_COORDINATE, &x) ||
        !get_int(loader, json, parent, "y", 0, MAX_COORDINATE, &y) ||
        !get_int(loader, json, parent, "w", 1, MAX_SPRITE_W, &width) ||
        !get_int(loader, json, parent, "h", 1, MAX_SPRITE_H, &height) ||
        !get_int(loader, json, parent, "dx", -128, 127, &dx) || !get_int(loader, json, parent, "dy", -128, 127, &dy) ||
        !get_int(loader, json, parent, "box_w", 1, MAX_SPRITE_W, &box_w) ||
        !get_int(loader, json, parent, "box_h", 1, MAX_SPRITE_H, &box_h)) {
        return false;
    }

    if (!make_view(sheet, x, y, width, height, &sprite->view)) {
        return fail(loader, "%s/%s: %s (%dx%d at %d,%d) is outside the %dx%d image", loader->directory, file, parent,
                    width, height, x, y, sheet->width, sheet->height);
    }

    sprite->dx = (int16_t)dx;
    sprite->dy = (int16_t)dy;
    sprite->box_w = (int16_t)box_w;
    sprite->box_h = (int16_t)box_h;
    return true;
}

static bool load_sheet(loader_t *loader, const cJSON *json, int index, sprite_t *sprites)
{
    int count = sheet_infos[index].sprite_count, number = 0;
    char parent[MAX_FIELD_TEXT];
    const cJSON *item;
    const image_t *sheet;

    snprintf(parent, sizeof parent, "sheets[%d]", index);
    const char *file = get_file_name(loader, json, parent, "file");
    const cJSON *list = file != NULL ? get_list(loader, json, parent, "sprites", count, count) : NULL;

    if (list == NULL || !load_image(loader, file, &sheet)) {
        return false;
    }

    cJSON_ArrayForEach (item, list) {
        snprintf(parent, sizeof parent, "sheets[%d].sprites[%d]", index, number);

        if (!load_sprite(loader, item, parent, file, sheet, &sprites[number])) {
            return false;
        }

        number++;
    }

    loader->assets->sheets[index] = sprites;
    return true;
}

static bool load_sheets(loader_t *loader, const cJSON *root)
{
    const cJSON *list = get_list(loader, root, "", "sheets", SHEET_COUNT, SHEET_COUNT), *item;
    int total = 0, first = 0, index = 0;

    if (list == NULL) {
        return false;
    }

    for (int i = 0; i < SHEET_COUNT; i++) {
        total += sheet_infos[i].sprite_count;
    }

    loader->assets->sprites = calloc((size_t)total, sizeof(sprite_t));

    if (loader->assets->sprites == NULL) {
        return fail(loader, "%s: out of memory", loader->directory);
    }

    cJSON_ArrayForEach (item, list) {
        if (!load_sheet(loader, item, index, loader->assets->sprites + first)) {
            return false;
        }

        first += sheet_infos[index].sprite_count;
        index++;
    }

    return true;
}

static bool load_panel(loader_t *loader, const cJSON *root)
{
    const char *file = get_file_name(loader, root, "", "panel");
    const image_t *image;

    if (file == NULL || !load_image(loader, file, &image)) {
        return false;
    }

    if (image->width != PANEL_W || image->height != PANEL_H) {
        return fail(loader, "%s/%s: must be %dx%d pixels, not %dx%d", loader->directory, file, PANEL_W, PANEL_H,
                    image->width, image->height);
    }

    return make_view(image, 0, 0, PANEL_W, PANEL_H, &loader->assets->panel);
}

/* Images of one size, PER_ROW in a row. */
static bool cut_grid(loader_t *loader,
                     const char *file,
                     const char *what,
                     const image_t *sheet,
                     int width,
                     int height,
                     image_view_t *views,
                     int count)
{
    for (int i = 0; i < count; i++) {
        if (!make_view(sheet, i % PER_ROW * width, i / PER_ROW * height, width, height, &views[i])) {
            return fail(loader, "%s/%s: %s %d is outside the %dx%d image", loader->directory, file, what, i,
                        sheet->width, sheet->height);
        }
    }

    return true;
}

/* ---- maps ---- */

static bool load_attributes(loader_t *loader, const cJSON *list, int map_index, tile_set_t *set)
{
    const cJSON *item, *part;
    int index = 0;

    set->count = cJSON_GetArraySize(list);

    cJSON_ArrayForEach (item, list) {
        char field[MAX_FIELD_TEXT];
        int parts[4] = {0}, count = 0;
        snprintf(field, sizeof field, "maps[%d].attributes[%d]", map_index, index);

        if (!cJSON_IsArray(item) || cJSON_GetArraySize(item) != 4) {
            return fail_field(loader, field, "must be a list of 4 numbers");
        }

        cJSON_ArrayForEach (part, item) {
            if (!cJSON_IsNumber(part) || part->valuedouble < 0 || part->valuedouble > 255 ||
                part->valuedouble != (double)(int)part->valuedouble) {
                return fail_field(loader, field, "must have whole numbers from 0 to 255");
            }

            parts[count++] = (int)part->valuedouble;
        }

        if (parts[3] > 0 && parts[2] + parts[3] > set->count) {
            return fail_field(loader, field, "has an animation that goes on after the last tile");
        }

        tile_attribute_t *attribute = &set->attributes[index++];
        attribute->half[0] = (uint8_t)parts[0];
        attribute->half[1] = (uint8_t)parts[1];
        attribute->anim_base = (uint8_t)parts[2];
        attribute->anim_count = (uint8_t)parts[3];
    }

    return true;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}

static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static bool ends_number(char c)
{
    return is_blank(c) || c == '\n' || c == '\0';
}

/* Reads one line into a map row and moves *cursor to the next line. Returns NULL, or what is wrong. */
static const char *parse_row(const char **cursor, int tile_count, tile_map_t *map, int row)
{
    const char *at = *cursor;
    int column = 0;

    for (;;) {
        while (is_blank(*at)) {
            at++;
        }

        if (*at == '\n' || *at == '\0') {
            break;
        }

        int value = hex_digit(*at++);

        if (value >= 0 && hex_digit(*at) >= 0) {
            value = value * 16 + hex_digit(*at++);
        }

        if (value < 0 || !ends_number(*at)) {
            return "must have tile numbers of two hexadecimal digits, with spaces between";
        }

        if (value >= tile_count) {
            return "has a tile number that this map's tiles do not have";
        }

        if (column >= map->width) {
            return "has more tiles than the map is wide";
        }

        map->cells[column * map->height + row] = (uint8_t)value;
        column++;
    }

    if (column < map->width) {
        return "has fewer tiles than the map is wide";
    }

    *cursor = *at == '\n' ? at + 1 : at;
    return NULL;
}

static bool load_cells(loader_t *loader, const char *file, int tile_count, tile_map_t *map)
{
    char path[MAX_PATH_TEXT];
    size_t size;

    if (!make_path(loader, path, file)) {
        return false;
    }

    char *text = (char *)read_file(path, &size);

    if (text == NULL) {
        return fail(loader, "%s: cannot read this map", path);
    }

    const char *cursor = text, *problem = NULL;
    int row = 0;

    while (row < map->height && *cursor != '\0' && problem == NULL) {
        problem = parse_row(&cursor, tile_count, map, row);
        row++;
    }

    while (problem == NULL && ends_number(*cursor) && *cursor != '\0') {
        cursor++;
    }

    bool loaded = true;

    if (problem != NULL) {
        loaded = fail(loader, "%s: line %d %s", path, row, problem);
    } else if (row < map->height || *cursor != '\0') {
        loaded = fail(loader, "%s: must have %d lines, as high as the map is", path, map->height);
    }

    free(text);
    return loaded;
}

static bool load_map(loader_t *loader, const cJSON *json, int index)
{
    tile_set_t *set = &loader->assets->tile_sets[index];
    tile_map_t *map = &loader->assets->maps[index];
    char parent[MAX_FIELD_TEXT];
    const image_t *sheet;

    snprintf(parent, sizeof parent, "maps[%d]", index);
    const char *tiles = get_file_name(loader, json, parent, "tiles");
    const char *cells = tiles != NULL ? get_file_name(loader, json, parent, "map") : NULL;

    if (cells == NULL || !get_int(loader, json, parent, "width", MIN_MAP_W, MAX_MAP_CELLS, &map->width) ||
        !get_int(loader, json, parent, "height", MIN_MAP_H, MAX_MAP_CELLS, &map->height)) {
        return false;
    }

    if (map->height > MAX_MAP_CELLS / map->width) {
        return fail_field(loader, parent, "is too large: width times height can be up to 10000");
    }

    const cJSON *attributes = get_list(loader, json, parent, "attributes", 1, MAX_TILES);

    return attributes != NULL && load_attributes(loader, attributes, index, set) && load_image(loader, tiles, &sheet) &&
           cut_grid(loader, tiles, "tile", sheet, TILE_SIZE, TILE_SIZE, set->tiles, set->count) &&
           load_cells(loader, cells, set->count, map);
}

static bool load_maps(loader_t *loader, const cJSON *root)
{
    const cJSON *list = get_list(loader, root, "", "maps", MAP_COUNT, MAP_COUNT), *item;
    int index = 0;

    if (list == NULL) {
        return false;
    }

    cJSON_ArrayForEach (item, list) {
        if (!load_map(loader, item, index++)) {
            return false;
        }
    }

    return true;
}

/* ---- fonts ---- */

/* The original loads the second font twice, and then adds 4 to all colours of the copy but 0. fnt_LoadFont,
 * SKATE 1db6:000a */
static bool recolor_font(loader_t *loader, const font_t *font, const image_t *image, font_t *copy)
{
    size_t size = (size_t)image->width * (size_t)image->height;
    uint8_t *pixels = malloc(size);

    if (pixels == NULL) {
        return fail(loader, "%s: out of memory", loader->directory);
    }

    for (size_t i = 0; i < size; i++) {
        uint8_t number = image->pixels[i];
        pixels[i] = (uint8_t)(number == 0 ? 0 : number + FONT_COLOR_STEP);
    }

    loader->assets->recolored = pixels;
    *copy = *font;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        copy->glyphs[i].pixels = pixels + (font->glyphs[i].pixels - image->pixels);
    }

    return true;
}

static bool load_fonts(loader_t *loader, const cJSON *root)
{
    const cJSON *list = get_list(loader, root, "", "fonts", FONT_FILE_COUNT, FONT_FILE_COUNT), *item;
    font_t *fonts = loader->assets->fonts;
    const image_t *image;
    int index = 0;

    if (list == NULL) {
        return false;
    }

    cJSON_ArrayForEach (item, list) {
        font_t *font = &fonts[index];
        char parent[MAX_FIELD_TEXT];
        snprintf(parent, sizeof parent, "fonts[%d]", index++);
        const char *file = get_file_name(loader, item, parent, "file");

        if (file == NULL || !get_int(loader, item, parent, "w", 1, MAX_GLYPH, &font->width) ||
            !get_int(loader, item, parent, "h", 1, MAX_GLYPH, &font->height) || !load_image(loader, file, &image) ||
            !cut_grid(loader, file, "glyph", image, font->width, font->height, font->glyphs, GLYPH_COUNT)) {
            return false;
        }
    }

    const image_t *last = &loader->assets->images[loader->assets->image_count - 1];
    return recolor_font(loader, &fonts[FONT_FILE_COUNT - 1], last, &fonts[FONT_FILE_COUNT]);
}

/* ---- the whole folder ---- */

static cJSON *load_manifest(loader_t *loader)
{
    char path[MAX_PATH_TEXT];
    size_t size;

    if (!make_path(loader, path, MANIFEST_NAME)) {
        return NULL;
    }

    char *text = (char *)read_file(path, &size);

    if (text == NULL) {
        fail(loader, "%s: cannot read it. --extract makes the assets folder from the game's own files.", path);
        return NULL;
    }

    const char *end = text;
    cJSON *root = cJSON_ParseWithOpts(text, &end, 1);

    if (root == NULL) {
        int line = 1;

        for (const char *at = text; at < end; at++) {
            line += *at == '\n';
        }

        fail(loader, "%s: not valid JSON near line %d", path, line);
    }

    free(text);
    return root;
}

static bool check_game(loader_t *loader, const cJSON *root)
{
    const char *game = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "game"));

    if (game == NULL || strcmp(game, MANIFEST_GAME) != 0) {
        return fail_field(loader, "game", "is not \"" MANIFEST_GAME "\": this is the art of another game");
    }

    return true;
}

static bool load_all(loader_t *loader, const cJSON *root)
{
    int version;

    return check_game(loader, root) &&
           get_int(loader, root, "", "version", MANIFEST_VERSION, MANIFEST_VERSION, &version) &&
           load_sheets(loader, root) && load_panel(loader, root) && load_maps(loader, root) && load_fonts(loader, root);
}

assets_t *assets_load(const char *directory, char *error, size_t error_size)
{
    loader_t loader;

    loader.directory = directory;
    loader.error = error;
    loader.error_size = error_size;
    loader.assets = NULL;
    colors_for_images(loader.palette);

    cJSON *root = load_manifest(&loader);

    if (root == NULL) {
        return NULL;
    }

    loader.assets = calloc(1, sizeof *loader.assets);

    if (loader.assets == NULL) {
        fail(&loader, "%s: out of memory", directory);
    } else if (!load_all(&loader, root)) {
        assets_free(loader.assets);
        loader.assets = NULL;
    }

    cJSON_Delete(root);
    return loader.assets;
}

void assets_free(assets_t *assets)
{
    if (assets == NULL) {
        return;
    }

    for (int i = 0; i < assets->image_count; i++) {
        image_free(&assets->images[i]);
    }

    free(assets->recolored);
    free(assets->sprites);
    free(assets);
}
