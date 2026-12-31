#include "host/chips.h"

#include <stdlib.h>

#include "host/speaker.h"
#include "third_party/emu8950/emu8950.h"

enum {
    OPL2_CLOCK = 3579545, /* Hz */
    OPL2_TYPE = 2,        /* the emulator's number for the YM3812 */
    OPL2_VOLUME = 3,      /* the emulator leaves room for more than any of the songs uses */
    MAX_PENDING = 4096,
    GATE_BITS = 3,
    MAX_SAMPLE = 32767
};

typedef struct opl2_write {
    uint8_t reg, value;
} opl2_write_t;

/* The timer's channel that drives the speaker. Times are in units of 1 / (clocks a second * samples a second). */
typedef struct tone {
    uint16_t divisor; /* 0: none yet */
    bool on;
    bool high;
    int64_t half_left;
} tone_t;

struct chips {
    unsigned rate; /* samples a second */
    OPL *opl2;
    opl2_write_t pending[MAX_PENDING];
    int first, count;
    tone_t tone;
    unsigned tick_rate;
    unsigned tick_owed; /* 1 / rate of a tick */
};

chips_t *chips_new(unsigned sample_rate)
{
    chips_t *c = calloc(1, sizeof *c);

    if (c == NULL) {
        return NULL;
    }

    c->rate = sample_rate;
    c->opl2 = OPL_new(OPL2_CLOCK, sample_rate);

    if (c->opl2 == NULL) {
        free(c);
        return NULL;
    }

    OPL_setChipType(c->opl2, OPL2_TYPE);
    OPL_reset(c->opl2);
    return c;
}

void chips_free(chips_t *c)
{
    if (c != NULL) {
        OPL_delete(c->opl2);
        free(c);
    }
}

/* ---- the OPL2 ---- */

static void apply_oldest(chips_t *c)
{
    const opl2_write_t *w = &c->pending[c->first];

    OPL_writeReg(c->opl2, w->reg, w->value);
    c->first = (c->first + 1) % MAX_PENDING;
    c->count--;
}

static void write_opl2(chips_t *c, uint8_t reg, uint8_t value)
{
    if (c->count == MAX_PENDING) {
        apply_oldest(c);
    }

    opl2_write_t *w = &c->pending[(c->first + c->count) % MAX_PENDING];

    w->reg = reg;
    w->value = value;
    c->count++;
}

static int next_opl2_sample(chips_t *c)
{
    if (c->count > 0) {
        apply_oldest(c);
    }

    return OPL_calc(c->opl2) * OPL2_VOLUME;
}

/* ---- the speaker ---- */

static void start_half(tone_t *t, bool high, unsigned rate)
{
    int clocks = (t->divisor + (high ? 1 : 0)) / 2;

    t->high = high;
    t->half_left = (int64_t)(clocks > 0 ? clocks : 1) * rate;
}

/* The average over the sample's time, which keeps the wave from whistling. */
static int next_speaker_sample(chips_t *c)
{
    tone_t *t = &c->tone;
    int64_t left = HOST_SOUND_CLOCKS;
    int64_t sum = 0;

    if (!t->on || t->divisor == 0) {
        return 0;
    }

    while (left > 0) {
        int64_t part = left < t->half_left ? left : t->half_left;

        sum += t->high ? part : -part;
        left -= part;
        t->half_left -= part;

        if (t->half_left == 0) {
            start_half(t, !t->high, c->rate);
        }
    }

    return (int)(sum * SPEAKER_VOLUME / HOST_SOUND_CLOCKS);
}

/* ---- both ---- */

void chips_write(chips_t *c, host_chip_t chip, uint8_t reg, uint16_t value)
{
    tone_t *t = &c->tone;

    switch (chip) {
    case HOST_CHIP_OPL2:
        write_opl2(c, reg, (uint8_t)value);
        break;
    case HOST_CHIP_SPEAKER_DIVISOR:
        t->divisor = value;
        start_half(t, true, c->rate);
        break;
    case HOST_CHIP_SPEAKER_PITCH:
        t->divisor = value;
        break;
    case HOST_CHIP_SPEAKER_GATE: {
        bool on = (value & GATE_BITS) == GATE_BITS;

        if (on && !t->on) {
            start_half(t, true, c->rate);
        }

        t->on = on;
        break;
    }
    }
}

/* One sample's time passes for the driver. */
static void run_driver(chips_t *c, const host_sound_driver_t *driver)
{
    unsigned rate = driver->rate(driver->context);

    if (rate != c->tick_rate) {
        c->tick_rate = rate;
        c->tick_owed = 0;
    }

    c->tick_owed += rate;

    while (c->tick_rate > 0 && c->tick_owed >= c->rate) {
        c->tick_owed -= c->rate;
        driver->tick(driver->context);
        rate = driver->rate(driver->context);

        if (rate != c->tick_rate) {
            c->tick_rate = rate;
            c->tick_owed = 0;
        }
    }
}

void chips_render(chips_t *c, const host_sound_driver_t *driver, int16_t *samples, int count)
{
    for (int i = 0; i < count; i++) {
        if (driver != NULL) {
            run_driver(c, driver);
        }

        int sample = next_opl2_sample(c) + next_speaker_sample(c);

        if (sample > MAX_SAMPLE) {
            sample = MAX_SAMPLE;
        } else if (sample < -MAX_SAMPLE) {
            sample = -MAX_SAMPLE;
        }

        samples[i] = (int16_t)sample;
    }
}
