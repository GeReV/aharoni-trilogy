#include "isle/render/assets.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/indexed_png.h"
#include "common/manifest.h"
#include "isle/render/colors.h"
#include "isle/render/load_islands.h"

enum {
    MAX_COORDINATE = 4096,
    PER_ROW = 16, /* tiles or glyphs */
    MAX_GLYPH = 32, /* pixels a side; the original's are 8 */
    LAST_TERRAIN = 4
};

typedef struct loader {
    assets_t *assets;
    const manifest_t *manifest;
    uint8_t palettes[PALETTE_COUNT][256][3];
} loader_t;

static bool load_image(loader_t *loader, const char *file, image_palette_t palette, const image_t **result)
{
    assets_t *assets = loader->assets;
    image_t *image = &assets->images[assets->image_count];
    char path[MANIFEST_MAX_PATH];

    if (!manifest_path(loader->manifest, path, file) ||
        !indexed_png_load(image, path, (const uint8_t(*)[3])loader->palettes[palette], loader->manifest->error,
                          loader->manifest->error_size)) {
        return false;
    }

    assets->image_count++;
    *result = image;
    return true;
}

/* ---- images ---- */

static bool load_sprite(loader_t *loader,
                        const cJSON *json,
                        const char *parent,
                        const char *file,
                        const image_t *sheet,
                        sprite_t *sprite)
{
    int x = 0, y = 0, width = 0, height = 0, dx = 0, dy = 0;
    int box_dx = 0, box_dy = 0, box_w = 0, box_h = 0;

    if (!manifest_int(loader->manifest, json, parent, "x", 0, MAX_COORDINATE, &x) ||
        !manifest_int(loader->manifest, json, parent, "y", 0, MAX_COORDINATE, &y) ||
        !manifest_int(loader->manifest, json, parent, "w", 1, MAX_SPRITE_W, &width) ||
        !manifest_int(loader->manifest, json, parent, "h", 1, MAX_SPRITE_H, &height) ||
        !manifest_int(loader->manifest, json, parent, "dx", -128, 127, &dx) ||
        !manifest_int(loader->manifest, json, parent, "dy", -128, 127, &dy) ||
        !manifest_int(loader->manifest, json, parent, "box_dx", -128, 127, &box_dx) ||
        !manifest_int(loader->manifest, json, parent, "box_dy", -128, 127, &box_dy) ||
        !manifest_int(loader->manifest, json, parent, "box_w", 1, MAX_SPRITE_W, &box_w) ||
        !manifest_int(loader->manifest, json, parent, "box_h", 1, MAX_SPRITE_H, &box_h)) {
        return false;
    }

    if (!image_view_make(sheet, x, y, width, height, &sprite->view)) {
        return manifest_fail(loader->manifest, "%s/%s: %s (%dx%d at %d,%d) is outside the %dx%d image",
                             loader->manifest->folder, file, parent, width, height, x, y, sheet->width, sheet->height);
    }

    sprite->dx = (int16_t)dx;
    sprite->dy = (int16_t)dy;
    sprite->box_dx = (int16_t)box_dx;
    sprite->box_dy = (int16_t)box_dy;
    sprite->box_w = (int16_t)box_w;
    sprite->box_h = (int16_t)box_h;
    return true;
}

