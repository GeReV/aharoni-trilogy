/* options.h: the menu of options on an island. */
#ifndef ISLE_GAME_OPTIONS_H
#define ISLE_GAME_OPTIONS_H

#include "isle/game/game.h"

/* OptionsMenu, ISLE 1000:5607 */
void options_run(game_t *g);

void options_change_speed(game_t *g);
void options_change_scrolls(game_t *g);

#endif
