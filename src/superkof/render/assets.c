#include "superkof/render/assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/manifest.h"
#include "common/read_file.h"

enum {
    MANIFEST_VERSION = 1,
    MAX_COORDINATE = 16384,
    MAX_DRAW_OFFSET = 320
};

typedef struct loader {
    assets_t *assets;
    const manifest_t *manifest;
} loader_t;

static bool load_image(loader_t *loader, const char *file, const image_t **result)
{
    assets_t *assets = loader->assets;
    image_t *image = &assets->images[assets->image_count];
    char path[MANIFEST_MAX_PATH];
    if (!manifest_path(loader->manifest, path, file) ||
        !image_load(image, path, &assets->palette, loader->manifest->error, loader->manifest->error_size)) {
        return false;
    }
    assets->image_count++;
    *result = image;
    return true;
}

/* ---- images ---- */

static bool get_list(loader_t *loader,
                     const cJSON *object,
                     const char *parent,
                     const char *name,
                     int min,
                     int max,
                     const cJSON **list,
                     int *count)
{
    *list = manifest_list(loader->manifest, object, parent, name, min, max);
    *count = cJSON_GetArraySize(*list);
    return *list != NULL;
}

static bool load_frame(loader_t *loader,
                       const cJSON *json,
                       const char *field,
                       const char *file,
                       int index,
                       const image_t *sheet,
                       sprite_frame_t *frame)
{
    int x = 0, y = 0, width = 0, height = 0, dx = 0, dy = 0, cols = 0, rows = 0;

    if (!manifest_int(loader->manifest, json, field, "x", 0, MAX_COORDINATE, &x) ||
        !manifest_int(loader->manifest, json, field, "y", 0, MAX_COORDINATE, &y) ||
        !manifest_int(loader->manifest, json, field, "w", 1, MAX_COORDINATE, &width) ||
        !manifest_int(loader->manifest, json, field, "h", 1, MAX_COORDINATE, &height) ||
        !manifest_int(loader->manifest, json, field, "dx", -MAX_DRAW_OFFSET, MAX_DRAW_OFFSET, &dx) ||
        !manifest_int(loader->manifest, json, field, "dy", -MAX_DRAW_OFFSET, MAX_DRAW_OFFSET, &dy) ||
        !manifest_int(loader->manifest, json, field, "cols", 1, 40, &cols) ||
        !manifest_int(loader->manifest, json, field, "rows", 1, 200, &rows)) {
        return false;
    }
    if (!image_view_make(sheet, x, y, width, height, &frame->view)) {
        return manifest_fail(loader->manifest, "%s/%s: frame %d (%dx%d at %d,%d) is outside the %dx%d image",
                             loader->manifest->folder, file, index, width, height, x, y, sheet->width, sheet->height);
    }
    frame->draw_dx = (int16_t)dx;
    frame->draw_dy = (int16_t)dy;
    frame->cols = (int16_t)cols;
    frame->rows = (int16_t)rows;
    return true;
}

/* A {file, frames} entry. "parent" is its name in messages. */
static bool load_frames(loader_t *loader,
                        const cJSON *json,
                        const char *parent,
                        int min,
                        int max,
                        sprite_frame_t *frames,
                        int *count)
{
    const char *file = manifest_file_name(loader->manifest, json, parent, "file");
    const cJSON *list, *item;
    const image_t *sheet;
    if (file == NULL || !get_list(loader, json, parent, "frames", min, max, &list, count) ||
        !load_image(loader, file, &sheet)) {
        return false;
    }

    int index = 0;
    cJSON_ArrayForEach (item, list) {
        char field[MANIFEST_MAX_FIELD];
        snprintf(field, sizeof field, "%s.frames[%d]", parent, index);
        if (!load_frame(loader, item, field, file, index, sheet, &frames[index])) {
            return false;
        }
        index++;
    }
    return true;
}

static bool load_sprites(loader_t *loader, const cJSON *root)
{
    const cJSON *list, *item;
    int count, index = 0;
    if (!get_list(loader, root, "", "sprites", SPRITE_COUNT, SPRITE_COUNT, &list, &count)) {
        return false;
    }
    cJSON_ArrayForEach (item, list) {
        char field[MANIFEST_MAX_FIELD];
        sprite_t *sprite = &loader->assets->sprites[index];
        snprintf(field, sizeof field, "sprites[%d]", index);
        if (!load_frames(loader, item, field, 1, MAX_SPRITE_FRAMES, sprite->frames, &sprite->frame_count)) {
            return false;
        }
        index++;
    }
    return true;
}

