/* actors.h: one step of every actor, each kind its own way, and the enemies that come at random. */
#ifndef SKATE_GAME_ACTORS_H
#define SKATE_GAME_ACTORS_H

#include "skate/game/game.h"

/* act_UpdateAll, SKATE 1000:2af5 */
void actors_update(game_t *g);

/* act_SpawnRandomEnemy, SKATE 1000:53e0 */
void actors_spawn_random_enemy(game_t *g);

#endif
