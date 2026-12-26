#include "skate/game/sound.h"

#include <stdlib.h>
#include <string.h>

#include "common/random.h"
#include "host/host.h"

enum {
    TIMER_SONG_HZ = 96,
    TIMER_SPEAKER_MUSIC_HZ = 140,
    TIMER_SWEEP_HZ = 150,
    FULL_VOLUME = 0x80,
    EFFECT_CHANNEL = 8,
    MAX_CALLS_PER_TICK = 1000 /* the original would hang on a song that never waits */
};

/* snd_FNum */
static const uint16_t note_numbers[12] = {0x22B2, 0x22DB, 0x2306, 0x2334, 0x2365, 0x2399,
                                          0x23CF, 0x2605, 0x2623, 0x2644, 0x2667, 0x268B};

/* snd_OpOfs: the operators of each channel */
static const uint8_t operators[SOUND_CHANNELS][2] = {{0, 3},   {1, 4},   {2, 5},   {8, 11}, {9, 12},
                                                     {10, 13}, {16, 19}, {17, 20}, {18, 21}};

/* snd_SfxInstr */
static const uint8_t effect_instruments[17] = {0x96, 0x97, 0x91, 0x95, 0x93, 0x62, 0x3A, 0x00, 0x91,
                                               0x62, 0x96, 0x03, 0x61, 0x97, 0x91, 0x03, 0x00};

void sound_init(sound_t *s, const songs_t *songs, sound_mode_t mode, chip_writer_t write, void *context)
{
    memset(s, 0, sizeof *s);
    s->songs = songs;
    s->mode = mode;
    s->write = write;
    s->context = context;
}

static void emit(sound_t *s, sound_chip_t chip, unsigned reg, unsigned value)
{
    if (s->write != NULL) {
        chip_write_t w;
        w.chip = (uint8_t)chip;
        w.reg = (uint8_t)reg;
        w.value = (uint16_t)value;
        s->write(s->context, s->tick, w);
    }
}

/* Only the low bytes reach the chip. snd_AdlibWrite, SKATE 1ded:002d */
static void adlib_write(sound_t *s, unsigned reg, unsigned value)
{
    emit(s, CHIP_OPL2, reg & 0xFF, value & 0xFF);
}

/* snd_SpeakerOff, SKATE 1ded:0000 */
static void speaker_off(sound_t *s)
{
    s->port61 &= 0xFE;
    emit(s, CHIP_SPEAKER_GATE, 0, s->port61);
}

/* snd_SpeakerOn, SKATE 1ded:000b */
static void speaker_on(sound_t *s)
{
    s->port61 |= 3;
    emit(s, CHIP_SPEAKER_GATE, 0, s->port61);
}

/* snd_SetSpeakerDivisor, SKATE 1ded:0016 */
static void set_speaker_divisor(sound_t *s, uint16_t divisor)
{
    emit(s, CHIP_SPEAKER_DIVISOR, 0, divisor);
}

static uint8_t bank_byte(const sound_t *s, long at)
{
    if (s->songs == NULL || s->songs->bank == NULL || at < 0 || at >= SONG_BANK_SIZE) {
        return 0;
    }
    return s->songs->bank[at];
}

static uint16_t bank_word(const sound_t *s, long at)
{
    return (uint16_t)(bank_byte(s, at) | bank_byte(s, at + 1) << 8);
}

static uint16_t speaker_word(const sound_t *s, long at)
{
    if (s->songs == NULL || s->songs->speaker == NULL || at < 0 || at + 1 >= SPEAKER_MUSIC_SIZE) {
        return 0;
    }
    return (uint16_t)(s->songs->speaker[at] | s->songs->speaker[at + 1] << 8);
}

