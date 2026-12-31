/* driver.h: the original's sound unit below its switches: songs on the AdLib at 96 ticks a second, with the effects on its
 * voice 8, or the PC speaker's tunes and sweeps. It says what to write to the chips. sound.h is what the game uses. */
#ifndef ISLE_GAME_DRIVER_H
#define ISLE_GAME_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "common/adlib.h"
#include "isle/game/songs.h"

typedef enum sound_device {
    DEVICE_ADLIB = 0,
    DEVICE_SPEAKER = 2
} sound_device_t;

typedef enum driver_chip {
    DRIVER_OPL2,
    DRIVER_SPEAKER_DIVISOR,
    DRIVER_SPEAKER_GATE, /* port 61h */
    DRIVER_SPEAKER_PITCH, /* a divisor that lets the wave go on */
    DRIVER_TIMER /* the timer's own divisor, for the traces: the host asks driver_ticks_per_second */
} driver_chip_t;

/* tick: how many there have been. */
typedef void (*driver_writer_t)(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value);

/* ---- driver_tables.c ---- */

enum {
    TUNES = 3,
    EFFECTS = 11
};

/* A note of a speaker tune; divisor 0 is a rest. */
typedef struct tune_step {
    uint16_t length, divisor;
} tune_step_t;

typedef struct tune {
    const tune_step_t *steps;
    int count;
    int times; /* 0: for ever */
} tune_t;

/* A sliding tone: at each step, change is added to the divisor and growth to change. */
typedef struct sweep {
    int16_t divisor, change, growth, steps;
} sweep_t;

extern const tune_t driver_tunes[TUNES];
extern const uint8_t driver_effect_instruments[EFFECTS];
extern const sweep_t driver_sweeps[EFFECTS];

/* ---- the driver ---- */

typedef struct driver {
    const songs_t *songs; /* NULL: none */
    sound_device_t device;
    driver_writer_t write; /* NULL: none */
    void *context;
    uint32_t tick;

    /* TIMER.ASM's */
    uint16_t tick_count; /* ticks to the next step */
    bool playing; /* TickEnabled */
    unsigned rate; /* ticks a second; 0: the clock's own 18.2 */

    adlib_t adlib;
    const track_t *track;
    int position; /* its next event */
    bool again;

    uint8_t port61;
    bool sweeping; /* else a tune */
    sweep_t sweep;
    const tune_t *tune;
    int tune_position, repeats;
    int note_left;
    uint16_t note_divisor;
    int vibrato, vibrato_step;

    /* the AdLib's song while the speaker is heard */
    bool paused;
    uint16_t paused_tick_count;
} driver_t;

/* The songs are used, not owned. StartUp's part of it, and snd_Init, ISLE 22ef:0d57 */
void driver_init(driver_t *p, const songs_t *songs, sound_device_t device, driver_writer_t write, void *context);

/* The host's ticks run it from now on, until host_stop_sound_driver; what it writes goes to the host's chips if it gets
 * driver_write_to_host. There is one at a time. */
void driver_run_on_host(driver_t *p);
void driver_write_to_host(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value);

/* Silences the device. snd_Close, ISLE 22ef:0dbe */
void driver_close(driver_t *p);

/* On the AdLib only; a track that is not there plays nothing. snd_PlaySong, ISLE 22ef:0c30 */
void driver_play_song(driver_t *p, int track, bool again);

/* On the AdLib only. snd_StopMusic, ISLE 22ef:0bd8 */
void driver_stop_song(driver_t *p);

/* The speaker has no volume: it does not play an effect of 80 or less, and one ends its tune.
 * snd_PlayEffect, ISLE 22ef:0529 */
void driver_play_effect(driver_t *p, uint8_t effect, int volume);

/* On the speaker only: 1 goes on for ever, 2 and 3 are played eight times. snd_PlayTune, ISLE 22ef:0def */
void driver_play_tune(driver_t *p, int tune);

/* On the speaker only. snd_StopTune, ISLE 22ef:0e58 */
void driver_stop_tune(driver_t *p);

/* On the speaker an effect counts too, as in the original. */
bool driver_is_playing(const driver_t *p);

/* Silences the device and goes on with the other, which the original cannot do. */
void driver_use_device(driver_t *p, sound_device_t device);

/* The song that driver_use_device cut off goes on where it was. False: there is none. */
bool driver_resume_song(driver_t *p);

/* These two are the host's, which may call them on a thread of its own, or in the timer's interrupt, at any moment. The
 * others keep it out while they work. */

/* 0 when nothing plays. */
unsigned driver_ticks_per_second(const driver_t *p);

/* Int8Handler, ISLE 22ef:1315 */
void driver_tick(driver_t *p);

#endif
