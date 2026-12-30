/* ahead.h: how the island will look at the next turn, worked out on a copy of the game. For smooth motion only. */
#ifndef ISLE_GAME_AHEAD_H
#define ISLE_GAME_AHEAD_H

#include "isle/game/view.h"

/* The next turn, before its input: what the player does meanwhile only counts then. False when there is none to slide to:
 * the island ends, or the program would. The game itself does not change, and nothing happens outside the copy. */
bool ahead_view(const game_t *g, view_t *next);

/* For whatever waits, opens a window or ends the program: on a copy that looks ahead, gives up and does not return. Else
 * does nothing. */
void ahead_leave(const game_t *g);

#endif
