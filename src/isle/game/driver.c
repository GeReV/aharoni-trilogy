/* Under DOS the timer interrupt runs what is here, on a stack of its own: pass no pointers to locals. */
#include "isle/game/driver.h"

#include <stddef.h>
#include <string.h>

#include "host/host.h"

enum {
    TIMER_HZ = 1193180,
    SONG_HZ = 96,
    SWEEP_HZ = 150,
    TUNE_HZ = 300,
    FIRST_TICK_COUNT = 400,
    SPEAKER_STEP = 2, /* ticks from one step of the speaker to the next */
    EFFECT_NOTE = 20,
    SPEAKER_SILENT = 80,
    GATE = 1,
    GATE_AND_DATA = 3,
    MOST_STEPS_PER_TICK = 1000 /* the original would hang on a song that never waits */
};

static void emit(driver_t *p, driver_chip_t chip, uint8_t reg, unsigned value)
{
    if (p->write != NULL) {
        p->write(p->context, p->tick, chip, reg, (uint16_t)value);
    }
}

static void write_adlib(void *context, uint8_t reg, uint8_t value)
{
    emit(context, DRIVER_OPL2, reg, value);
}

/* snd_SetTimerRate, ISLE 22ef:0729; TimerSetRate */
static void set_rate(driver_t *p, unsigned rate)
{
    p->rate = rate;
    emit(p, DRIVER_TIMER, 0, rate > 0 ? (TIMER_HZ + rate / 2) / rate : 0);
}

/* ---- the speaker ---- */

/* snd_SpeakerOff, ISLE 22ef:0000 */
static void speaker_off(driver_t *p)
{
    p->port61 &= (uint8_t)~GATE;
    emit(p, DRIVER_SPEAKER_GATE, 0, p->port61);
}

/* snd_SpeakerOn, ISLE 22ef:000b */
static void speaker_on(driver_t *p)
{
    p->port61 |= GATE_AND_DATA;
    emit(p, DRIVER_SPEAKER_GATE, 0, p->port61);
}

/* snd_StartSweep, ISLE 22ef:0757 */
static void start_sweep(driver_t *p, const sweep_t *sweep)
{
    p->playing = false;
    speaker_off(p);
    p->sweep = *sweep;
    speaker_on(p);
    p->tick_count = 1;
    set_rate(p, SWEEP_HZ);
    p->sweeping = true;
    p->playing = true;
}

static void step_sweep(driver_t *p)
{
    sweep_t *sweep = &p->sweep;

    sweep->divisor = (int16_t)(sweep->divisor + sweep->change);
    sweep->change = (int16_t)(sweep->change + sweep->growth);
    emit(p, DRIVER_SPEAKER_DIVISOR, 0, (uint16_t)sweep->divisor);
    sweep->steps--;

    if (sweep->steps == 0) {
        p->playing = false;
        speaker_off(p);
        set_rate(p, 0);
    }
}

/* Does not set tick_count, like the original: the first tune waits for what snd_Init has set.
 * snd_StartSpeakerTune, ISLE 22ef:002d */
static void start_tune(driver_t *p, const tune_t *tune)
{
    set_rate(p, TUNE_HZ);
    p->tune = tune;
    p->tune_position = 0;
    p->repeats = tune->times;
    p->note_left = 1;
    p->sweeping = false;
    p->vibrato = 1;
    p->vibrato_step = 1;
    p->playing = true;
}

/* snd_StopSpeaker, ISLE 22ef:0082 */
static void stop_speaker(driver_t *p)
{
    p->playing = false;
    speaker_off(p);
}

/* The original writes the timer's control word before a rest too, which nobody hears: the gate closes. */
static void start_tune_note(driver_t *p)
{
    const tune_step_t *step = &p->tune->steps[p->tune_position];

    p->note_left = step->length * 3 + 1;
    p->note_divisor = step->divisor;
    p->tune_position++;

    if (p->note_divisor == 0) {
        speaker_off(p);
        return;
    }

    emit(p, DRIVER_SPEAKER_DIVISOR, 0, p->note_divisor);
    speaker_on(p);
}

