/* play.h: the program from its start to its end: the opening, the main menu and whole games. */
#ifndef ISLE_GAME_PLAY_H
#define ISLE_GAME_PLAY_H

#include "isle/game/game.h"

typedef struct game_options {
    uint32_t seed;
    const char *folder; /* of saved games and scores */
    bool speaker;
    const songs_t *songs; /* NULL: none */
    driver_writer_t write_chip; /* in place of the host's chips and ticks: the traces bring their own */
    void *write_context;
    bool hebrew;
    bool keyboard; /* even if there is a mouse */
    bool skip_intro;
    bool original; /* without any improvement */
    bool still_motion; /* smooth motion is off at first */
    bool no_fixes; /* and so are the repairs of the rules */
    unsigned fps; /* pictures a second of smooth motion; 0: DEFAULT_FPS */
    bool key_repeat; /* a held key counts again and again, as a PC's does; not if the host's own keys repeat */
    game_hooks_t hooks;
} game_options_t;

/* Returns the program's exit code when the player chooses the end. The host must be there, with its picture's size set.
 * entry, ISLE 1000:c193 */
int game_run(const assets_t *assets, const game_options_t *options);

/* Until g->island_result says how it ended. loaded: the island comes from a saved game. PlayIsland, ISLE 1000:b564 */
void play_island(game_t *g, bool loaded);

#endif
