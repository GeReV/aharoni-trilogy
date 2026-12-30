#include "isle/game/land.h"

#include "isle/game/repairs.h"

#include <string.h>

typedef struct area_size {
    int width, height;
} area_size_t;

static const area_size_t near_building = {3, 3}, near_home = {9, 7};

int land_cell(const game_t *g, int x, int y)
{
    return x / TILE_SIZE * g->map.height + y / TILE_SIZE;
}

uint8_t land_tile(game_t *g, int cell)
{
    if (cell < 0 || cell >= MAX_MAP_CELLS) {
        g->outside_lookups++;
        return 0;
    }

    return g->map.cells[cell];
}

void land_set_tile(game_t *g, int cell, uint8_t tile)
{
    if (cell < 0 || cell >= MAX_MAP_CELLS) {
        g->outside_lookups++;
        return;
    }

    g->map.cells[cell] = tile;
}

static bool is_on_map(const game_t *g, int cell)
{
    return cell >= 0 && cell < g->map.width * g->map.height;
}

int land_ground_at(const game_t *g, int x, int y)
{
    int cell = land_cell(g, x, y);

    return is_on_map(g, cell) ? g->assets->tiles.infos[g->map.cells[cell]].terrain : 0;
}

bool land_can_build(const game_t *g, int x, int y, object_kind_t kind)
{
    int cell = land_cell(g, x, y), ground = land_ground_at(g, x, y);

    if (!is_on_map(g, cell)) {
        return false;
    }

    if (kind == KIND_HOME) {
        return ground >= GROUND_FERTILE && g->build_count[cell] == 0;
    }

    return ground >= GROUND_FIRM && g->block_count[cell] == 0;
}

/* Adds to the counts of a rectangle of cells, which begins at a cell by number. The original wrote anywhere; here what is
 * outside the array is left out. */
static void count_cells(const game_t *g, uint8_t *counts, int cell, area_size_t size, int by)
{
    for (int column = 0; column < size.width; column++) {
        for (int row = 0; row < size.height; row++) {
            int at = cell + column * g->map.height + row;

            if (at >= 0 && at < MAX_MAP_CELLS) {
                counts[at] = (uint8_t)(counts[at] + by);
            }
        }
    }
}

/* The clipping has the original's three mistakes: a rectangle over the left or top edge becomes smaller but does not move,
 * the height is cut with the width of the map, and one that begins on the map may run over its far edge. eng_IncArea,
 * ISLE 1f50:2131 */
static void add_area(const game_t *g, uint8_t *counts, int column, int row, area_size_t size)
{
    int cell = column * g->map.height + row;

    if (column < 0) {
        size.width += column;
    } else if (column >= g->map.width) {
        size.width += g->map.width - 1 - column;
    }

    if (row < 0) {
        size.height += row;
    } else if (row >= g->map.height) {
        size.height += g->map.width - 1 - row;
    }

    count_cells(g, counts, cell, size, 1);
}

/* eng_DecArea, ISLE 1f50:21f0: without any clipping */
static void remove_area(const game_t *g, uint8_t *counts, int column, int row, area_size_t size)
{
    count_cells(g, counts, column * g->map.height + row, size, -1);
}

/* eng_ClearGrowth, ISLE 1f50:224b */
static void clear_crops(game_t *g, int column, int row, area_size_t size)
{
    for (int x = column; x < column + size.width; x++) {
        for (int y = row; y < row + size.height; y++) {
            int cell = x * g->map.height + y;

            if (cell >= 0 && cell < MAX_MAP_CELLS && g->map.cells[cell] >= TILE_FIRST_CROP) {
                g->map.cells[cell] = TILE_GRASS;
            }
        }
    }
}

void land_add_building(game_t *g, int x, int y)
{
    int column = x / TILE_SIZE - 1, row = y / TILE_SIZE - 1;

    add_area(g, g->block_count, column, row, near_building);
    add_area(g, g->build_count, column, row, near_building);
    clear_crops(g, column, row, near_building);
}

void land_add_home(game_t *g, int x, int y)
{
    int column = x / TILE_SIZE, row = y / TILE_SIZE;

    add_area(g, g->block_count, column - 1, row - 1, near_building);
    clear_crops(g, column - 1, row - 1, near_building);
    add_area(g, g->build_count, column - 4, row - 3, near_home);
}

void land_remove_building(game_t *g, int x, int y)
{
    int column = x / TILE_SIZE - 1, row = y / TILE_SIZE - 1;

    remove_area(g, g->block_count, column, row, near_building);
    remove_area(g, g->build_count, column, row, near_building);
}

void land_remove_home(game_t *g, int x, int y)
{
    int column = x / TILE_SIZE, row = y / TILE_SIZE;

    remove_area(g, g->block_count, column - 1, row - 1, near_building);
    remove_area(g, g->build_count, column - 4, row - 3, near_home);
}

void land_clear(game_t *g)
{
    memset(g->build_count, 0, sizeof g->build_count);
    memset(g->block_count, 0, sizeof g->block_count);
}

void land_rebuild(game_t *g)
{
    land_clear(g);

    for (int i = 1; i <= g->object_count; i++) {
        const object_t *o = &g->objects[i];

        if (!o->building || o->kind < KIND_SITE) {
            continue;
        }

        /* Fountains close no land when they are found, and open none when they move on (defect 15). */
        if (o->kind >= KIND_OIL && repair_is_on(g, REPAIR_FOUNTAIN_LAND)) {
            continue;
        }

        if (o->extra.building.real_kind == KIND_HOME) {
            land_add_home(g, o->x, o->y);
        } else {
            land_add_building(g, o->x, o->y);
        }
    }
}

/* Each crop has four tiles that grow into each other, then the reaped field, which becomes grass. */
static uint8_t grown(uint8_t tile)
{
    enum {
        STAGES = 5,
        RIPE = 3
    };

    if (tile < TILE_FIRST_CROP || tile >= TILE_FIRST_CROP + 3 * STAGES) {
        return tile;
    }

    int stage = (tile - TILE_FIRST_CROP) % STAGES;

    if (stage == RIPE) {
        return tile;
    }

    return (uint8_t)(stage > RIPE ? TILE_GRASS : tile + 1);
}

void land_grow_crops(game_t *g)
{
    enum {
        EVERY = 64
    };

    for (int cell = game_random(g, EVERY); cell < g->map.width * g->map.height; cell += EVERY) {
        g->map.cells[cell] = grown(g->map.cells[cell]);
    }
}
