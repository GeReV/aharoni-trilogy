/* actors.h: one step of every actor, each kind its own way. */
#ifndef SKATE_GAME_ACTORS_H
#define SKATE_GAME_ACTORS_H

#include "skate/game/game.h"

/* act_UpdateAll's locals. probe_x is the x of the actor's middle column, set for each actor; it, yl and yr are also
 * scratch, and yl and yr keep what the last actor left in them. */
typedef struct actor_scratch {
    int probe_x, yl, yr;
} actor_scratch_t;

/* act_UpdateAll, SKATE 1000:2af5 */
void actors_update(game_t *g);

/* Step pixels along x, unless a wall is in the way at y - 8. act_StepX, SKATE 1000:2876 */
void actors_step_x(game_t *g, int slot, int step, actor_scratch_t *s);

/* act_MoveAndFall, SKATE 1000:2906 */
void actors_move_and_fall(game_t *g, int slot, actor_scratch_t *s);

/* Falling (state 2) until it lands, then rolling down the slope. act_RollerStep, SKATE 1000:29cf */
void actors_roller_step(game_t *g, int slot, actor_scratch_t *s);

#endif