/* snd_AdlibSetInstrument, SKATE 1ded:0075 */
static void set_instrument(sound_t *s, unsigned channel, unsigned instrument)
{
    if (channel == EFFECT_CHANNEL && s->mode == SOUND_ADLIB) {
        return;
    }
    if (channel == 0xFF) {
        channel = EFFECT_CHANNEL;
    }
    if (channel >= SOUND_CHANNELS || instrument >= INSTRUMENT_COUNT) {
        return; /* the original read past its tables */
    }
    const uint8_t *bytes = sound_instruments[instrument];
    static const uint8_t registers[5] = {0x20, 0x40, 0x60, 0x80, 0xE0};
    for (size_t i = 0; i < 5; i++) {
        adlib_write(s, registers[i] + operators[channel][0], bytes[2 * i]);
        adlib_write(s, registers[i] + operators[channel][1], bytes[2 * i + 1]);
    }
    adlib_write(s, 0xC0 + channel, bytes[10]);
    sound_channel_t *c = &s->channels[channel];
    c->level1 = bytes[2];
    c->level2 = bytes[3];
    c->connection = bytes[10];
    c->key = 0;
    c->volume = 0xFF;
}

/* An operator's level at this volume, out of 128. */
static uint8_t level(uint8_t base, int volume)
{
    return (uint8_t)((base & 0xC0) | (uint8_t)(63 - (63 - (base & 0x3F)) * volume / 128));
}

/* snd_AdlibApplyVolume, SKATE 1ded:01af */
static void apply_volume(sound_t *s, unsigned channel)
{
    const sound_channel_t *c = &s->channels[channel];
    adlib_write(s, operators[channel][1] + 0x40,
                (c->level2 & 0xC0) |
                    (uint8_t)(63 - (63 - (c->level2 & 0x3F)) * c->volume / 128 * s->master_volume / 128));
    uint8_t first = (uint8_t)((c->level1 & 0xC0) |
                              (uint8_t)(63 - (63 - (c->level1 & 0x3F)) * c->volume / 128 * s->master_volume / 128));
    if ((c->connection & 1) == 1) {
        adlib_write(s, operators[channel][0] + 0x40, first);
    }
}

/* snd_SetMasterVolume, SKATE 1ded:02af */
static void set_master_volume(sound_t *s, int volume)
{
    if (!s->on) {
        volume = 0;
    }
    s->master_volume = (int16_t)volume;
    if (s->mode != SOUND_SPEAKER) {
        for (unsigned channel = 0; channel <= 7; channel++) {
            apply_volume(s, channel);
        }
    }
}

/* snd_AdlibReset, SKATE 1ded:02ea */
static void adlib_reset(sound_t *s)
{
    for (unsigned reg = 1; reg <= 0xF5; reg++) {
        adlib_write(s, reg, 0);
    }
    adlib_write(s, 4, 6);
    adlib_write(s, 1, 0x20);
    s->master_volume = FULL_VOLUME;
}

/* snd_AdlibNoteOn, SKATE 1ded:0330 */
static void note_on(sound_t *s, unsigned channel, unsigned note)
{
    uint16_t f = note_numbers[note % 12];
    uint8_t octave = (uint8_t)(note / 12);
    adlib_write(s, channel + 0xA0, f & 0xFF);
    uint8_t b = (uint8_t)((f >> 8) + (octave << 2));
    adlib_write(s, channel + 0xB0, b);
    s->channels[channel].key = b;
}

/* snd_AdlibPlayNote, SKATE 1ded:03a7 */
static void play_note(sound_t *s, unsigned channel, unsigned note, unsigned volume)
{
    if (!s->on) {
        return;
    }
    if (s->mode != SOUND_SPEAKER && channel < 8) {
        if (s->channels[channel].volume != volume) {
            s->channels[channel].volume = (uint8_t)volume;
            apply_volume(s, channel);
        }
        note_on(s, channel, note);
    }
}

