/* window.h: windows, which are scrolls that unroll, and what is drawn in them. */
#ifndef ISLE_GAME_WINDOW_H
#define ISLE_GAME_WINDOW_H

#include "isle/game/game.h"

typedef enum text_align {
    ALIGN_START, /* in Hebrew the other end */
    ALIGN_MIDDLE, /* x is the middle */
    ALIGN_END /* of a line that begins at x and is g->line_width wide */
} text_align_t;

typedef enum button_style {
    BUTTON_ON,
    BUTTON_OFF, /* only drawn, in the colour of what cannot be used */
    BUTTON_AREA /* only an area to click */
} button_style_t;

/* ---- text ---- */

/* On the page drawn on. eng_DrawText, ISLE 1f50:31d7 */
void window_text(game_t *g, int x, int y, const char *text);

/* eng_DrawTextAligned, ISLE 1f50:32dd */
void window_text_aligned(game_t *g, int x, int y, const char *text, text_align_t align);

/* A Pascal string: its length, then its characters. */
void window_pascal_text(game_t *g, int x, int y, const uint8_t *text, text_align_t align);

/* ---- the scroll ---- */

/* On the hidden page. The next calls draw into it. eng_OpenWindow, ISLE 1f50:192f */
void window_open(game_t *g, int x1, int y1, int x2, int y2);

/* Shows the window from its middle line on. eng_UnrollWindow, ISLE 1f50:1a39 */
void window_unroll(game_t *g);

/* Shows the hidden page in columns that run up the screen. eng_RevealPage, ISLE 1f50:1c0b */
void window_reveal_page(game_t *g);

/* Shows the window and returns what the player chooses in it. RunDialog, ISLE 1000:1650 */
uint8_t window_run(game_t *g);

/* ---- its parts ---- */

/* The number of a picture in the map's table, by its middle. DrawCentredImage, ISLE 1000:113c */
void window_picture(game_t *g, int x, int y, int image);

/* The same from the other table. DrawCentredExtra, ISLE 1000:1191 */
void window_extra(game_t *g, int x, int y, int image);

/* As the original shows a statue, and a home at this player's level, in windows. */
int window_picture_of_building(const game_t *g, int image, int player);

/* DrawPortrait, ISLE 1000:127f */
void window_portrait(game_t *g, int x, int y, int image, int player);

/* DrawButton, ISLE 1000:12f3 */
void window_button(game_t *g, int x1, int y1, int x2, int y2, button_style_t style, uint8_t key);

/* DrawBuyButton, ISLE 1000:13a6 */
void window_buy_button(game_t *g, int x, int y, object_kind_t kind, uint8_t key, button_style_t style);

/* As wide as its text. DrawTextButton, ISLE 1000:147b */
void window_text_button(game_t *g, int x, int y, button_style_t style, uint8_t key, const char *text);

/* DrawWideButton, ISLE 1000:14f7 */
void window_wide_button(game_t *g, int x, int y, int width, button_style_t style, uint8_t key, const char *text);

/* A bar 8 high, filled as far as value is of most. DrawGauge, ISLE 1000:1569 */
void window_gauge(game_t *g, int value, int most, int x, int y, int width);

/* value / most * width, rounded as Turbo Pascal's 6-byte numbers come out: 52, not 53, for 21 / 40 * 100. */
int window_gauge_length(int value, int most, int width);

/* A player's flag with their name and a text beside it. DrawCaption, ISLE 1000:1718 */
void window_caption(game_t *g, int x, int y, int player, const char *text);

#endif
