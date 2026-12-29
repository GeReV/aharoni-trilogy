/* scores.h: the table of best scores, and its file score.dat: ten times a little-endian 32-bit number and a Pascal
 * String[12]. */
#ifndef ISLE_GAME_SCORES_H
#define ISLE_GAME_SCORES_H

#include "isle/game/game.h"

enum {
    SCORE_FILE_SIZE = SCORE_ENTRIES * (4 + SCORE_NAME_SIZE)
};

typedef enum scores_state {
    SCORES_READ,
    SCORES_MISSING, /* or empty names and no points: what a new table has */
    SCORES_FOREIGN /* there is a file, but not of that size: it must not be written over */
} scores_state_t;

/* Without a file of ours the table is a new one, in the language's words. scr_LoadScores, ISLE 1c2a:0ab4 */
scores_state_t scores_load(score_table_t *table, const char *path, language_t language);

/* False if the file cannot be written. scr_SaveScores, ISLE 1c2a:0b83 */
bool scores_save(const score_table_t *table, const char *path);

/* Enters a result. False if it does not beat the last. One that beats all ten is lost, as in the original: the search goes
 * on into the variables before the table, and those become the first line. The first half of scr_AddScore,
 * ISLE 1c2a:11d0 */
bool scores_add(game_t *g, int32_t points, const uint8_t *name);

#endif
