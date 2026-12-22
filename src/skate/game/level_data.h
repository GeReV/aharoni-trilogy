/* level_data.h: where each level starts and what is in it. */
#ifndef SKATE_GAME_LEVEL_DATA_H
#define SKATE_GAME_LEVEL_DATA_H

#include <stdint.h>

#include "skate/game/game.h"

/* The level's start: its background colour, where the skater starts, and its actors, appended in the original's
 * order. The body of lvl_Init's "case Level of", SKATE 1000:75fa */
void level_data_place(game_t *g, uint8_t from_level, uint8_t level);

#endif
