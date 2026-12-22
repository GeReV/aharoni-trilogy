/* scores.h: the file "hiscores": ten times a little-endian 32-bit score and a name of ten characters. */
#ifndef SKATE_GAME_SCORES_H
#define SKATE_GAME_SCORES_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"

enum {
    SCORE_FILE_SIZE = SCORE_ENTRIES * 14,
    SCORE_TEXT_SIZE = 11 /* a Pascal String[10] */
};

/* A table with every score 0 and every name ten spaces: what a missing or broken file gives. The original stopped
 * with "Missing file:hiscores". */
void scores_clear(score_table_t *table);

/* The first SCORE_FILE_SIZE bytes. False, with an empty table, if there are fewer. eng_LoadHiScores, SKATE 1c62:1396 */
bool scores_load(score_table_t *table, const char *path);

/* False if the file cannot be written. eng_SaveHiScores, SKATE 1c62:142c */
bool scores_save(const score_table_t *table, const char *path);

/* Str(Score:7, S) into a String[10]: right-aligned in seven places, cut after ten. */
void scores_text(uint8_t text[SCORE_TEXT_SIZE], int32_t score);

#endif
