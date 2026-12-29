/* units.h: what people do in a turn. The turn of a whole kind is called by turn_object. */
#ifndef ISLE_GAME_UNITS_H
#define ISLE_GAME_UNITS_H

#include "isle/game/game.h"

/* What a new unit of a race that trains its people starts with. */
int unit_half_strength(int kind);

/* A puff at a badly hurt unit. ShowWounds, ISLE 1000:35bc */
void unit_show_wounds(game_t *g, int number);

/* One inside a building is gone at once, any other is shown dying from this frame on. KillUnit, ISLE 1000:377b */
void unit_kill(game_t *g, int number, int frame);

/* Until its opponent is dead or fights another. StandInFight, ISLE 1000:49ab */
void unit_stand_in_fight(game_t *g, int number, int frame);

/* For a unit with ORDER_GO: at the place it is done, before it sets off. */
void unit_go(object_t *o);

/* On the way to the object that it follows, and what it does there. GoToObject, ISLE 1000:839b */
void unit_go_to_object(game_t *g, int number);

/* Harvests, walks or stands. MoveOrHarvest, ISLE 1000:3d2b */
void unit_move(game_t *g, int number, int speed_x, int speed_y);

void turn_dying(object_t *o);
void turn_peasant(game_t *g, int number);

#endif
