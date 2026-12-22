/* enemies.h: the enemies of act_UpdateAll from KIND_TURRET on in the original's order: turrets, ambushers, divers, walkers,
 * jumpers, lungers, homers, stampers and bombers. */
#ifndef SKATE_GAME_ENEMIES_H
#define SKATE_GAME_ENEMIES_H

#include <stdbool.h>

#include "skate/game/actors.h"
#include "skate/game/game.h"

/* One step of the actor in the slot, if its kind is one of these: KIND_TURRET, KIND_AMBUSHER, KIND_TURRET_UP,
 * KIND_HOMER_2, KIND_BOMBER, KIND_DIVER, KIND_WALKER, KIND_JUMPER, KIND_LUNGER, KIND_ROLLER_2, KIND_STAMPER,
 * KIND_HOMER. False, with nothing done, for any other kind. Part of act_UpdateAll, SKATE 1000:2af5 */
bool enemies_update(game_t *g, int slot, actor_scratch_t *s);

#endif
