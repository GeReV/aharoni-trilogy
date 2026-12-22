/* debris.h: what a killed actor leaves behind. */
#ifndef SKATE_GAME_DEBRIS_H
#define SKATE_GAME_DEBRIS_H

#include "skate/game/game.h"

/* Points that bounce out of the actor, by drop: the level's number, DROP_BOSS or DROP_CHARGER. Only an actor whose hit
 * points are exactly 0 leaves any. eng_SpawnDebrisBurst, SKATE 1c62:0628 */
void spawn_debris(game_t *g, int slot, int drop);

#endif
