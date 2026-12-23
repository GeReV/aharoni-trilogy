/* level.h: a game: its levels one after another, each set up, then played until it ends. */
#ifndef SKATE_GAME_LEVEL_H
#define SKATE_GAME_LEVEL_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"
#include "skate/render/sheets.h"

/* lvl_SongOfs, SKATE 20f7:0106 */
extern const long level_song_offsets[LEVEL_COUNT];

/* eng_LoadLevelGraphics, SKATE 1c62:106e */
void level_load_graphics(game_t *g, uint8_t level);

/* A fresh entry starts the level's song. lvl_Init, SKATE 1000:75fa */
void level_init(game_t *g, uint8_t from_level, uint8_t level, bool fresh);

/* One update of a level: level_begin_update draws it, then comes the wait, and level_finish_update does what the original
 * does after that. True: the level is over. */
void level_begin_update(game_t *g);
bool level_finish_update(game_t *g);

/* Until g->result says how it ended. game_PlayLevel, SKATE 1000:7372 */
void level_play(game_t *g);

/* The full game, or training on level 0 until Esc. game_PlayGame, SKATE 1000:9320 */
void game_play(game_t *g, bool full_game);

#endif
