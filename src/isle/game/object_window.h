/* object_window.h: the windows of what is under the pointer. */
#ifndef ISLE_GAME_OBJECT_WINDOW_H
#define ISLE_GAME_OBJECT_WINDOW_H

#include "isle/game/game.h"

/* What an object is and how it does, with the orders that a unit takes and what a building sells. Next goes on to the
 * object below. One of the other side only shows its name, but for debugging. ControlObject, ISLE 1000:6693 */
void object_window_run(game_t *g, const pick_t *pick);

/* For debugging: the numbers of the objects at a point. ShowObjectDebug, ISLE 1000:7563 */
void object_window_debug(game_t *g, int x, int y);

#endif