/* The pitch wavers while the note lasts. */
static void waver(driver_t *p)
{
    if (p->note_divisor == 0) {
        return;
    }

    emit(p, DRIVER_SPEAKER_PITCH, 0, (uint16_t)(p->note_divisor + p->vibrato));
    speaker_on(p);
    p->vibrato += p->vibrato_step * 5;

    if (p->vibrato > 40 || p->vibrato < -20) {
        p->vibrato_step = -p->vibrato_step;
    }
}

static void step_tune(driver_t *p)
{
    p->note_left--;

    if (p->note_left != 0) {
        waver(p);
        return;
    }

    if (p->tune_position == p->tune->count) {
        p->repeats--;

        if (p->tune->times != 0 && p->repeats == 0) {
            stop_speaker(p);
            return;
        }

        p->tune_position = 0;
    }

    start_tune_note(p);
}

static uint16_t step_speaker(driver_t *p)
{
    if (p->sweeping) {
        step_sweep(p);
    } else {
        step_tune(p);
    }

    return SPEAKER_STEP;
}

/* ---- the AdLib ---- */

/* snd_StopMusic, ISLE 22ef:0bd8 */
static void stop_song(driver_t *p)
{
    p->playing = false;
    adlib_silence(&p->adlib);
    set_rate(p, 0);
}

/* The ticks before the event that is next. */
static uint16_t delay(const driver_t *p)
{
    const uint8_t *event = p->track->events + (size_t)p->position * EVENT_BYTES;

    return (uint16_t)(event[0] | event[1] << 8);
}

static uint16_t step_song(driver_t *p)
{
    const uint8_t *event = p->track->events + (size_t)p->position * EVENT_BYTES;
    unsigned voice = event[2] & 0x0FU;

    switch (event[2] & 0xF0) {
    case EVENT_NOTE:
        adlib_play_note(&p->adlib, voice, event[3], event[4]);
        break;
    case EVENT_NOTE_OFF:
        adlib_note_off(&p->adlib, voice);
        break;
    case EVENT_INSTRUMENT:
        adlib_set_instrument(&p->adlib, voice, event[3]);
        break;
    case EVENT_END:
        p->position = 0;

        if (!p->again) {
            p->playing = false;
        }

        return delay(p);
    default:
        break;
    }

    p->position++;
    return delay(p);
}

/* ---- the timer ---- */

/* MusicTick, ISLE 22ef:079a. Returns the ticks to the next call. */
static uint16_t step(driver_t *p)
{
    return p->device == DEVICE_SPEAKER ? step_speaker(p) : step_song(p);
}

void driver_tick(driver_t *p)
{
    p->tick++;

    if (!p->playing) {
        return;
    }

    p->tick_count--;

    if (p->tick_count != 0) {
        return;
    }

    for (int i = 0; i < MOST_STEPS_PER_TICK && p->playing; i++) {
        p->tick_count = step(p);

        if (p->tick_count != 0) {
            return;
        }
    }

    p->tick_count = 1;
}

unsigned driver_ticks_per_second(const driver_t *p)
{
    return p->playing ? p->rate : 0;
}

/* ---- what the game calls, with the host's sound thread kept out ---- */

void driver_init(driver_t *p, const songs_t *songs, sound_device_t device, driver_writer_t write, void *context)
{
    host_lock_sound();
    memset(p, 0, sizeof *p);
    p->songs = songs;
    p->device = device;
    p->write = write;
    p->context = context;
    p->adlib.write = write_adlib;
    p->adlib.context = p;
    p->tick_count = FIRST_TICK_COUNT;
    adlib_reset(&p->adlib); /* StartUp does it, whatever the device */

    if (device == DEVICE_SPEAKER) {
        p->sweeping = true;
        set_rate(p, 0);
    } else {
        adlib_reset(&p->adlib);
    }

    host_unlock_sound();
}

void driver_close(driver_t *p)
{
    host_lock_sound();

    if (p->device == DEVICE_SPEAKER) {
        set_rate(p, 0);
        stop_speaker(p);
    } else {
        stop_song(p);
        adlib_reset(&p->adlib);
    }

    host_unlock_sound();
}

