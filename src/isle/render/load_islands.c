#include "isle/render/load_islands.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/read_file.h"
#include "isle/render/images.h"

typedef struct loader {
    const manifest_t *manifest; /* of the island's own file */
    island_t *island;
} loader_t;

/* ---- the map ---- */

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

static bool load_cells(const manifest_t *manifest, const char *file, int tile_count, tile_map_t *map)
{
    char path[MANIFEST_MAX_PATH];
    size_t size;

    if (!manifest_path(manifest, path, file)) {
        return false;
    }

    char *text = (char *)read_file(path, &size);

    if (text == NULL) {
        return manifest_fail(manifest, "%s: cannot read this map", path);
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
        loaded = manifest_fail(manifest, "%s: line %d %s", path, row, problem);
    } else if (row < map->height || *cursor != '\0') {
        loaded = manifest_fail(manifest, "%s: must have %d lines, as high as the map is", path, map->height);
    }

    free(text);
    return loaded;
}

/* ---- what stands on it ---- */

bool load_numbers(const manifest_t *manifest,
                  const cJSON *list,
                  const char *field,
                  int count,
                  int min,
                  int max,
                  int *numbers)
{
    const cJSON *item;
    char problem[MANIFEST_MAX_FIELD];
    int used = 0;

    snprintf(problem, sizeof problem, "must be a list of %d whole numbers from %d to %d", count, min, max);

    if (!cJSON_IsArray(list) || cJSON_GetArraySize(list) != count) {
        return manifest_fail_field(manifest, field, problem);
    }

    cJSON_ArrayForEach (item, list) {
        if (!cJSON_IsNumber(item) || item->valuedouble < min || item->valuedouble > max ||
            item->valuedouble != (double)(int)item->valuedouble) {
            return manifest_fail_field(manifest, field, problem);
        }

        numbers[used++] = (int)item->valuedouble;
    }

    return true;
}

/* One of the original's 16-bit numbers. */
static bool load_word(const loader_t *loader, const cJSON *json, const char *parent, const char *name, int16_t *word)
{
    int value;

    if (!manifest_int(loader->manifest, json, parent, name, INT16_MIN, INT16_MAX, &value)) {
        return false;
    }

    *word = (int16_t)value;
    return true;
}

static bool load_words(const loader_t *loader,
                       const cJSON *json,
                       const char *parent,
                       const char *name,
                       int16_t *first,
                       int16_t *second)
{
    char field[MANIFEST_MAX_FIELD];
    int values[2];

    snprintf(field, sizeof field, "%s.%s", parent, name);

    if (!load_numbers(loader->manifest, cJSON_GetObjectItemCaseSensitive(json, name), field, 2, INT16_MIN, INT16_MAX,
                      values)) {
        return false;
    }

    *first = (int16_t)values[0];
    *second = (int16_t)values[1];
    return true;
}

static bool load_extra(const loader_t *loader, const cJSON *json, const char *parent, object_extra_t *extra)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "extra"));
    bool good = text != NULL && strlen(text) == (size_t)2 * OBJECT_EXTRA_SIZE;

    for (int i = 0; good && i < OBJECT_EXTRA_SIZE; i++) {
        int high = hex_digit(text[(size_t)i * 2]), low = hex_digit(text[(size_t)i * 2 + 1]);
        good = high >= 0 && low >= 0;
        extra->bytes[i] = (uint8_t)(good ? high * 16 + low : 0);
    }

    if (!good) {
        char field[MANIFEST_MAX_FIELD];
        snprintf(field, sizeof field, "%s.extra", parent);
        return manifest_fail_field(loader->manifest, field, "must be 32 hexadecimal digits in quotes");
    }

    return true;
}

/* The numbers of kinds and modes have gaps. */
static bool
is_known(const loader_t *loader, const char *parent, const char *name, int value, const int *gaps, int count)
{
    for (int i = 0; i < count; i++) {
        if (value == gaps[i]) {
            char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];
            snprintf(field, sizeof field, "%s.%s", parent, name);
            snprintf(problem, sizeof problem, "is %d, which does not exist", value);
            return manifest_fail_field(loader->manifest, field, problem);
        }
    }

    return true;
}

