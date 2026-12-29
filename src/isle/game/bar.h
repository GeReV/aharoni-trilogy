/* bar.h: the bar below the map, with the year, the messages and the money. What changes is drawn on both pages. */
#ifndef ISLE_GAME_BAR_H
#define ISLE_GAME_BAR_H

#include "isle/game/game.h"

/* eng_DrawBottomBar */
void bar_draw(game_t *g);

/* ClearMessages, ISLE 1000:590b */
void bar_clear_messages(game_t *g);

/* Broken into lines at its spaces. AddMessage, ISLE 1000:4421 */
void bar_add_message(game_t *g, const char *text);

/* By its number in the game's language. */
void bar_add_numbered_message(game_t *g, int message);

/* The name of a kind of object, then a text; in Hebrew they stand the other way round. AddKindMessage, ISLE 1000:46a8 */
void bar_add_kind_message(game_t *g, int kind, int message);

/* DrawMessages, ISLE 1000:4387 */
void bar_draw_messages(game_t *g);

/* ShowMoney, ISLE 1000:25bd */
void bar_show_money(game_t *g, int player);

/* The years of the whole game. ShowYear, ISLE 1000:2719 */
void bar_show_year(game_t *g);

#endif