static void play_song(driver_t *p, int track, bool again)
{
    stop_song(p);
    p->paused = false;

    if (p->songs == NULL || track < 0 || track >= p->songs->count) {
        return;
    }

    p->track = &p->songs->tracks[track];
    p->position = 0;
    p->again = again;
    p->tick_count = 1;
    adlib_set_volume(&p->adlib, ADLIB_FULL_VOLUME);
    set_rate(p, SONG_HZ);
    p->playing = true;
}

void driver_play_song(driver_t *p, int track, bool again)
{
    host_lock_sound();

    if (p->device != DEVICE_SPEAKER) {
        play_song(p, track, again);
    }

    host_unlock_sound();
}

void driver_stop_song(driver_t *p)
{
    host_lock_sound();

    if (p->device != DEVICE_SPEAKER) {
        stop_song(p);
        p->paused = false;
    }

    host_unlock_sound();
}

void driver_play_effect(driver_t *p, uint8_t effect, int volume)
{
    if (effect >= EFFECTS) {
        return;
    }

    host_lock_sound();

    if (p->device != DEVICE_SPEAKER) {
        adlib_begin_effect(&p->adlib, driver_effect_instruments[effect]);
        adlib_play_effect_note(&p->adlib, EFFECT_NOTE, (uint8_t)volume);
    } else if (volume > SPEAKER_SILENT) {
        start_sweep(p, &driver_sweeps[effect]);
    }

    host_unlock_sound();
}

void driver_play_tune(driver_t *p, int tune)
{
    if (tune < 1 || tune > TUNES) {
        return;
    }

    host_lock_sound();

    if (p->device == DEVICE_SPEAKER) {
        start_tune(p, &driver_tunes[tune - 1]);
    }

    host_unlock_sound();
}

void driver_stop_tune(driver_t *p)
{
    host_lock_sound();

    if (p->device == DEVICE_SPEAKER) {
        stop_speaker(p);
    }

    host_unlock_sound();
}

bool driver_is_playing(const driver_t *p)
{
    host_lock_sound();

    bool playing = p->playing;

    host_unlock_sound();
    return playing;
}

static void switch_to_speaker(driver_t *p)
{
    p->paused = p->playing;
    p->paused_tick_count = p->tick_count;
    p->playing = false;
    adlib_mute(&p->adlib);
    p->sweeping = true;
    p->tick_count = 1;
    p->device = DEVICE_SPEAKER;
}

static void switch_to_adlib(driver_t *p)
{
    stop_speaker(p);
    p->device = DEVICE_ADLIB;

    if (!p->paused) {
        adlib_reset(&p->adlib); /* the game may have started with the speaker */
    }
}

void driver_use_device(driver_t *p, sound_device_t device)
{
    host_lock_sound();

    if (device != p->device) {
        if (device == DEVICE_SPEAKER) {
            switch_to_speaker(p);
        } else {
            switch_to_adlib(p);
        }

        set_rate(p, 0);
    }

    host_unlock_sound();
}

bool driver_resume_song(driver_t *p)
{
    host_lock_sound();

    bool resumed = p->paused && p->device != DEVICE_SPEAKER;

    if (resumed) {
        p->paused = false;
        p->tick_count = p->paused_tick_count;
        adlib_set_volume(&p->adlib, ADLIB_FULL_VOLUME);
        set_rate(p, SONG_HZ);
        p->playing = true;
    }

    host_unlock_sound();
    return resumed;
}

/* ---- on the host ---- */

void driver_write_to_host(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    static const host_chip_t chips[] = {HOST_CHIP_OPL2, HOST_CHIP_SPEAKER_DIVISOR, HOST_CHIP_SPEAKER_GATE,
                                        HOST_CHIP_SPEAKER_PITCH};

    (void)context;
    (void)tick;

    if (chip != DRIVER_TIMER) {
        host_write_chip(chips[chip], reg, value);
    }
}

static unsigned host_rate(void *context)
{
    return driver_ticks_per_second(context);
}

static void host_tick(void *context)
{
    driver_tick(context);
}

void driver_run_on_host(driver_t *p)
{
    static host_sound_driver_t driver = {host_rate, host_tick, NULL};

    driver.context = p;
    host_start_sound_driver(&driver);
}
