/* text.h: the game's writing. Its strings are Pascal's, a length and then characters in code page 862, the Hebrew
 * in visual order: what is drawn left to right. */
#ifndef SKATE_GAME_TEXT_H
#define SKATE_GAME_TEXT_H

#include <stddef.h>
#include <stdint.h>

#include "skate/game/game.h"

/* Draws with font g->font. A character the font lacks is left out, and one past the screen's right edge.
 * fnt_DrawText, SKATE 1db6:01c0 */
void text_draw(game_t *g, int x, int y, const uint8_t *string);

/* The same, for a string written in C. */
void text_draw_c(game_t *g, int x, int y, const char *text);

/* The same into a picture that is being recorded, for scenes that move. */
void text_record(const game_t *g, picture_t *p, int x, int y, const uint8_t *string);
void text_record_c(const game_t *g, picture_t *p, int x, int y, const char *text);

/* Sets a Pascal string of size bytes, cutting text to fit as Pascal's assignment does. */
void text_set(uint8_t *string, size_t size, const char *text);

#endif
