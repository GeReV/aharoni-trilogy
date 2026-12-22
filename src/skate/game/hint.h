/* hint.h: the hints that Enter finds in some places. */
#ifndef SKATE_GAME_HINT_H
#define SKATE_GAME_HINT_H

#include "skate/game/game.h"

/* Hint 1 to 5, shown at (x, y) of the map, until a key. msg_ShowHint, SKATE 1000:64dc */
void hint_show(game_t *g, int x, int y, int hint);

#endif
