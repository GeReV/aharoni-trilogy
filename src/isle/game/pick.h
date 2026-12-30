/* pick.h: what the player pointed at with a click, Space or G.
 *
 * In the improved game that is what was drawn under the pointer in the picture on the screen at the press, though the turn
 * which acts on it comes later and everything has moved on by then. In the original it is what is at the pointer's place
 * at the turn. */
#ifndef ISLE_GAME_PICK_H
#define ISLE_GAME_PICK_H

#include "isle/game/game.h"

/* A place of the map, with whatever is there when the question is asked. */
pick_t pick_place(int x, int y);

/* At the press. Nothing in the original game, or when no picture of the island is on the screen. */
void pick_take(game_t *g);

/* At the turn: the one that was kept, which is then forgotten, or the pointer's place. */
pick_t pick_use(game_t *g);

/* The number of the nth object, or 0; as find_at_point counts them. What was picked but is gone does not count. */
int pick_nth(const game_t *g, const pick_t *pick, int nth);

#endif
