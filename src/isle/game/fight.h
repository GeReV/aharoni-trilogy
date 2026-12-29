/* fight.h: blows, shots and what they do. */
#ifndef ISLE_GAME_FIGHT_H
#define ISLE_GAME_FIGHT_H

#include "isle/game/game.h"

/* Takes hit points, down to 0. DamageObject, ISLE 1000:373d */
void damage_object(object_t *o, int damage);

/* A turn of a unit that strikes; frame is the first of its strokes. FightTurn, ISLE 1000:3855 */
void fight_turn(game_t *g, int number, int frame);

/* Starts a fight, or the pulling down of a building, with an enemy in reach. */
void fight_begin(game_t *g, int number, int enemy);

/* An archer lets off an arrow in the direction that its frame shows. Shoot, ISLE 1000:7ab2 */
void shoot(game_t *g, const object_t *archer);

/* Hurts everything near, and throws the dragons in the air aside. ExplodeAt, ISLE 1000:7f77 */
void explode_at(game_t *g, int x, int y);

#endif
