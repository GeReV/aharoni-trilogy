/* effects.h: what flies, bursts and burns. */
#ifndef ISLE_GAME_EFFECTS_H
#define ISLE_GAME_EFFECTS_H

#include "isle/game/game.h"

void turn_particle(object_t *o);
void turn_blast(game_t *g, int number);

#endif
