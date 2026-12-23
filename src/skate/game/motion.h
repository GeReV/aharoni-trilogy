/* motion.h: smooth motion while the game waits for its next update.
 *
 * In a level the next update is worked out ahead of time with the keys as they are, and everything slides from where it
 * is on the screen to where that update will put it. So a key shows at once, and not only after the next update. In the
 * scenes, which no key can change, everything slides from the last picture but one to the last. */
#ifndef SKATE_GAME_MOTION_H
#define SKATE_GAME_MOTION_H

#include "skate/game/game.h"

/* Is smooth motion switched on, and not overruled by the original mode? */
bool motion_is_smooth(const game_t *g);

/* Does anything move between two updates? In a level faster movement does, also without smooth motion. */
bool motion_is_drawing(const game_t *g);

/* How many pictures a second smooth motion draws from now on. */
void motion_set_frame_rate(game_t *g, unsigned fps);

/* A wait for an update begins, which should end at until_ms: whenever smooth motion is switched on, it needs that. */
void motion_wait_begins(game_t *g, uint32_t until_ms);

/* The last update is drawn and its page is shown. The wait for the next one began at from_ms. */
void motion_update_done(game_t *g, uint32_t from_ms);

/* A key went up or down during the wait, or was repeated, or the skater took a step. */
void motion_keys_changed(game_t *g);

/* One round of waiting: shows the picture of this moment if one is due, or the last one again where that keeps the
 * display's pace. Then sleeps for a few milliseconds. */
void motion_round(game_t *g);

/* Shows the shown page. The next slide starts from there. */
void motion_show_page(game_t *g);

/* Shows what is on the screen again, perhaps in other colours, while a level stands still or ends: its last picture may
 * be newer than the shown page. Elsewhere that is the shown page. */
void motion_hold(game_t *g);

#endif
