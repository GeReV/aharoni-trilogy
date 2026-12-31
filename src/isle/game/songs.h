/* songs.h: music.mbk, the AdLib's songs. A byte with their number, then for each a word with its size and its events:
 * the ticks since the event before it (a word), what happens (a song_event_t and the voice), and two bytes for that. */
#ifndef ISLE_GAME_SONGS_H
#define ISLE_GAME_SONGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    MOST_TRACKS = 16,
    EVENT_BYTES = 5
};

/* The high half of an event's third byte. */
typedef enum song_event {
    EVENT_NOTE = 0x00, /* the note, its volume */
    EVENT_NOTE_OFF = 0x10,
    EVENT_INSTRUMENT = 0x20,
    EVENT_END = 0x30 /* every track's last event is one */
} song_event_t;

typedef struct track {
    const uint8_t *events;
    int event_count;
} track_t;

typedef struct songs {
    uint8_t *bytes;
    int count;
    track_t tracks[MOST_TRACKS];
} songs_t;

/* False with a message if the file is missing or damaged. */
bool songs_load(songs_t *s, const char *assets_directory, char *error, size_t error_size);
void songs_free(songs_t *s);

/* The tracks stay where they are, in bytes. False, and no tracks, if they are damaged. */
bool songs_parse(songs_t *s, const uint8_t *bytes, long size);

#endif