static bool load_tile(loader_t *loader,
                      const cJSON *json,
                      const char *parent,
                      const char *file,
                      int index,
                      const image_t *sheet,
                      tile_t *tile)
{
    char field[MANIFEST_MAX_FIELD];
    const cJSON *list, *item;
    int attribute = 0, count = 0, frame = 0;
    snprintf(field, sizeof field, "%s.tiles[%d]", parent, index);
    if (!manifest_int(loader->manifest, json, field, "attribute", 0, 255, &attribute) ||
        !get_list(loader, json, field, "frames", 1, MAX_TILE_FRAMES, &list, &count)) {
        return false;
    }
    tile->attribute = (uint8_t)attribute;
    tile->frame_count = (uint8_t)count;

    cJSON_ArrayForEach (item, list) {
        int x = 0, y = 0;
        snprintf(field, sizeof field, "%s.tiles[%d].frames[%d]", parent, index, frame);
        if (!manifest_int(loader->manifest, item, field, "x", 0, MAX_COORDINATE, &x) ||
            !manifest_int(loader->manifest, item, field, "y", 0, MAX_COORDINATE, &y)) {
            return false;
        }
        if (!image_view_make(sheet, x, y, TILE_SIZE, TILE_SIZE, &tile->frames[frame])) {
            return manifest_fail(loader->manifest, "%s/%s: tile %d frame %d (at %d,%d) is outside the %dx%d image",
                                 loader->manifest->folder, file, index, frame, x, y, sheet->width, sheet->height);
        }
        frame++;
    }
    return true;
}

static bool load_tile_sets(loader_t *loader, const cJSON *root)
{
    const cJSON *sets, *set_json;
    int set_count, set_index = 0;
    if (!get_list(loader, root, "", "tile_sets", TILE_SET_COUNT, TILE_SET_COUNT, &sets, &set_count)) {
        return false;
    }
    cJSON_ArrayForEach (set_json, sets) {
        char field[MANIFEST_MAX_FIELD];
        const cJSON *tiles, *tile_json;
        const image_t *sheet;
        tile_set_t *set = &loader->assets->tile_sets[set_index];
        int index = 0;
        snprintf(field, sizeof field, "tile_sets[%d]", set_index);
        const char *file = manifest_file_name(loader->manifest, set_json, field, "file");
        if (file == NULL || !get_list(loader, set_json, field, "tiles", 1, MAX_TILES, &tiles, &set->tile_count) ||
            !load_image(loader, file, &sheet)) {
            return false;
        }
        cJSON_ArrayForEach (tile_json, tiles) {
            if (!load_tile(loader, tile_json, field, file, index, sheet, &set->tiles[index])) {
                return false;
            }
            index++;
        }
        set_index++;
    }
    return true;
}

static bool load_pictures(loader_t *loader, const cJSON *root)
{
    static const char *const names[PICTURE_COUNT] = {"help", "map", "title", "victory"};
    const cJSON *pictures = cJSON_GetObjectItemCaseSensitive(root, "pictures");
    for (int i = 0; i < PICTURE_COUNT; i++) {
        char field[MANIFEST_MAX_FIELD];
        const image_t *image;
        snprintf(field, sizeof field, "pictures.%s", names[i]);
        const char *file =
            manifest_file_name_in(loader->manifest, cJSON_GetObjectItemCaseSensitive(pictures, names[i]), field);
        if (file == NULL || !load_image(loader, file, &image)) {
            return false;
        }
        if (image->width != PICTURE_W || image->height != PICTURE_H) {
            return manifest_fail(loader->manifest, "%s/%s: must be %dx%d pixels, not %dx%d", loader->manifest->folder,
                                 file, PICTURE_W, PICTURE_H, image->width, image->height);
        }
        image_view_make(image, 0, 0, PICTURE_W, PICTURE_H, &loader->assets->pictures[i]);
    }
    return true;
}

/* ---- levels: 10 lines of hexadecimal tile numbers, one line per map row from the top ---- */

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

/* Reads one line into a map row and moves *cursor to the next line. Returns NULL, or what is wrong. */
static const char *parse_level_row(const char **cursor, int tile_count, level_map_t *map, int row)
{
    const char *at = *cursor;
    int col = 0;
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
        if (value < 0 || !(is_blank(*at) || *at == '\n' || *at == '\0')) {
            return "expected tile numbers of two hexadecimal digits, separated by spaces";
        }
        if (value >= tile_count) {
            return "has a tile number that this level's tile set lacks";
        }
        if (col >= MAX_MAP_COLS) {
            return "has too many tiles (a row holds up to 201)";
        }
        map->tiles[col++][row] = (uint8_t)value;
    }

    if (row == 0) {
        map->width = col;
    }
    if (col < MIN_MAP_COLS) {
        return "has too few tiles (a row needs at least 12)";
    }
    if (col != map->width) {
        return "has a different number of tiles than line 1";
    }
    *cursor = *at == '\n' ? at + 1 : at;
    return NULL;
}

