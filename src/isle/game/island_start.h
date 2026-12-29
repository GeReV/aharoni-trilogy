/* island_start.h: what an island begins with. */
#ifndef ISLE_GAME_ISLAND_START_H
#define ISLE_GAME_ISLAND_START_H

#include "isle/game/game.h"

/* The map and what stands on it, number 1 to 10, with the land that the buildings take. eng_LoadIsland and
 * RebuildAreaMaps */
void island_load(game_t *g, int number);

/* Both players, the plan, the ships that come in, the fountains and the dragons. StartIsland, ISLE 1000:00ea */
void island_start(game_t *g, int number);

/* The computer's people, 1 to PEOPLE_COUNT, and their flag; 0 for both when there are none, or when a best score of all was
 * written over their number and island 10, which has no people of its own, did not set it again. */
int island_enemy_people(const game_t *g);
uint8_t island_enemy_flag(const game_t *g);

#endif
