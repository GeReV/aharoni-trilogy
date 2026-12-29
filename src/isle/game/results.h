/* results.h: what an island brought, and the table of best scores. */
#ifndef ISLE_GAME_RESULTS_H
#define ISLE_GAME_RESULTS_H

#include "isle/game/game.h"

/* Points for a won island. */
typedef struct bonuses {
    int32_t time, fight, humanity;
} bonuses_t;

bonuses_t results_bonuses(const settings_t *settings);

/* The words for a won or a lost island; after a won one the bonuses are counted up, and the ships sail to g->island.
 * EndOfIsland, ISLE 1000:a7be */
void results_end_island(game_t *g);

/* Reads score.dat. Another program's file is left alone from then on. */
void results_load_scores(game_t *g);

/* Enters the player's score and shows the table, if it comes into it. scr_AddScore, ISLE 1c2a:11d0 */
void results_enter_score(game_t *g);

#endif
