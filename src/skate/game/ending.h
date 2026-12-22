/* ending.h: the fireworks of a won game, and the name entry of a new high score. */
#ifndef SKATE_GAME_ENDING_H
#define SKATE_GAME_ENDING_H

#include <stdint.h>

#include "skate/game/game.h"

/* Until a key, which stays waiting. scn_TheEnd, SKATE 19c7:0c51 */
void ending_the_end(game_t *g);

/* A name of 10 characters, as a Pascal string, into name[0..10]. scn_EnterHiscoreName, SKATE 19c7:0d1d */
void ending_enter_name(game_t *g, uint8_t name[11]);

/* A score above the table's last: its place, the name and the table saved and shown. The main program's, after
 * game_PlayGame(True), SKATE 1000:94c7 */
void ending_record_score(game_t *g);

#endif
