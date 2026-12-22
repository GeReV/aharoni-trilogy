/* weapon.h: the skater's five weapons: aiming, firing and what a shot hits. */
#ifndef SKATE_GAME_WEAPON_H
#define SKATE_GAME_WEAPON_H

#include "skate/game/game.h"

/* Space: two frames later the shot goes. wpn_ChooseAim, SKATE 1000:5dd7 */
void weapon_choose_aim(game_t *g);

/* In a free slot from 1 to 15, at the skater moved by its facing and the offset; nothing if there is none.
 * wpn_SpawnAtPlayer, SKATE 1000:1345 */
void weapon_spawn_at_player(game_t *g,
                            uint8_t kind,
                            uint8_t state,
                            int sprite,
                            int offset_x,
                            int offset_y,
                            int vx,
                            int vy,
                            int count,
                            int hp,
                            int direction);

/* wpn_Fire, SKATE 1000:164d */
void weapon_fire(game_t *g);

/* The shot in the slot against the first actor it meets; the shot's hp is its power, and what is left of it.
 * wpn_ShotHitTest, SKATE 1000:27b9 */
void weapon_shot_hit_test(game_t *g, int slot);

#endif
