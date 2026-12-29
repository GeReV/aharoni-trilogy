/* slots.h: the windows for the five saved games. */
#ifndef ISLE_GAME_SLOTS_H
#define ISLE_GAME_SLOTS_H

#include "isle/game/game.h"

/* The player chooses a slot and gives the game a title. SaveGame, ISLE 1000:5140 */
void slots_save(game_t *g);

/* The player chooses a game to go on with, on an island or from the main menu. False if there is none to go on with.
 * LoadGame, ISLE 1000:5302 */
bool slots_load(game_t *g, bool from_menu);

#endif
