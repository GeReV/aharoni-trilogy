/* pointer.h: the rule of the pointer over an island, all of it: how the hand moves it, how far it can go, where it is
 * drawn, and what the dragon is told.
 *
 * In the improved game it is where the mouse is in the window, so nothing has to hold the mouse there. The view goes on
 * below it, and the dragon flies on towards it until it is below the mouse. pointer_x and pointer_y, its place on the map,
 * change at the turns only, as the rules and the sound read them. In the original game the pointer is a place on the map
 * near the dragon, which moves once a turn, by as much as the mouse did. */
#ifndef ISLE_GAME_POINTER_H
#define ISLE_GAME_POINTER_H

#include "host/host.h"
#include "isle/game/game.h"

/* What the mouse must report during a turn's wait. */
host_mouse_mode_t pointer_mouse_mode(const game_t *g);

/* The wait for the next turn begins, or the mode was switched during it. */
void pointer_begin_turn(game_t *g);

/* The mouse is at this place in the picture, in the improved game. */
void pointer_put(game_t *g, int x, int y);

/* Where to draw it, as a place on the map. dragon: where the player's is drawn; camera: the picture's. */
map_place_t pointer_shown(const game_t *g, map_place_t dragon, camera_t camera);

/* The turn's input begins: it uses the place that the player sees. Nothing in the original game. */
void pointer_take_place(game_t *g);

/* Steers a dragon that flies, by the mouse. */
void pointer_steer(game_t *g);

#endif
