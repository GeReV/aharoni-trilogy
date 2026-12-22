/* terrain.h: what the map is to the player and the actors, and how things fall onto it. */
#ifndef SKATE_GAME_TERRAIN_H
#define SKATE_GAME_TERRAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"

/* A tile half: its TER_ bits, and how high its ground is, 0 to 15. */
typedef struct terrain {
    int kind, height;
} terrain_t;

/* Nothing outside the map. ter_GetTerrainAt, SKATE 1000:07c1 */
terrain_t terrain_at(const game_t *g, int x, int y);

/* As the original computes it: false only when there is ground at both places and the one at x2 is at most 8
 * pixels above the one at x1. Actors move only when it is true. ter_CanStepAcross, SKATE 1000:086f */
bool terrain_can_step(const game_t *g, int x1, int x2, int y);

/* The TER_ bits of the ground just below y, if its surface is there. Outside the map the original reads whatever
 * its memory holds there: inside the map's array that is what an earlier map left; past it, 0, and
 * g->outside_lookups counts it. ter_SurfaceKindAt, SKATE 1000:1296 */
uint8_t terrain_surface_at(game_t *g, int x, int y);

/* How far something at y falls this frame, at most distance and 16, onto actors with mask in their contact and onto
 * ground of that kind. Sets g->landed when it lands. col_FallDistance, SKATE 1000:0947 */
int collision_fall_distance(game_t *g, uint8_t mask, int distance, int x, int y);

/* Moves y onto the ground within 8 pixels and returns false. Otherwise returns true: no ground, and y goes down by 2
 * in mode 1, and in mode 2 by 8 while the player's front wheel is on the ground. Modes above 0 look at the actors
 * first. col_SnapToGround, SKATE 1000:0acf */
bool collision_snap_to_ground(const game_t *g, int x, int16_t *y, int mode);

/* Nothing blocks the column at x between top and bottom, nor a wall at foot_y. col_IsColumnFree, SKATE 1000:145a */
bool collision_column_is_free(const game_t *g, int x, int top, int bottom, int foot_y);

#endif
