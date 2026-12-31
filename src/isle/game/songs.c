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

/* -1 if it cannot be told. */
static long size_of(FILE *file)
{
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;

    return fseek(file, 0, SEEK_SET) == 0 ? size : -1;
}

/* What is wrong, or NULL. */
static const char *load(songs_t *s, FILE *file)
{
    static const char damaged[] = "it is damaged; extract the art again";
    long size = size_of(file);

    if (size < 1 || size > MOST_BYTES) {
        return damaged;
    }

    s->bytes = malloc((size_t)size);

    if (s->bytes == NULL) {
        return "not enough memory";
    }

    if (fread(s->bytes, 1, (size_t)size, file) != (size_t)size || !songs_parse(s, s->bytes, size)) {
        return damaged;
    }

    return NULL;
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

    const char *problem = load(s, file);

    fclose(file);

    if (problem != NULL) {
        snprintf(error, error_size, "%s: %s", path, problem);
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
