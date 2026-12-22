/* songs.h: the two music files, as they came with the game, in memory. */
#ifndef SKATE_GAME_SONGS_H
#define SKATE_GAME_SONGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    SONG_BANK_SIZE = 172102,  /* song.mbk: the AdLib songs, in banks of 5-byte events */
    SPEAKER_MUSIC_SIZE = 376 /* speaker.mus: the PC speaker's tune, 4 bytes a note */
};

typedef struct songs {
    uint8_t *bank;    /* SONG_BANK_SIZE bytes */
    uint8_t *speaker; /* SPEAKER_MUSIC_SIZE bytes */
} songs_t;

/* Reads song.mbk and speaker.mus from the assets folder. They must be the original files' size: a song is found by
 * its place in the file. On failure the error names the file. */
bool songs_load(songs_t *songs, const char *assets_directory, char *error, size_t error_size);

void songs_free(songs_t *songs);

#endif
