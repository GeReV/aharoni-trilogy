/* modes.h: the original game or the improved one, and the parts of the improvement that can be switched off. */
#ifndef ISLE_GAME_MODES_H
#define ISLE_GAME_MODES_H

#include "host/host.h"
#include "isle/game/game.h"

/* All false in the original game, whatever is chosen for the improved one. */
bool modes_is_improved(const game_t *g);
bool modes_is_smooth(const game_t *g);
bool modes_has_repairs(const game_t *g);

/* F9 the mode, F8 smooth motion, F7 the sound card, F6 30 or 60 pictures a second, F5 the repairs; a sign says what it is now. True for F5 to
 * F9, pressed or released: the game never sees them. */
bool modes_take_key(game_t *g, const host_event_t *event);

#endif
