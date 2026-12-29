/* effects.h: what flies, bursts and burns. */
#ifndef ISLE_GAME_EFFECTS_H
#define ISLE_GAME_EFFECTS_H

#include "isle/game/game.h"

void turn_particle(object_t *o);
void turn_missile(game_t *g, int number);
void turn_fire_ball(object_t *o);
void turn_blast(game_t *g, int number);

/* The game never makes these two. */
void turn_moving(object_t *o);
void turn_timed(object_t *o);

#endif
