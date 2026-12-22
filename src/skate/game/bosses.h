/* bosses.h: the rollers, crawlers, breakable walls and the levels' big enemies, of act_UpdateAll. */
#ifndef SKATE_GAME_BOSSES_H
#define SKATE_GAME_BOSSES_H

#include <stdbool.h>

#include "skate/game/actors.h"
#include "skate/game/game.h"

/* One step of the actor in the slot, if its kind is one of these: KIND_ROLLER, KIND_CRAWLER, KIND_BREAKABLE,
 * KIND_ARENA_JUMPER, KIND_CHARGER, KIND_CYCLER, KIND_FINAL_FLYER, KIND_BOSS. False, with nothing done, for any other
 * kind. Part of act_UpdateAll, SKATE 1000:2af5 */
bool bosses_update(game_t *g, int slot, actor_scratch_t *s);

#endif
