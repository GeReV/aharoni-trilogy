/* sound.h: the original's sound driver: songs on the AdLib at 96 ticks a second, effects on its channel 8, or the PC
 * speaker's tune and sweeps. It says what it would write to the chips; nothing here makes a sound. */
#ifndef SKATE_GAME_SOUND_H
#define SKATE_GAME_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/songs.h"
#include "skate/game/types.h"

enum {
    INSTRUMENT_COUNT = 152,
    SOUND_CHANNELS = 9,
    BANK_SLOTS = 2,
    MAX_BANK_SONGS = 255
};

typedef enum sound_mode {
    SOUND_ADLIB = 0,
    SOUND_SPEAKER = 2
} sound_mode_t;

typedef enum sound_chip {
    CHIP_OPL2 = 0,
    CHIP_SPEAKER_DIVISOR = 1, /* the timer that makes the speaker's tone */
    CHIP_SPEAKER_GATE = 2     /* port 61h */
} sound_chip_t;

typedef struct chip_write {
    uint8_t chip; /* sound_chip_t */
    uint8_t reg;
    uint16_t value;
} chip_write_t;

typedef void (*chip_writer_t)(void *context, uint32_t tick, chip_write_t write);

extern const uint8_t sound_instruments[INSTRUMENT_COUNT][11];

/* snd_TChanRec */
typedef struct sound_channel {
    uint8_t level1, level2; /* the operators' KSL and TL */
    uint8_t connection;
    uint8_t volume; /* 80h full; FFh: set again at the next note */
    uint8_t key;    /* what register B0h holds */
} sound_channel_t;

typedef struct song_bank {
    int count;
    long items[MAX_BANK_SONGS]; /* where each song starts in song.mbk */
    uint16_t sizes[MAX_BANK_SONGS];
} song_bank_t;

/* The AdLib's song while the speaker is heard, and the speaker's tune while the AdLib is: see sound_switch_card. */
typedef enum waiting_song_state {
    SONG_NONE = 0,
    SONG_PAUSED, /* goes on where it was */
    SONG_NEW     /* the game asked for it since: starts at its beginning */
} waiting_song_state_t;

typedef struct waiting_song {
    waiting_song_state_t state;
    uint16_t tick_count; /* of a paused one */
    int bank, song; /* of a new one */
    bool loop;
} waiting_song_t;

typedef struct waiting_tune {
    bool waits;
    uint16_t tick_count;
} waiting_tune_t;

typedef struct sound {
    const songs_t *songs;
    chip_writer_t write;
    void *context;
    uint32_t tick; /* ticks of the timer so far */

    /* the unit's variables */
    uint16_t song_ticks; /* the song's clock */
    uint16_t tick_enabled;
    int16_t master_volume;
    sound_mode_t mode;
    bool on;
    uint16_t sweep_divisor, sweep_ticks;
    int16_t sweep_step, sweep_accel;
    uint16_t speaker_index, speaker_loop;
    bool speaker_sweep;
    sound_channel_t channels[SOUND_CHANNELS];
    song_bank_t banks[BANK_SLOTS];
    uint16_t tick_count; /* ticks to the next call of the driver */
    long song_start, song_position; /* in song.mbk */
    long song_end;
    bool fading, loop;
    uint8_t transpose;
    uint8_t port61;
    unsigned rate; /* ticks a second; 0: the clock's own 18.2 */

    /* not the unit's */
    waiting_song_t waiting_song;
    waiting_tune_t waiting_tune;
} sound_t;

/* Ready, silent, before snd_Start. The writes go to write, with its context; NULL for none. */
void sound_init(sound_t *s, const songs_t *songs, sound_mode_t mode, chip_writer_t write, void *context);

/* snd_Start, SKATE 1ded:0d20 */
void sound_start(sound_t *s);

/* snd_Shutdown, SKATE 1ded:0e5f */
void sound_shutdown(sound_t *s);

/* The bank that starts at offset in song.mbk, into slot 0 or 1. For the speaker too, unlike the
 * original: sound_switch_card may need it. snd_LoadSongBank, SKATE 1ded:09ca */
void sound_load_bank(sound_t *s, int slot, long offset);

/* snd_PlaySong, SKATE 1ded:0c48 */
void sound_play_song(sound_t *s, int bank, int song, bool loop);

/* snd_AdlibSilence, SKATE 1ded:0bf1 */
void sound_silence(sound_t *s);

/* snd_FadeOutSong, SKATE 1ded:0ceb */
void sound_fade_out(sound_t *s);

/* snd_SetSoundOn, SKATE 1ded:0cf5 */
void sound_set_on(sound_t *s, bool on);

/* Takes a random number for SND_FLYER on the AdLib with the sound on. snd_PlayEffect, SKATE 1ded:04c2 */
void sound_play_effect(sound_t *s, uint32_t *random_seed, sound_effect_t effect);

/* snd_SpeakerMusicStart, SKATE 1ded:0e17 */
void sound_start_speaker_music(sound_t *s, uint16_t start);

/* snd_SpeakerStopMusic, SKATE 1ded:0e47 */
void sound_stop_speaker_music(sound_t *s);

/* From the AdLib to the speaker or back, which the original cannot do. The AdLib's song and the
 * speaker's tune keep their places meanwhile. What the game starts for the card that is not heard begins with the switch.
 * The song's clock runs on. */
void sound_switch_card(sound_t *s);

/* The song's clock, which the intro's credits follow. */
uint16_t sound_song_ticks(const sound_t *s);

/* How many ticks a second the driver wants now; 0 when it wants none. */
unsigned sound_ticks_per_second(const sound_t *s);

/* sound_tick and sound_ticks_per_second are the host's, which may call them on a thread of its own at any moment. The
 * other functions keep it out while they work. */

/* What TIMER.ASM's INT 8 handler does with one tick. */
void sound_tick(sound_t *s);

#endif