static bool load_owner(const loader_t *loader, const cJSON *json, const char *parent, object_t *object)
{
    int owner;

    if (!manifest_int(loader->manifest, json, parent, "owner", 0, OWNER_NOBODY, &owner)) {
        return false;
    }

    /* Ships, sites, units and buildings are always one side's, and are drawn with its flag or fight for it. */
    if (owner > OWNER_COMPUTER && (owner != OWNER_NOBODY || object->kind >= KIND_SHIP)) {
        char field[MANIFEST_MAX_FIELD];
        snprintf(field, sizeof field, "%s.owner", parent);
        return manifest_fail_field(
            loader->manifest, field,
            "must be 0 (the player), 1 (the computer) or, but not for a unit, building or ship, 5 (nobody)");
    }

    object->owner = (uint8_t)owner;
    return true;
}

static bool load_picture(const loader_t *loader, const cJSON *json, const char *parent, object_t *object)
{
    if (!load_word(loader, json, parent, "image", &object->image) ||
        !load_word(loader, json, parent, "frame", &object->frame)) {
        return false;
    }

    /* A unit is also drawn highlighted, with the picture so many further on. */
    bool is_unit = object->kind >= KIND_PEASANT && object->kind <= KIND_SPY;
    int limit = is_unit ? IMAGE_COUNT - SET_HIGHLIGHTED * SIDE_IMAGES : IMAGE_COUNT;
    int number = object->image + object->frame;

    /* The other kinds are not drawn, and hold leftovers. */
    if (object->kind > KIND_FREE && (number < 0 || number >= limit)) {
        char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];
        snprintf(field, sizeof field, "%s.image", parent);
        snprintf(problem, sizeof problem, "plus frame must be a picture's number, from 0 to %d%s", limit - 1,
                 is_unit ? " for a unit" : "");
        return manifest_fail_field(loader->manifest, field, problem);
    }

    return true;
}

static bool load_object(const loader_t *loader, const cJSON *json, const char *parent, object_t *object)
{
    static const int no_kinds[] = {1, 12, 15, 16}, no_modes[] = {1, 10};
    const manifest_t *manifest = loader->manifest;
    const tile_map_t *map = &loader->island->map;
    int x, y, kind, order, mode, building, facing;

    if (!manifest_int(manifest, json, parent, "x", 0, map->width * TILE_SIZE - 1, &x) ||
        !manifest_int(manifest, json, parent, "y", 0, map->height * TILE_SIZE - 1, &y) ||
        !manifest_int(manifest, json, parent, "kind", 0, KIND_HEALING, &kind) ||
        !manifest_int(manifest, json, parent, "order", 0, ORDER_WAIT_ATTACK, &order) ||
        !manifest_int(manifest, json, parent, "mode", 0, MODE_OBSTACLE, &mode) ||
        !manifest_int(manifest, json, parent, "building", 0, 1, &building) ||
        !manifest_int(manifest, json, parent, "facing", -1, 0, &facing) ||
        !is_known(loader, parent, "kind", kind, no_kinds, sizeof no_kinds / sizeof no_kinds[0]) ||
        !is_known(loader, parent, "mode", mode, no_modes, sizeof no_modes / sizeof no_modes[0])) {
        return false;
    }

    object->x = (int16_t)x;
    object->y = (int16_t)y;
    object->kind = (int8_t)kind;
    object->order = (int8_t)order;
    object->mode = (uint8_t)mode;
    object->building = building != 0;
    object->facing = (int8_t)facing;

    return load_owner(loader, json, parent, object) &&
           load_words(loader, json, parent, "step", &object->step_x, &object->step_y) &&
           load_words(loader, json, parent, "dest", &object->dest_x, &object->dest_y) &&
           load_picture(loader, json, parent, object) && load_word(loader, json, parent, "full_hp", &object->full_hp) &&
           load_word(loader, json, parent, "hp", &object->hp) && load_extra(loader, json, parent, &object->extra) &&
           load_word(loader, json, parent, "strength", &object->strength);
}

static bool load_objects(const loader_t *loader, const cJSON *root)
{
    const cJSON *list = manifest_list(loader->manifest, root, "", "objects", 0, MAX_OBJECTS), *item;
    island_t *island = loader->island;

    if (list == NULL) {
        return false;
    }

    island->object_count = 0;

    cJSON_ArrayForEach (item, list) {
        char parent[MANIFEST_MAX_FIELD];
        snprintf(parent, sizeof parent, "objects[%d]", island->object_count);
        island->object_count++;

        if (!load_object(loader, item, parent, &island->objects[island->object_count])) {
            return false;
        }
    }

    return true;
}

static int count_objects(const island_t *island, int owner, int kind)
{
    int count = 0;

    for (int i = 1; i <= island->object_count; i++) {
        count += island->objects[i].owner == owner && island->objects[i].kind == kind;
    }

    return count;
}