/* snd_AdlibPlayEffectNote, SKATE 1ded:03fc */
static void play_effect_note(sound_t *s, unsigned note, int volume)
{
    const sound_channel_t *c = &s->channels[EFFECT_CHANNEL];
    adlib_write(s, operators[EFFECT_CHANNEL][1] + 0x40, level(c->level2, volume));
    if ((c->connection & 1) == 1) {
        adlib_write(s, operators[EFFECT_CHANNEL][0] + 0x40, level(c->level1, volume));
    }
    note_on(s, EFFECT_CHANNEL, note);
}

/* snd_AdlibNoteOff, SKATE 1ded:07b5 */
static void note_off(sound_t *s, unsigned channel)
{
    if (s->mode != SOUND_SPEAKER && channel < 8) {
        adlib_write(s, channel + 0xB0, s->channels[channel].key & 0x1F);
    }
}

/* snd_SpeakerSweep, SKATE 1ded:0815 */
static void speaker_sweep(sound_t *s, uint16_t divisor, int16_t step, int16_t accel, uint16_t ticks)
{
    s->tick_enabled = 0;
    s->speaker_sweep = true;
    speaker_off(s);
    s->sweep_divisor = divisor;
    s->sweep_step = step;
    s->sweep_accel = accel;
    s->sweep_ticks = ticks;
    speaker_on(s);
    s->tick_count = 1;
    s->rate = TIMER_SWEEP_HZ;
    s->tick_enabled = 1;
}

/* snd_SpeakerTone, SKATE 1ded:0857 */
static void speaker_tone(sound_t *s, uint16_t divisor)
{
    if (!s->on) {
        return;
    }
    if (divisor == 0) {
        speaker_off(s);
        return;
    }
    set_speaker_divisor(s, divisor);
    s->port61 |= 3;
    emit(s, CHIP_SPEAKER_GATE, 0, s->port61);
}

/* snd_AdlibSilence, SKATE 1ded:0bf1 */
static void silence(sound_t *s)
{
    if (s->mode == SOUND_SPEAKER) {
        return;
    }
    set_master_volume(s, 0);
    s->tick_enabled = 0;
    for (unsigned channel = 0; channel <= 8; channel++) {
        note_off(s, channel);
    }
    for (unsigned reg = 0x80; reg <= 0x95; reg++) {
        adlib_write(s, reg, 0x0F);
    }
    s->rate = 0;
}

/* One step of the speaker's sweep or tune. MusicTick's first half. */
static uint16_t speaker_music_tick(sound_t *s)
{
    if (s->speaker_sweep) {
        s->song_ticks++;
        s->sweep_divisor = (uint16_t)(s->sweep_divisor + s->sweep_step);
        s->sweep_step = (int16_t)(s->sweep_step + s->sweep_accel);
        set_speaker_divisor(s, s->sweep_divisor);
        s->sweep_ticks--;
        if (s->sweep_ticks == 0) {
            s->tick_enabled = 0;
            speaker_off(s);
            s->rate = 0;
        }
        return 2;
    }
    speaker_tone(s, speaker_word(s, (long)s->speaker_index * 4 + 2));
    s->speaker_index++;
    uint16_t wait = speaker_word(s, (long)s->speaker_index * 4);
    if (wait == 0) {
        s->speaker_index = s->speaker_loop;
    }
    s->song_ticks = (uint16_t)(s->song_ticks + 7L * wait / 12);
    return wait;
}

/* One event of the AdLib song. MusicTick's second half. */
static uint16_t song_tick(sound_t *s)
{
    if (s->master_volume <= 50) {
        s->fading = false;
        silence(s);
    }
    if (s->fading) {
        set_master_volume(s, s->master_volume - 2);
    }
    long at = s->song_position;
    uint8_t type = bank_byte(s, at + 2);
    unsigned channel = type & 0x0F;
    switch (type & 0xF0) {
    case 0x00:
        play_note(s, channel, (uint8_t)(bank_byte(s, at + 3) + s->transpose), bank_byte(s, at + 4));
        break;
    case 0x10:
        note_off(s, channel);
        break;
    case 0x20:
        set_instrument(s, channel, bank_byte(s, at + 3));
        break;
    case 0x30:
        if (s->loop) {
            s->song_position = s->song_start;
            return bank_word(s, s->song_start);
        }
        s->tick_enabled = 0;
        return 0x0FFF;
    default:
        break;
    }
    at += 5;
    uint16_t wait = bank_word(s, at);
    s->song_ticks = (uint16_t)(s->song_ticks + wait);
    s->song_position = at;
    return wait;
}

