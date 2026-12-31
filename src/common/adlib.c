#include "common/adlib.h"

#include <stddef.h>

/* snd_FNum, snd_NoteFreq: with the key-on bit; the last five are a block higher */
static const uint16_t note_numbers[12] = {0x22B2, 0x22DB, 0x2306, 0x2334, 0x2365, 0x2399,
                                          0x23CF, 0x2605, 0x2623, 0x2644, 0x2667, 0x268B};

/* snd_OpOfs, snd_Operators */
static const uint8_t operators[ADLIB_VOICES][2] = {{0, 3},   {1, 4},   {2, 5},   {8, 11}, {9, 12},
                                                   {10, 13}, {16, 19}, {17, 20}, {18, 21}};

/* Only the low bytes reach the card. snd_AdlibWrite, SKATE 1ded:002d; snd_WriteAdLib, ISLE 22ef:0094 */
static void write(const adlib_t *a, unsigned reg, unsigned value)
{
    if (a->write != NULL) {
        a->write(a->context, (uint8_t)(reg & 0xFF), (uint8_t)(value & 0xFF));
    }
}

/* snd_AdlibReset, SKATE 1ded:02ea; snd_ResetAdLib, ISLE 22ef:0351 */
void adlib_reset(adlib_t *a)
{
    for (unsigned reg = 1; reg <= 0xF5; reg++) {
        write(a, reg, 0);
    }

    write(a, 4, 6);
    write(a, 1, 0x20);
    a->master = ADLIB_FULL_VOLUME;
}

static void set_instrument(adlib_t *a, unsigned voice, unsigned instrument)
{
    static const uint8_t registers[5] = {0x20, 0x40, 0x60, 0x80, 0xE0};

    if (instrument >= ADLIB_INSTRUMENTS) {
        return; /* the originals read past their tables */
    }

    const uint8_t *bytes = adlib_instruments[instrument];
    adlib_voice_t *v = &a->voices[voice];

    for (size_t i = 0; i < 5; i++) {
        write(a, (unsigned)registers[i] + operators[voice][0], bytes[2 * i]);
        write(a, (unsigned)registers[i] + operators[voice][1], bytes[2 * i + 1]);
    }

    write(a, 0xC0 + voice, bytes[10]);
    v->level1 = bytes[2];
    v->level2 = bytes[3];
    v->connection = bytes[10];
    v->key = 0;
    v->volume = 0xFF;
}

/* snd_AdlibSetInstrument, SKATE 1ded:0075; snd_SetInstrument, ISLE 22ef:00dc */
void adlib_set_instrument(adlib_t *a, unsigned voice, unsigned instrument)
{
    if (voice < ADLIB_EFFECT_VOICE) {
        set_instrument(a, voice, instrument);
    }
}

/* An operator's level at this volume and the music's. */
static unsigned level(uint8_t base, int volume, int master)
{
    return (base & 0xC0U) | (uint8_t)(63 - (63 - (base & 0x3F)) * volume / 128 * master / 128);
}

/* The first operator is heard by itself only when the connection bit is set. */
static void write_levels(const adlib_t *a, unsigned voice, int volume, int master)
{
    const adlib_voice_t *v = &a->voices[voice];

    write(a, 0x40U + operators[voice][1], level(v->level2, volume, master));

    if ((v->connection & 1) == 1) {
        write(a, 0x40U + operators[voice][0], level(v->level1, volume, master));
    }
}

/* snd_SetMasterVolume, SKATE 1ded:02af; snd_SetVolume, ISLE 22ef:0316 */
void adlib_set_volume(adlib_t *a, int volume)
{
    a->master = volume;

    for (unsigned voice = 0; voice < ADLIB_EFFECT_VOICE; voice++) {
        write_levels(a, voice, a->voices[voice].volume, volume);
    }
}

/* snd_AdlibNoteOn, SKATE 1ded:0330; snd_NoteOn, ISLE 22ef:0397 */
static void note_on(adlib_t *a, unsigned voice, unsigned note)
{
    unsigned number = note_numbers[note % 12];
    uint8_t key = (uint8_t)((number >> 8) + (note / 12 << 2));

    write(a, 0xA0 + voice, number);
    write(a, 0xB0 + voice, key);
    a->voices[voice].key = key;
}

/* snd_AdlibPlayNote, SKATE 1ded:03a7; snd_PlayNote, ISLE 22ef:040e */
void adlib_play_note(adlib_t *a, unsigned voice, unsigned note, unsigned volume)
{
    if (voice >= ADLIB_EFFECT_VOICE) {
        return;
    }

    if (a->voices[voice].volume != volume) {
        a->voices[voice].volume = (uint8_t)volume;
        write_levels(a, voice, a->voices[voice].volume, a->master);
    }

    note_on(a, voice, note);
}

/* snd_AdlibNoteOff, SKATE 1ded:07b5; snd_NoteOff, ISLE 22ef:06f7 */
void adlib_note_off(adlib_t *a, unsigned voice)
{
    if (voice < ADLIB_EFFECT_VOICE) {
        write(a, 0xB0 + voice, a->voices[voice].key & 0x1FU);
    }
}

/* snd_AdlibSilence, SKATE 1ded:0bf1; snd_StopMusic, ISLE 22ef */
void adlib_silence(adlib_t *a)
{
    adlib_set_volume(a, 0);

    for (unsigned voice = 0; voice < ADLIB_EFFECT_VOICE; voice++) {
        adlib_note_off(a, voice);
    }

    for (unsigned reg = 0x80; reg <= 0x95; reg++) {
        write(a, reg, 0x0F);
    }
}

/* snd_SfxNoteOff; snd_EffectOff, ISLE 22ef:0515 */
static void end_effect(adlib_t *a)
{
    write(a, 0xB0 + ADLIB_EFFECT_VOICE, a->voices[ADLIB_EFFECT_VOICE].key & 0x1FU);
}

void adlib_mute(adlib_t *a)
{
    adlib_set_volume(a, 0);

    for (unsigned voice = 0; voice < ADLIB_EFFECT_VOICE; voice++) {
        adlib_note_off(a, voice);
    }

    end_effect(a);
    write(a, 0x40U + operators[ADLIB_EFFECT_VOICE][0], 0x3F); /* the next effect sets both again */
    write(a, 0x40U + operators[ADLIB_EFFECT_VOICE][1], 0x3F);
}

void adlib_begin_effect(adlib_t *a, unsigned instrument)
{
    end_effect(a);
    set_instrument(a, ADLIB_EFFECT_VOICE, instrument);
}

/* snd_AdlibPlayEffectNote, SKATE 1ded:03fc; snd_PlayEffectNote, ISLE 22ef:0463 */
void adlib_play_effect_note(adlib_t *a, unsigned note, unsigned volume)
{
    write_levels(a, ADLIB_EFFECT_VOICE, (int)volume, ADLIB_FULL_VOLUME);
    note_on(a, ADLIB_EFFECT_VOICE, note);
}
