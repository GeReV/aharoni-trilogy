/* input.h: what the player's keys and mouse do on an island. */
#ifndef ISLE_GAME_INPUT_H
#define ISLE_GAME_INPUT_H

#include "isle/game/game.h"

/* Steers the player's dragon while it flies: with the number pad, or with the mouse, whose pointer it follows.
 * SteerDragon, ISLE 1000:4d4e */
void input_steer(game_t *g);

#endif
