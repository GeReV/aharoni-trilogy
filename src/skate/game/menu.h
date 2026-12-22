/* menu.h: the main menu and the hall of fame. */
#ifndef SKATE_GAME_MENU_H
#define SKATE_GAME_MENU_H

#include "skate/game/game.h"

/* The menu's lines as the game starts. menu_Text, SKATE 20f7:0126 */
void menu_init_text(game_t *g);

/* menu_ToggleSound, SKATE 196c:02c2 */
void menu_toggle_sound(game_t *g);

/* menu_CycleDetail, SKATE 196c:0306 */
void menu_cycle_detail(game_t *g);

/* Sets g->result to what the player chose. menu_Main, SKATE 196c:037c */
void menu_main(game_t *g);

/* menu_ShowHiscores, SKATE 196c:04f6 */
void menu_show_hiscores(game_t *g);

#endif
