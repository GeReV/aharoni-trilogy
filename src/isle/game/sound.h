/* sound.h: what the game asks of the sound unit, and what it reads back from it: the switches of the music and the effects,
 * and the one effect of a turn. driver.h makes the sounds. The game that is looked ahead to asks for nothing. */
#ifndef ISLE_GAME_SOUND_H
#define ISLE_GAME_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "isle/game/driver.h"

typedef struct game game_t;

typedef enum sound_effect {
    EFFECT_SHOT = 0,
    EFFECT_MAGIC = 1, /* healed, or won over by a monk */
    EFFECT_DRAGON_BEATEN = 4,
    EFFECT_BLOW = 5,
    EFFECT_BLOW_ON_BUILDING = 6,
    EFFECT_WARNING = 7,
    EFFECT_EXPLOSION = 9,
    EFFECT_COLLAPSE = 10
} sound_effect_t;

/* For the trace runner. */
typedef enum sound_call {
    CALL_PLAY_TRACK,
    CALL_PLAY_EFFECT,
    CALL_PLAY_TUNE,
    CALL_STOP_TUNE,
    CALL_TOGGLE_MUSIC
} sound_call_t;

typedef struct sound {
    uint8_t device; /* sound_device_t */
    int16_t track; /* the last one asked for */
    bool music_on, effects_on;
    bool music_chosen; /* the player has switched it */

    /* for sound_switch_device */
    bool has_track; /* one was asked for */
    bool again; /* track goes on for ever */
    int song; /* the track that the AdLib plays, or that waits for it; or NO_SONG */
    int tune; /* the speaker's of the present scene; 0: none */

    bool on_host;
    driver_t *driver; /* not part of the game, which is copied to look ahead */
} sound_t;

/* Starts the driver, whose writes to the chips go to write. The songs may be NULL. snd_Init, ISLE 22ef:0d57 */
void sound_init(sound_t *s,
                driver_t *driver,
                const songs_t *songs,
                sound_device_t device,
                driver_writer_t write,
                void *context);

/* The same on the host's chips and with its ticks, until sound_close. */
void sound_start(sound_t *s, driver_t *driver, const songs_t *songs, sound_device_t device);

/* Silences the host's chips. Harmless when sound_start was not called. snd_Close, ISLE 22ef:0dbe */
void sound_close(game_t *g);

/* TickEnabled. False when what played has ended. */
bool sound_is_playing(const game_t *g);

/* Does nothing if the track is on already, unless "force" is set. snd_PlayTrack, ISLE 22ef:0cee */
void sound_play_track(game_t *g, int track, bool force, bool again);

/* snd_PlayEffect, ISLE 22ef:0529 */
void sound_play_effect(game_t *g, uint8_t effect, int volume);

/* The speaker's own music: 1 to 3. snd_PlayTune, ISLE 22ef:0def */
void sound_play_tune(game_t *g, int tune);

/* snd_StopTune, ISLE 22ef:0e58 */
void sound_stop_tune(game_t *g);

/* snd_ToggleMusic, ISLE 22ef:0d23 */
void sound_toggle_music(game_t *g);

/* From one card to the other, which the original cannot do. The AdLib's song goes on where it was if the game still wants it;
 * what the game has asked for meanwhile begins. Returns the sign that says which card it is. */
const char *sound_switch_device(game_t *g);

/* ---- the one effect that is played in a turn ---- */

/* ClearSoundRequest, ISLE 1000:0bf5 */
void sound_clear_request(game_t *g);

/* Any request before it is forgotten. RequestSound, ISLE 1000:0ca8 */
void sound_request(game_t *g, sound_effect_t effect, int priority);

/* At a point of the map: the nearer to the pointer, the more important. RequestSoundAt, ISLE 1000:0c2e */
void sound_request_at(game_t *g, sound_effect_t effect, int x, int y);

/* Unless it is too far away. PlayPendingSound, ISLE 1000:0c07 */
void sound_play_request(game_t *g);

#endif
