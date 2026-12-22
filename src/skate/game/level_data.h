/* level_data.h: where each level starts and what is in it. */
#ifndef SKATE_GAME_LEVEL_DATA_H
#define SKATE_GAME_LEVEL_DATA_H

#include <stdint.h>

#include "skate/game/game.h"

typedef struct point {
    int16_t x, y;
} point_t;

/* Where level 7's flyer goes, numbered from 1 as in the original. lvl_L7Waypoints, SKATE 20f7:0470 */
extern const point_t level_l7_waypoints[8];

/* The block that closes level 4's boss in. lvl_PlaceBossBlockL4, SKATE 1000:2302 */
void level_place_boss_block_l4(game_t *g);

/* The level's start: its background colour, where the skater starts, and its actors, appended in the original's
 * order. The body of lvl_Init's "case Level of", SKATE 1000:75fa */
void level_data_place(game_t *g, uint8_t from_level, uint8_t level);

#endif
