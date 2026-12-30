/* pointer.h: the rule of the pointer over an island, all of it: how the hand moves it, how far it can go, where it is
 * drawn, and what the dragon is told.
 *
 * In the improved game it moves as soon as the hand does, as fast as in the menus. It is a place on the map near the
 * dragon, kept in half pixels beside pointer_x and pointer_y: these change at the turns only, as the rules and the sound
 * read them. In the original game the pointer moves once a turn, and twice as fast across. */
#ifndef ISLE_GAME_POINTER_H
#define ISLE_GAME_POINTER_H

#include "host/host.h"
#include "isle/game/game.h"

/* What the mouse must report during a turn's wait. */
host_mouse_mode_t pointer_mouse_mode(const game_t *g);

/* The wait for the next turn begins, or the mode was switched during it. What the hand did already is not lost. */
void pointer_begin_turn(game_t *g);

/* The hand moved, by so many of the host's half pixels, in the improved game. dragon: where the player's is drawn. */
void pointer_moved(game_t *g, int dx, int dy, map_place_t dragon);

/* Where to draw it. */
map_place_t pointer_shown(const game_t *g, map_place_t dragon);

/* The turn's input begins: it uses the place that the player sees. Nothing in the original game. */
void pointer_take_place(game_t *g);

/* Steers a dragon that flies, by the mouse. */
void pointer_steer(game_t *g);

#endif
