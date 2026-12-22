/* flight.h: the ride from the end of level 4 to level 5, held by a flyer. */
#ifndef SKATE_GAME_FLIGHT_H
#define SKATE_GAME_FLIGHT_H

#include "skate/game/game.h"

/* The flyer comes from behind and lifts the player off the map. scn_L4Pickup, SKATE 1000:5e67 */
void flight_pick_up(game_t *g);

/* Over the clouds, until the flyer lets go and the player falls out of sight. scn_L4FlightToL5, SKATE 1000:5fe4 */
void flight_to_level5(game_t *g);

#endif
