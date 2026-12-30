/* motion.h: the pictures while the game waits. In the improved game an island moves between two turns, to where the next
 * one will have everything, under a pointer that follows the hand. */
#ifndef ISLE_GAME_MOTION_H
#define ISLE_GAME_MOTION_H

#include "isle/game/view.h"

/* How many pictures a second are drawn from now on. The host must be there. */
void motion_set_frame_rate(game_t *g, unsigned fps);

/* The shown page, with the sign of the mode keys. */
void motion_present_page(game_t *g);

/* A turn's wait begins, which will end at until_ms; or it goes on, but the mode was switched. */
void motion_turn_begins(game_t *g, uint32_t until_ms);

/* Presents a picture if it is time for one. Call it after the events, and sleep so long after it. */
void motion_round(game_t *g);
unsigned motion_sleep_ms(const game_t *g);

/* What the last picture showed, or NULL if that was a page. */
const view_t *motion_shown(const game_t *g);

/* Where the player's dragon is on the screen, as a place on the map. */
map_place_t motion_dragon(const game_t *g);

/* Before a turn's input: puts the last picture on the shown page, as windows open over that. */
void motion_settle(game_t *g);

#endif