static const char *parse_level(const char *text, int tile_count, level_map_t *map, int *line)
{
    const char *cursor = text;
    for (int row = 0; row < MAP_ROWS; row++) {
        *line = row + 1;
        if (*cursor == '\0') {
            return "is missing (a level has 10 rows)";
        }
        const char *problem = parse_level_row(&cursor, tile_count, map, row);
        if (problem != NULL) {
            return problem;
        }
    }
    *line = MAP_ROWS + 1;
    while (is_blank(*cursor) || *cursor == '\n') {
        cursor++;
    }
    return *cursor == '\0' ? NULL : "is one too many (a level has 10 rows)";
}

static bool load_levels(loader_t *loader, const cJSON *root, const uint8_t *level_tile_set)
{
    const cJSON *list, *item;
    int count, index = 0;
    if (!get_list(loader, root, "", "levels", LEVEL_COUNT, LEVEL_COUNT, &list, &count)) {
        return false;
    }
    cJSON_ArrayForEach (item, list) {
        char field[MANIFEST_MAX_FIELD], path[MANIFEST_MAX_PATH];
        snprintf(field, sizeof field, "levels[%d]", index);
        const char *file = manifest_file_name_in(loader->manifest, item, field);
        if (file == NULL || !manifest_path(loader->manifest, path, file)) {
            return false;
        }
        size_t size;
        char *text = (char *)read_file(path, &size);
        if (text == NULL) {
            return manifest_fail(loader->manifest, "%s: cannot read this level", path);
        }
        int line = 0;
        const char *problem = parse_level(text, loader->assets->tile_sets[level_tile_set[index]].tile_count,
                                          &loader->assets->levels[index], &line);
        free(text);
        if (problem != NULL) {
            return manifest_fail(loader->manifest, "%s: line %d %s", path, line, problem);
        }
        index++;
    }
    return true;
}

/* ---- the whole set ---- */

static bool check_game(loader_t *loader, const cJSON *root)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "game");
    const char *game = cJSON_GetStringValue(item);

    if (item != NULL && (game == NULL || strcmp(game, MANIFEST_GAME) != 0)) {
        return manifest_fail_field(loader->manifest, "game",
                                   "is not \"" MANIFEST_GAME "\": this is the art of another game");
    }

    return true;
}

/* The order fixes the palette, so every host numbers the colours alike. */
static bool load_all(loader_t *loader, const cJSON *root, const uint8_t *level_tile_set)
{
    assets_t *assets = loader->assets;
    int version, count;
    return check_game(loader, root) &&
           manifest_int(loader->manifest, root, "", "version", MANIFEST_VERSION, MANIFEST_VERSION, &version) &&
           load_sprites(loader, root) &&
           load_frames(loader, cJSON_GetObjectItemCaseSensitive(root, "projectiles"), "projectiles", PROJECTILE_COUNT,
                       PROJECTILE_COUNT, assets->projectiles, &count) &&
           load_frames(loader, cJSON_GetObjectItemCaseSensitive(root, "digits"), "digits", DIGIT_COUNT, DIGIT_COUNT,
                       assets->digits, &count) &&
           load_tile_sets(loader, root) && load_pictures(loader, root) && load_levels(loader, root, level_tile_set);
}

assets_t *assets_load(const char *directory, const uint8_t level_tile_set[LEVEL_COUNT], char *error, size_t error_size)
{
    manifest_t manifest;
    loader_t loader;
    loader.assets = NULL;
    manifest.folder = directory;
    manifest.file = MANIFEST_NAME;
    manifest.error = error;
    manifest.error_size = error_size;
    loader.manifest = &manifest;
    cJSON *root =
        manifest_load(&manifest, "not found. superkof --extract creates the assets folder from your MONKEY.RSC.");
    if (root == NULL) {
        return NULL;
    }

    loader.assets = calloc(1, sizeof *loader.assets);
    if (loader.assets == NULL) {
        manifest_fail(&manifest, "%s: out of memory", directory);
        cJSON_Delete(root);
        return NULL;
    }
    palette_init(&loader.assets->palette);

    bool ok = load_all(&loader, root, level_tile_set);
    cJSON_Delete(root);
    if (!ok) {
        assets_free(loader.assets);
        return NULL;
    }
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
    free(assets);
}