/* The game counts on these numbers, and changes them as objects come and go. */
static bool load_counts(const loader_t *loader, const cJSON *json, int index)
{
    char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];
    int counts[SIDE_KINDS];

    snprintf(field, sizeof field, "sides[%d].count", index);

    if (!load_numbers(loader->manifest, cJSON_GetObjectItemCaseSensitive(json, "count"), field, SIDE_KINDS, 0,
                      MAX_OBJECTS, counts)) {
        return false;
    }

    for (int i = 0; i < SIDE_KINDS; i++) {
        int there = count_objects(loader->island, index, KIND_PEASANT + i);

        if (counts[i] != there) {
            snprintf(field, sizeof field, "sides[%d].count[%d]", index, i);
            snprintf(problem, sizeof problem, "must be %d: this side has so many objects of kind %d", there,
                     KIND_PEASANT + i);
            return manifest_fail_field(loader->manifest, field, problem);
        }

        loader->island->sides[index].count[i] = (int16_t)counts[i];
    }

    return true;
}

static bool load_side(const loader_t *loader, const cJSON *json, int index)
{
    const tile_map_t *map = &loader->island->map;
    side_t *side = &loader->island->sides[index];
    char parent[MANIFEST_MAX_FIELD];

    snprintf(parent, sizeof parent, "sides[%d]", index);

    if (!load_word(loader, json, parent, "grow_limit", &side->grow_limit) ||
        !load_words(loader, json, parent, "home", &side->home_x, &side->home_y)) {
        return false;
    }

    if (side->home_x < 0 || side->home_x >= map->width * TILE_SIZE || side->home_y < 0 ||
        side->home_y >= map->height * TILE_SIZE) {
        snprintf(parent, sizeof parent, "sides[%d].home", index);
        return manifest_fail_field(loader->manifest, parent, "is off the map");
    }

    return load_counts(loader, json, index);
}

static bool load_start(const manifest_t *manifest, const char *file, island_t *island)
{
    manifest_t own = *manifest;
    loader_t loader;

    own.file = file;
    loader.manifest = &own;
    loader.island = island;

    cJSON *root = manifest_load(&own, "cannot read this island");

    if (root == NULL) {
        return false;
    }

    const cJSON *sides = manifest_list(&own, root, "", "sides", 2, 2);
    bool loaded = sides != NULL && load_objects(&loader, root) && load_side(&loader, cJSON_GetArrayItem(sides, 0), 0) &&
                  load_side(&loader, cJSON_GetArrayItem(sides, 1), 1);
    cJSON_Delete(root);
    return loaded;
}

/* ---- all of them ---- */

/* The game's rules know the sizes, so they are in the manifest only to be seen. */
static bool load_size(const manifest_t *manifest, const cJSON *json, const char *parent, const char *name, int size)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, name);

    if (!cJSON_IsNumber(item) || item->valuedouble != size) {
        char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];
        snprintf(field, sizeof field, "%s.%s", parent, name);
        snprintf(problem, sizeof problem, "must be %d, the original's", size);
        return manifest_fail_field(manifest, field, problem);
    }

    return true;
}

static bool load_island(const manifest_t *manifest, const cJSON *json, int index, int tile_count, island_t *island)
{
    char parent[MANIFEST_MAX_FIELD];

    snprintf(parent, sizeof parent, "islands[%d]", index);
    const char *cells = manifest_file_name(manifest, json, parent, "map");
    const char *start = cells != NULL ? manifest_file_name(manifest, json, parent, "start") : NULL;

    if (start == NULL || !load_size(manifest, json, parent, "width", island_sizes[index][0]) ||
        !load_size(manifest, json, parent, "height", island_sizes[index][1])) {
        return false;
    }

    island->map.width = island_sizes[index][0];
    island->map.height = island_sizes[index][1];
    return load_cells(manifest, cells, tile_count, &island->map) && load_start(manifest, start, island);
}

bool load_islands(const manifest_t *manifest, const cJSON *root, int tile_count, island_t *islands)
{
    const cJSON *list = manifest_list(manifest, root, "", "islands", ISLAND_COUNT, ISLAND_COUNT), *item;
    int index = 0;

    if (list == NULL) {
        return false;
    }

    cJSON_ArrayForEach (item, list) {
        if (!load_island(manifest, item, index, tile_count, &islands[index])) {
            return false;
        }

        index++;
    }

    return true;
}