/* MusicTick, SKATE 1ded:0886: the ticks to its next call. */
static uint16_t music_tick(sound_t *s)
{
    if (s->mode == SOUND_SPEAKER) {
        return speaker_music_tick(s);
    }
    return song_tick(s);
}

/* Int8Handler, TIMER.ASM */
void sound_tick(sound_t *s)
{
    s->tick++;
    if (s->tick_enabled == 0) {
        return;
    }
    s->tick_count--;
    if (s->tick_count != 0) {
        return;
    }
    for (int calls = 0; calls < MAX_CALLS_PER_TICK; calls++) {
        uint16_t wait = music_tick(s);
        if ((uint16_t)(0U - s->tick_count) < wait) {
            s->tick_count = (uint16_t)(s->tick_count + wait);
            return;
        }
        s->tick_count = 0;
    }
}

/* snd_Start, SKATE 1ded:0d20 */
static void start(sound_t *s)
{
    if (s->mode != SOUND_SPEAKER) {
        adlib_reset(s);
        s->tick_enabled = 0;
        s->tick_count = 0x190;
        s->loop = false;
        s->transpose = 0;
        return;
    }
    s->tick_enabled = 0;
    s->tick_count = 0x190;
    s->speaker_sweep = true;
    s->rate = 0;
}

/* snd_Shutdown, SKATE 1ded:0e5f */
static void shut_down(sound_t *s)
{
    if (s->mode != SOUND_SPEAKER) {
        silence(s);
        adlib_reset(s);
        return;
    }
    s->tick_enabled = 0;
    speaker_off(s);
}

/* snd_LoadSongBank, SKATE 1ded:09ca */
static void load_bank(sound_t *s, int slot, long offset)
{
    song_bank_t *bank = &s->banks[slot];
    bank->count = bank_byte(s, offset);
    long at = offset + 1;
    for (int i = 0; i < bank->count; i++) {
        bank->sizes[i] = bank_word(s, at);
        bank->items[i] = at + 2;
        at += 2 + (long)bank->sizes[i];
    }
}

/* snd_PlaySong, SKATE 1ded:0c48 */
static void play_song(sound_t *s, int bank, int song, bool loop)
{
    if (s->mode == SOUND_SPEAKER) {
        s->waiting_song.state = SONG_NEW;
        s->waiting_song.bank = bank;
        s->waiting_song.song = song;
        s->waiting_song.loop = loop;
        return;
    }
    silence(s);
    s->song_start = song < s->banks[bank].count ? s->banks[bank].items[song] : SONG_BANK_SIZE;
    s->song_position = s->song_start;
    s->tick_count = 1;
    s->transpose = 0;
    s->loop = loop;
    s->song_ticks = 0;
    set_master_volume(s, FULL_VOLUME);
    s->fading = false;
    s->rate = TIMER_SONG_HZ;
    s->tick_enabled = 1;
}

/* snd_FadeOutSong, SKATE 1ded:0ceb */
static void fade_out(sound_t *s)
{
    s->fading = true;
    s->waiting_song.state = SONG_NONE;
}

/* snd_SetSoundOn, SKATE 1ded:0cf5 */
static void set_on(sound_t *s, bool on)
{
    s->on = on;
    if (s->mode != SOUND_SPEAKER) {
        set_master_volume(s, on ? FULL_VOLUME : 0);
    }
}

typedef struct sweep {
    uint16_t divisor;
    int16_t step, accel;
    uint16_t ticks;
} sweep_t;

