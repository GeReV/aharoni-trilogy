/* ahead.h: what a level's next update will draw, worked out on a copy of the game. For smooth motion only. */
#ifndef SKATE_GAME_AHEAD_H
#define SKATE_GAME_AHEAD_H

#include "skate/game/game.h"

/* The picture of the level's next update if the keys stay as they are. NULL when that update has no picture to slide
 * to: the level ends, a hint opens, the game pauses, or no level is waiting. The picture stays valid until the next
 * call. The game itself does not change, and nothing happens outside the copy. */
const picture_t *ahead_picture(const game_t *g);

/* For whatever waits or leaves: on a copy that looks ahead, gives up and does not return. Else does nothing. */
void ahead_leave(const game_t *g);

#endif
