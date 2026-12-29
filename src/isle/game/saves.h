/* saves.h: the files of saved games, slot1.sav to slot5.sav, as the original writes them: a title and the island's number,
 * the objects that there are, both sides, the computer's plan, the players, the settings and the turn. */
#ifndef ISLE_GAME_SAVES_H
#define ISLE_GAME_SAVES_H

#include "isle/game/game.h"

enum {
    SAVE_SLOTS = 5,
    SAVE_TITLE_LENGTH = 20,
    SAVE_TITLE_SIZE = SAVE_TITLE_LENGTH + 1 /* a Pascal String[20] */
};

typedef enum save_state {
    SAVE_READ,
    SAVE_MISSING,
    SAVE_BROKEN /* there is something, but no game of ours; or it has numbers that the game cannot go on with */
} save_state_t;

/* False if it cannot be written; the slot's old game is then still there. */
bool saves_write(const game_t *g, int slot, const uint8_t title[SAVE_TITLE_SIZE]);

/* Reads only the title. */
save_state_t saves_describe(const game_t *g, int slot, uint8_t title[SAVE_TITLE_SIZE]);

/* Goes on with a saved game: its island is started afresh, then what was saved is put over it. The dragons are not saved.
 * Leaves the game as it was unless it returns SAVE_READ. */
save_state_t saves_read(game_t *g, int slot);

#endif
