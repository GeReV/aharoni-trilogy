/* adlib.h: the voices of an AdLib card, as the sound units of The Skateboard Kid and Dragon Isles use them: 0 to 7 for the
 * music and 8 for the effects. It says what to write to the card. Under DOS the timer interrupt runs this, on a stack of
 * its own: pass no pointers to locals. */
#ifndef COMMON_ADLIB_H
#define COMMON_ADLIB_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ADLIB_INSTRUMENTS = 152,
    ADLIB_VOICES = 9,
    ADLIB_EFFECT_VOICE = 8,
    ADLIB_FULL_VOLUME = 128
};

/* Registers 20h, 40h, 60h, 80h and E0h of both operators in turn, then C0h of the voice. */
extern const uint8_t adlib_instruments[ADLIB_INSTRUMENTS][11];

typedef struct adlib_voice {
    uint8_t level1, level2; /* the operators' KSL and TL */
    uint8_t connection;
    uint8_t volume; /* 80h full; FFh: set again at the next note */
    uint8_t key; /* what register B0h holds */
} adlib_voice_t;

typedef struct adlib {
    void (*write)(void *context, uint8_t reg, uint8_t value); /* NULL: none */
    void *context;
    adlib_voice_t voices[ADLIB_VOICES];
    int master; /* the music's volume */
} adlib_t;

/* Clears the card and lets it use its other wave forms. */
void adlib_reset(adlib_t *a);

/* Does nothing for the effects' voice, so that a song cannot take it. */
void adlib_set_instrument(adlib_t *a, unsigned voice, unsigned instrument);

/* Of the music. */
void adlib_set_volume(adlib_t *a, int volume);

/* On a voice of the music; others are ignored, here and below. */
void adlib_play_note(adlib_t *a, unsigned voice, unsigned note, unsigned volume);
void adlib_note_off(adlib_t *a, unsigned voice);

/* Ends the music: its volume is 0, and its notes fade as fast as they can. */
void adlib_silence(adlib_t *a);

/* Nothing sounds any longer, but the instruments stay as they are, unlike with adlib_silence. */
void adlib_mute(adlib_t *a);

/* Ends the last effect, and sets the instrument of the next. */
void adlib_begin_effect(adlib_t *a, unsigned instrument);

/* The music's volume has no part in it. */
void adlib_play_effect_note(adlib_t *a, unsigned note, unsigned volume);

#endif
