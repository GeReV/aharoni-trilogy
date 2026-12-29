/* dragons.h: the two dragons, and the view, which follows the player's. */
#ifndef ISLE_GAME_DRAGONS_H
#define ISLE_GAME_DRAGONS_H

#include "isle/game/game.h"

/* On the ground at its side's home. ResetDragon, ISLE 1000:003c */
void dragon_reset(game_t *g, int side);

/* The computer's gets its home for a target. On the first island it is kept off the map. SetTargetToHome,
 * ISLE 1000:0000 */
void dragons_send_home(game_t *g);

/* A step of both, their fight, and the view. MoveDragons, ISLE 1000:aaa9 */
void dragons_move(game_t *g);

#endif
