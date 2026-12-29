/* turn.h: one turn of one object. */
#ifndef ISLE_GAME_TURN_H
#define ISLE_GAME_TURN_H

#include "isle/game/game.h"

/* Whatever it is: a unit, a building, a site, a ship, a missile or an effect. ObjectTurn, ISLE 1000:8ec1 */
void turn_object(game_t *g, int number);

#endif