/* snd_PlayEffect, SKATE 1ded:04c2 */
static void play_effect(sound_t *s, uint32_t *random_seed, sound_effect_t effect)
{
    /* The AdLib's note and volume of each effect; note -1: none. */
    static const int notes[17][2] = {{0x3C, 0x80}, {0x14, 0x80}, {0x32, 0x80}, {0x46, 0x80}, {5, 0x64},    {0, 0x80},
                                     {0x0A, 0x78}, {-1, 0},      {0x22, 0x80}, {5, 0x80},    {0x32, 0x80}, {5, 0x80},
                                     {0x24, 0x80}, {0x0E, 0x80}, {0x3C, 0x80}, {0x18, 0x80}, {-1, 0}};
    static const sweep_t sweeps[17] = {{0x5DC, 50, 50, 20},    {0x1F40, 350, 0, 6},    {0x258, -3, 0, 50},
                                       {0x2710, 10, 3, 25},    {0x2328, 1, 0, 6},      {0x157C, 0, 2, 30},
                                       {0x1194, 0, 2, 10},     {0x1B58, -20, 3, 40},   {0x1194, 0, -2, 30},
                                       {0x2710, 10, 3, 20},    {0x1D4C, -50, -15, 20}, {0x1964, -50, 50, 20},
                                       {0x26AC, -10, -50, 30}, {0x1644, 300, 0, 15},   {0x1F40, -10, 0, 15},
                                       {0x5DC, -5, 0, 30},     {0x2710, 10, 3, 25}};
    if (!s->on || effect < 0 || effect > SND_KEY_L5) {
        return;
    }
    if (s->mode == SOUND_ADLIB) {
        adlib_write(s, 0xB8, s->channels[EFFECT_CHANNEL].key & 0x1F); /* snd_SfxNoteOff */
        set_instrument(s, 0xFF, effect_instruments[effect]);
        if (effect == SND_FLYER) {
            play_effect_note(s, random_below(random_seed, 4), 0x80);
        } else if (notes[effect][0] >= 0) {
            play_effect_note(s, (unsigned)notes[effect][0], notes[effect][1]);
        }
    } else if (s->mode == SOUND_SPEAKER) {
        const sweep_t *w = &sweeps[effect];
        speaker_sweep(s, w->divisor, w->step, w->accel, w->ticks);
    }
}

static void run_speaker_music(sound_t *s, uint16_t tick_count)
{
    s->rate = TIMER_SPEAKER_MUSIC_HZ;
    s->speaker_sweep = false;
    s->tick_count = tick_count;
    s->tick_enabled = 1;
}

/* snd_SpeakerMusicStart, SKATE 1ded:0e17 */
static void start_speaker_music(sound_t *s, uint16_t start)
{
    s->speaker_loop = start;
    s->speaker_index = start;

    if (s->mode != SOUND_SPEAKER) {
        s->waiting_tune.waits = true;
        s->waiting_tune.tick_count = 1;
        return;
    }

    s->song_ticks = 0;
    run_speaker_music(s, 1);
}

static void stop_speaker(sound_t *s)
{
    s->tick_enabled = 0;
    speaker_off(s);
    s->speaker_sweep = true;
    s->rate = 0;
}

/* snd_SpeakerStopMusic, SKATE 1ded:0e47 */
static void stop_speaker_music(sound_t *s)
{
    s->waiting_tune.waits = false;

    if (s->mode == SOUND_SPEAKER) {
        stop_speaker(s);
    }
}

/* Nothing on the AdLib sounds any longer. The instruments stay as they are, unlike with snd_AdlibSilence. */
static void mute_adlib(sound_t *s)
{
    set_master_volume(s, 0);

    for (unsigned channel = 0; channel < EFFECT_CHANNEL; channel++) {
        note_off(s, channel);
    }

    adlib_write(s, 0xB0 + EFFECT_CHANNEL, s->channels[EFFECT_CHANNEL].key & 0x1F);
    adlib_write(s, 0x40 + operators[EFFECT_CHANNEL][0], 0x3F); /* the next effect sets both again */
    adlib_write(s, 0x40 + operators[EFFECT_CHANNEL][1], 0x3F);
}

