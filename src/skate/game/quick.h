/* quick.h: faster movement, a part of the improved mode. The skater rides, jumps and falls in steps of 2 pixels, 36 a
 * second, on a clock that starts with the key, while the updates move everything else.
 *
 * player_t always holds a state of the original's, the one that the board is on its way to: the next column of 8 pixels,
 * and in the air the height after a whole update's fall. So the skater goes past the very same places as in the
 * original, and everything that looks at them sees what it sees there. quick_t has how far short of that place the board
 * still is, which only the pictures show. Turning, hanging, climbing and dying belong to the updates. */
#ifndef SKATE_GAME_QUICK_H
#define SKATE_GAME_QUICK_H

#include "skate/game/game.h"

/* Is this a level of the improved game? Not in the trace tests. */
bool quick_is_on(const game_t *g);

/* Do the steps move the skater and the view now, and not the updates? */
bool quick_is_running(const game_t *g);

/* Takes the steps that are due. Returns true if it took any. */
bool quick_take_steps(game_t *g);

/* A key goes down: call it before keys_press. The next step sees it even if it is up again by then; from a rest, that
 * step is now. */
void quick_key_down(game_t *g, uint8_t scan_code);

/* Is this a key that the steps have seen or will see, so that its release counts at once? */
bool quick_key_up(const game_t *g, uint8_t scan_code);

/* Puts the skater and the view where they are at this time, if the steps move them. */
void quick_place_in(const game_t *g, picture_t *picture, uint32_t time);
void quick_place_in_slide(const game_t *g, slide_t *slide, uint32_t time);

/* The updates take over. The view goes on to the next whole place in the direction it last moved, never back. */
void quick_hand_over(game_t *g);

#endif
