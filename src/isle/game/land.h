/* land.h: the ground of the island, where one may build, and the crops. */
#ifndef ISLE_GAME_LAND_H
#define ISLE_GAME_LAND_H

#include "isle/game/game.h"

/* Classes of the ground */
enum {
    GROUND_WALKABLE = 2,
    GROUND_FIRM = 3,
    GROUND_FERTILE = 4,
    TILE_GRASS = 2,
    TILE_FIRST_CROP = 0xCC
};

/* The number of the cell under a point of the map; it may be outside the map. */
int land_cell(const game_t *g, int x, int y);

/* The tile of a cell by number; 0 outside of the map's memory, which is counted. */
uint8_t land_tile(game_t *g, int cell);
void land_set_tile(game_t *g, int cell, uint8_t tile);

/* 0 is water, or off the map. GroundAt, ISLE 1000:29f1 */
int land_ground_at(const game_t *g, int x, int y);

/* A home needs fertile ground, any other building only firm ground, and the cell must be free. CanBuildAt,
 * ISLE 1000:1f2b */
bool land_can_build(const game_t *g, int x, int y, object_kind_t kind);

/* The cells round a building at a point are taken, and their crops become grass. eng_AddBuildingArea, ISLE 1f50:22af, and
 * eng_AddHomeArea, ISLE 1f50:2376 */
void land_add_building(game_t *g, int x, int y);
void land_add_home(game_t *g, int x, int y);

/* eng_RemoveBuildingArea, ISLE 1f50:231c, and eng_RemoveHomeArea, ISLE 1f50:23f1 */
void land_remove_building(game_t *g, int x, int y);
void land_remove_home(game_t *g, int x, int y);

/* eng_ClearAreaMaps, ISLE 1f50:2655 */
void land_clear(game_t *g);

/* Works out again from the objects which cells are taken. eng_RebuildAreaMaps, ISLE 1f50:2685, and RebuildAreaMaps,
 * ISLE 1000:5c1c */
void land_rebuild(game_t *g);

/* eng_GrowCrops, ISLE 1f50:0aa8 */
void land_grow_crops(game_t *g);

#endif