static bool load_sheet(loader_t *loader, const cJSON *json, int index, sprite_t *sprites)
{
    int count = sheet_infos[index].sprite_count, number = 0;
    char parent[MANIFEST_MAX_FIELD];
    const cJSON *item;
    const image_t *sheet;

    snprintf(parent, sizeof parent, "sheets[%d]", index);
    const char *file = manifest_file_name(loader->manifest, json, parent, "file");
    const cJSON *list = file != NULL ? manifest_list(loader->manifest, json, parent, "sprites", count, count) : NULL;

    if (list == NULL || !load_image(loader, file, sheet_infos[index].palette, &sheet)) {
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
    const cJSON *list = manifest_list(loader->manifest, root, "", "sheets", SHEET_COUNT, SHEET_COUNT), *item;
    int total = 0, first = 0, index = 0;

    if (list == NULL) {
        return false;
    }

    for (int i = 0; i < SHEET_COUNT; i++) {
        total += sheet_infos[i].sprite_count;
    }

    loader->assets->sprites = calloc((size_t)total, sizeof(sprite_t));

    if (loader->assets->sprites == NULL) {
        return manifest_fail(loader->manifest, "%s: out of memory", loader->manifest->folder);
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
        if (!image_view_make(sheet, i % PER_ROW * width, i / PER_ROW * height, width, height, &views[i])) {
            return manifest_fail(loader->manifest, "%s/%s: %s %d is outside the %dx%d image", loader->manifest->folder,
                                 file, what, i, sheet->width, sheet->height);
        }
    }

    return true;
}

static bool load_tiles(loader_t *loader, const cJSON *root)
{
    const cJSON *json = cJSON_GetObjectItemCaseSensitive(root, "tiles"), *item;
    const char *file = manifest_file_name(loader->manifest, json, "tiles", "file");
    const cJSON *table =
        file != NULL ? manifest_list(loader->manifest, json, "tiles", "table", TILE_COUNT, MAX_TILES) : NULL;
    tile_set_t *set = &loader->assets->tiles;
    const image_t *image;
    int index = 0;

    if (table == NULL) {
        return false;
    }

    set->count = cJSON_GetArraySize(table);

    cJSON_ArrayForEach (item, table) {
        char field[MANIFEST_MAX_FIELD];
        int numbers[3];
        snprintf(field, sizeof field, "tiles.table[%d]", index);

        if (!load_numbers(loader->manifest, item, field, 3, 0, 255, numbers)) {
            return false;
        }

        if (numbers[0] > LAST_TERRAIN) {
            return manifest_fail_field(loader->manifest, field, "must begin with a kind of ground from 0 to 4");
        }

        if (numbers[2] > 0 && numbers[1] + numbers[2] > set->count) {
            return manifest_fail_field(loader->manifest, field, "has an animation that goes on after the last tile");
        }

        set->infos[index].terrain = (int8_t)numbers[0];
        set->infos[index].first = (uint8_t)numbers[1];
        set->infos[index].length = (uint8_t)numbers[2];
        index++;
    }

    return load_image(loader, file, PALETTE_GAME, &image) &&
           cut_grid(loader, file, "tile", image, TILE_SIZE, TILE_SIZE, set->tiles, set->count);
}

static bool load_font(loader_t *loader, const cJSON *root)
{
    const cJSON *json = cJSON_GetObjectItemCaseSensitive(root, "font");
    const char *file = manifest_file_name(loader->manifest, json, "font", "file");
    font_t *font = &loader->assets->font;
    const image_t *image;

    return file != NULL && manifest_int(loader->manifest, json, "font", "w", 1, MAX_GLYPH, &font->width) &&
           manifest_int(loader->manifest, json, "font", "h", 1, MAX_GLYPH, &font->height) &&
           load_image(loader, file, PALETTE_GAME, &image) &&
           cut_grid(loader, file, "glyph", image, font->width, font->height, font->glyphs, GLYPH_COUNT);
}

/* ---- the whole folder ---- */

static bool check_game(loader_t *loader, const cJSON *root)
{
    const char *game = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "game"));

    if (game == NULL || strcmp(game, MANIFEST_GAME) != 0) {
        return manifest_fail_field(loader->manifest, "game",
                                   "is not \"" MANIFEST_GAME "\": this is the art of another game");
    }

    return true;
}

static bool load_all(loader_t *loader, const cJSON *root)
{
    int version;

    return check_game(loader, root) &&
           manifest_int(loader->manifest, root, "", "version", MANIFEST_VERSION, MANIFEST_VERSION, &version) &&
           load_sheets(loader, root) && load_tiles(loader, root) && load_font(loader, root) &&
           load_islands(loader->manifest, root, loader->assets->tiles.count, loader->assets->islands);
}

assets_t *assets_load(const char *directory, char *error, size_t error_size)
{
    manifest_t manifest;
    loader_t loader;

    manifest.folder = directory;
    manifest.file = MANIFEST_NAME;
    manifest.error = error;
    manifest.error_size = error_size;
    loader.manifest = &manifest;
    loader.assets = NULL;

    for (int i = 0; i < PALETTE_COUNT; i++) {
        colors_for_images((image_palette_t)i, loader.palettes[i]);
    }

    cJSON *root =
        manifest_load(&manifest, "cannot read it. --extract makes the assets folder from the game's own files.");

    if (root == NULL) {
        return NULL;
    }

    loader.assets = calloc(1, sizeof *loader.assets);

    if (loader.assets == NULL) {
        manifest_fail(&manifest, "%s: out of memory", directory);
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

    free(assets->sprites);
    free(assets);
}
