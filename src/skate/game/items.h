/* items.h: using what the panel holds, and the keys thrown into their locks. */
#ifndef SKATE_GAME_ITEMS_H
#define SKATE_GAME_ITEMS_H

#include <stdint.h>

#include "skate/game/game.h"

/* Enter: slot 0 searches the place, slots 1 to 6 use what they hold. item_UseSelected, SKATE 1000:6b6f */
void items_use(game_t *g, int slot);

/* The item flies from (x, y) to (target_x, target_y), and arrives with its key. act_SpawnThrownItem, SKATE 1000:017e */
void items_throw(game_t *g, int sprite, int x, int y, int target_x, int target_y, uint16_t key);

/* What a thrown key opens, where it arrives at x. act_ThrownItemArrives, SKATE 1000:234b */
void items_arrive(game_t *g, int x, uint16_t key);

#endif
