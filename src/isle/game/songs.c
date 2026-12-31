#include "isle/game/songs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MOST_BYTES = 1000000 /* the game's own has 25 thousand */
};

/* From its size on; returns where the next one starts, or -1. */
static long parse_track(track_t *track, const uint8_t *bytes, long size, long at)
{
    if (at + 2 > size) {
        return -1;
    }

    long length = bytes[at] | bytes[at + 1] << 8;

    at += 2;

    if (length == 0 || length % EVENT_BYTES != 0 || length > size - at) {
        return -1;
    }

    track->events = bytes + at;
    track->event_count = (int)(length / EVENT_BYTES);
    at += length;
    return (bytes[at - EVENT_BYTES + 2] & 0xF0) == EVENT_END ? at : -1;
}

bool songs_parse(songs_t *s, const uint8_t *bytes, long size)
{
    s->count = 0;

    if (size < 1 || bytes[0] == 0 || bytes[0] > MOST_TRACKS) {
        return false;
    }

    long at = 1;

    for (int i = 0; i < bytes[0]; i++) {
        at = parse_track(&s->tracks[i], bytes, size, at);

        if (at < 0) {
            return false;
        }
    }

    s->count = bytes[0];
    return true;
}

bool songs_load(songs_t *s, const char *assets_directory, char *error, size_t error_size)
{
    char path[1024];

    memset(s, 0, sizeof *s);
    snprintf(path, sizeof path, "%s/music.mbk", assets_directory);

    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        snprintf(error, error_size, "%s: cannot open it; extract the art again", path);
        return false;
    }

    s->bytes = malloc(MOST_BYTES);

    size_t size = s->bytes != NULL ? fread(s->bytes, 1, MOST_BYTES, file) : 0;

    fclose(file);

    if (s->bytes == NULL || !songs_parse(s, s->bytes, (long)size)) {
        snprintf(error, error_size, "%s: it is damaged; extract the art again", path);
        songs_free(s);
        return false;
    }

    return true;
}

void songs_free(songs_t *s)
{
    free(s->bytes);
    memset(s, 0, sizeof *s);
}
