/* text_input.h: lets the player type a line. */
#ifndef ISLE_GAME_TEXT_INPUT_H
#define ISLE_GAME_TEXT_INPUT_H

#include "isle/game/game.h"

/* On the page drawn on. text is a Pascal string of "length" characters at most, and has room for all of them; it is typed
 * over, not pushed aside. Enter ends it, Esc makes it empty. Hebrew is typed from the right. eng_EditString,
 * ISLE 1f50:3382 */
void text_input(game_t *g, int x, int y, int length, uint8_t *text);

#endif