static void switch_to_speaker(sound_t *s)
{
    s->waiting_song.state = s->tick_enabled != 0 && !s->fading ? SONG_PAUSED : SONG_NONE;
    s->waiting_song.tick_count = s->tick_count;
    mute_adlib(s);
    s->tick_enabled = 0;
    s->rate = 0;
    s->speaker_sweep = true;
    s->mode = SOUND_SPEAKER;

    if (s->waiting_tune.waits) {
        s->waiting_tune.waits = false;
        run_speaker_music(s, s->waiting_tune.tick_count);
    }
}

static void switch_to_adlib(sound_t *s)
{
    waiting_song_t song = s->waiting_song;

    uint16_t clock = s->song_ticks;

    s->waiting_tune.waits = s->tick_enabled != 0 && !s->speaker_sweep; /* not an effect */
    s->waiting_tune.tick_count = s->tick_count;
    stop_speaker(s);
    s->mode = SOUND_ADLIB;
    s->waiting_song.state = SONG_NONE;

    if (song.state == SONG_PAUSED) {
        s->tick_count = song.tick_count;
        set_master_volume(s, FULL_VOLUME);
        s->rate = TIMER_SONG_HZ;
        s->tick_enabled = 1;
        return;
    }

    adlib_reset(s); /* the game may have started with the speaker */

    if (song.state == SONG_NEW) {
        play_song(s, song.bank, song.song, song.loop);
        s->song_ticks = clock;
    }
}

static void switch_card(sound_t *s)
{
    if (s->mode == SOUND_ADLIB) {
        switch_to_speaker(s);
    } else {
        switch_to_adlib(s);
    }
}

unsigned sound_ticks_per_second(const sound_t *s)
{
    return s->tick_enabled != 0 ? s->rate : 0;
}

uint16_t sound_song_ticks(const sound_t *s)
{
    host_lock_sound();
    uint16_t ticks = s->song_ticks;
    host_unlock_sound();
    return ticks;
}

/* ---- what the game calls, with the host's sound thread kept out ---- */

void sound_start(sound_t *s)
{
    host_lock_sound();
    start(s);
    host_unlock_sound();
}

void sound_shutdown(sound_t *s)
{
    host_lock_sound();
    shut_down(s);
    host_unlock_sound();
}

void sound_load_bank(sound_t *s, int slot, long offset)
{
    host_lock_sound();
    load_bank(s, slot, offset);
    host_unlock_sound();
}

void sound_play_song(sound_t *s, int bank, int song, bool loop)
{
    host_lock_sound();
    play_song(s, bank, song, loop);
    host_unlock_sound();
}

void sound_silence(sound_t *s)
{
    host_lock_sound();
    silence(s);
    host_unlock_sound();
}

void sound_fade_out(sound_t *s)
{
    host_lock_sound();
    fade_out(s);
    host_unlock_sound();
}

void sound_set_on(sound_t *s, bool on)
{
    host_lock_sound();
    set_on(s, on);
    host_unlock_sound();
}

void sound_play_effect(sound_t *s, uint32_t *random_seed, sound_effect_t effect)
{
    host_lock_sound();
    play_effect(s, random_seed, effect);
    host_unlock_sound();
}

void sound_start_speaker_music(sound_t *s, uint16_t start)
{
    host_lock_sound();
    start_speaker_music(s, start);
    host_unlock_sound();
}

void sound_stop_speaker_music(sound_t *s)
{
    host_lock_sound();
    stop_speaker_music(s);
    host_unlock_sound();
}

void sound_switch_card(sound_t *s)
{
    host_lock_sound();
    switch_card(s);
    host_unlock_sound();
}
