#include "skate/game/songs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The whole file, which must have exactly size bytes. */
static uint8_t *read_exactly(const char *directory, const char *name, long size, char *error, size_t error_size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", directory, name);
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        snprintf(error, error_size, "%s: cannot open it; extract the art again", path);
        return NULL;
    }
    uint8_t *bytes = malloc((size_t)size + 1);
    size_t got = bytes != NULL ? fread(bytes, 1, (size_t)size + 1, f) : 0;
    fclose(f);
    if (bytes == NULL || got != (size_t)size) {
        snprintf(error, error_size, "%s: it must be the game's own file of %ld bytes; extract the art again", path,
                 size);
        free(bytes);
        return NULL;
    }
    return bytes;
}

bool songs_load(songs_t *songs, const char *assets_directory, char *error, size_t error_size)
{
    memset(songs, 0, sizeof *songs);
    songs->bank = read_exactly(assets_directory, "song.mbk", SONG_BANK_SIZE, error, error_size);
    if (songs->bank == NULL) {
        return false;
    }
    songs->speaker = read_exactly(assets_directory, "speaker.mus", SPEAKER_MUSIC_SIZE, error, error_size);
    if (songs->speaker == NULL) {
        songs_free(songs);
        return false;
    }
    return true;
}

void songs_free(songs_t *songs)
{
    free(songs->bank);
    free(songs->speaker);
    memset(songs, 0, sizeof *songs);
}
