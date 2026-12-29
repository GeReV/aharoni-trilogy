/* walk.h: how units get from place to place. */
#ifndef ISLE_GAME_WALK_H
#define ISLE_GAME_WALK_H

#include "isle/game/game.h"

/* Unless one cannot stand there. WalkTo, ISLE 1000:314a */
void walk_to(const game_t *g, object_t *o, int x, int y);

/* A step towards the destination, round what is in the way. StepObject, ISLE 1000:2d85 */
void walk_step(game_t *g, int number, int speed_x, int speed_y);

/* Strolls about the post, or goes back to it. StrollNearPost, ISLE 1000:31d3 */
void walk_near_post(game_t *g, object_t *o);

/* After the enemy that it follows, or else the nearest one. PursueUnit, ISLE 1000:328b, and PursueBuilding,
 * ISLE 1000:3353, for a target that may be a building, or inside one */
void walk_after_unit(game_t *g, object_t *o);
void walk_after_building(game_t *g, object_t *o);

/* Holds the post: comes out for an enemy in range, then goes back. HoldPost, ISLE 1000:34bd */
void walk_hold_post(game_t *g, int number);

#endif
