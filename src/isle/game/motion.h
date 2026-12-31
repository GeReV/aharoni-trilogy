/* motion.h: the pictures while the game waits. In the improved game an island moves between two turns, to where the next
 * one will have everything, under a pointer that follows the hand. Scenes have no player, and nobody knows their next
 * picture: they move from the last one to the present one, so they are one picture late. */
#ifndef ISLE_GAME_MOTION_H
#define ISLE_GAME_MOTION_H

#include "isle/game/view.h"

/* How many pictures a second are drawn from now on. The host must be there. */
void motion_set_frame_rate(game_t *g, unsigned fps);

/* The shown page, with the sign of the mode keys. */
void motion_present_page(game_t *g);

typedef struct moving_sprite {
    const sprite_t *sprite;
    int16_t x, y; /* on the screen */
} moving_sprite_t;

enum {
    MOST_MOVING = 12
};

/* A scene has drawn a picture: these rows from PAGE_CLEAN, with these sprites on them. The next wait slides to it from the
 * scene's last picture, if that is the one on the screen and had the same sprites. */
void motion_scene(game_t *g, int wiped_y, int wiped_height, const moving_sprite_t *sprites, int count);

/* The same for an island that nobody plays on, as it is now. */
void motion_landing(game_t *g);

/* A wait other than a turn's begins; or it goes on, but the mode was switched. */
void motion_wait_begins(game_t *g, uint32_t until_ms);

/* A turn's wait begins, which will end at until_ms. */
void motion_turn_begins(game_t *g, uint32_t until_ms);

/* It goes on, but a key has changed the mode or the turn to come: from the last picture, so that nothing leaps back. */
void motion_turn_changes(game_t *g, uint32_t until_ms);

/* Presents a picture if it is time for one. Call it after the events, and sleep so long after it. */
void motion_round(game_t *g);
unsigned motion_sleep_ms(const game_t *g);

/* What the last picture showed, or NULL if that was none of a turn. */
const view_t *motion_shown(const game_t *g);

/* Where the player's dragon is on the screen, as a place on the map. */
map_place_t motion_dragon(const game_t *g);

/* The same for the pointer. */
map_place_t motion_pointer(const game_t *g);

/* Before a turn's input: puts the last picture on the shown page, as windows open over that. */
void motion_settle(game_t *g);

#endif
