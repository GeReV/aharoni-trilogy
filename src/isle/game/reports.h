/* reports.h: the windows about the island as a whole. */
#ifndef ISLE_GAME_REPORTS_H
#define ISLE_GAME_REPORTS_H

#include "isle/game/game.h"

/* The small map, the island's size, both sides' share of the homes, and the fountains, found or not. ShowIslandMap,
 * ISLE 1000:203a */
void report_island(game_t *g);

/* Where homes and other buildings may stand, until a key or a click. ShowLandUse, ISLE 1000:244a */
void report_land_use(game_t *g);

/* The people of a side, and its income and expenses, with buttons for the land, the options and the map. ReportScreen,
 * ISLE 1000:5811 */
void report_run(game_t *g, int player);

#endif
