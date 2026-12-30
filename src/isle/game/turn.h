/* turn.h: one turn of one object, and of the whole island. */
#ifndef ISLE_GAME_TURN_H
#define ISLE_GAME_TURN_H

#include "isle/game/game.h"

/* Whatever it is: a unit, a building, a site, a ship, a missile or an effect. ObjectTurn, ISLE 1000:8ec1 */
void turn_object(game_t *g, int number);

/* The two parts of PlayIsland's loop beside the input and the picture: what is counted before them, and all that happens
 * after the wait. Nothing in either waits or opens a window. The right Shift key halts the game. ISLE 1000:b564 */
void turn_begin(game_t *g);
void turn_finish(game_t *g);

#endif
