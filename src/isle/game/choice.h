/* choice.h: areas of the screen that the player can choose, by a click or from the keyboard. */
#ifndef ISLE_GAME_CHOICE_H
#define ISLE_GAME_CHOICE_H

#include "isle/game/game.h"

/* mou_ClearAreas, ISLE 242a:00e5 */
void choice_clear(game_t *g);

/* By its corners. mou_AddArea, ISLE 242a:00f6 */
void choice_add(game_t *g, int x1, int y1, int x2, int y2, uint8_t key);

/* Returns the key of the area chosen. The pointer or a frame is drawn on the other page than "page", which gets a copy of it
 * first, to wipe them with. With the mouse, Space and Esc return themselves and the right button 0; with the keyboard the arrows move the frame,
 * Enter and Space choose, and Esc returns itself; without areas any key gives 0. mou_ChooseArea, ISLE 242a:04ca */
uint8_t choice_wait(game_t *g, uint8_t page);

#endif
