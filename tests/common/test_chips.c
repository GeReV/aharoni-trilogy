/* The AdLib card and the speaker in software, and a driver's ticks between the samples. */
#include "host/chips.h"

#include <stdlib.h>
#include <string.h>

#include "tests/common/check.h"

enum {
    RATE = 48000,
    KEY_ON_A4 = 0x32, /* with 44h in A0h: 440 Hz */
    KEY_OFF_A4 = 0x12,
    KEY_ON_LOW = 0x22, /* so low that the channels, which begin one after the other, add up */
    BOTH_BITS = 3
};

static int16_t samples[RATE];
static chips_t *chips;

static void start(void)
{
    chips_free(chips);
    chips = chips_new(RATE);
}

static void opl(uint8_t reg, uint8_t value)
{
    chips_write(chips, HOST_CHIP_OPL2, reg, value);
}

static int loudest(int from, int to)
{
    int most = 0;

    for (int i = from; i < to; i++) {
        most = abs(samples[i]) > most ? abs(samples[i]) : most;
    }

    return most;
}

static int rising_crossings(int count)
{
    int crossings = 0;

    for (int i = 1; i < count; i++) {
        crossings += samples[i - 1] <= 0 && samples[i] > 0;
    }

    return crossings;
}

/* A sine: the first operator is silent, the second at full volume. */
static void sine_instrument(int channel, uint8_t attack_decay, uint8_t sustain_release)
{
    static const uint8_t operators[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};
    uint8_t first = operators[channel];
    uint8_t second = (uint8_t)(first + 3);

    opl(0x01, 0x20);
    opl((uint8_t)(0x20 + first), 0x21);
    opl((uint8_t)(0x20 + second), 0x21);
    opl((uint8_t)(0x40 + first), 0x3F);
    opl((uint8_t)(0x40 + second), 0x00);
    opl((uint8_t)(0x60 + second), attack_decay);
    opl((uint8_t)(0x80 + second), sustain_release);
    opl((uint8_t)(0xA0 + channel), 0x44);
}

static void test_silent_at_first(void)
{
    start();
    chips_render(chips, NULL, samples, 4800);
    CHECK(loudest(0, 4800) == 0);
}

static void test_opl_note(void)
{
    start();
    sine_instrument(0, 0xF0, 0x0F);
    opl(0xB0, KEY_ON_A4);
    chips_render(chips, NULL, samples, RATE);
    int periods = rising_crossings(RATE);
    CHECK(periods >= 435 && periods <= 445);
    CHECK(loudest(RATE / 2, RATE) > 1000);
    opl(0xB0, KEY_OFF_A4);
    chips_render(chips, NULL, samples, RATE / 5);
    CHECK(loudest(RATE / 10, RATE / 5) <= 2);
}

/* Off and on in one go: the note begins again, as loud as the first time. */
static void test_note_again_at_once(void)
{
    start();
    sine_instrument(0, 0xF6, 0xF6);
    /* Without the bit that holds the level the note dies away. */
    opl(0x23, 0x01);
    opl(0xB0, KEY_ON_A4);
    chips_render(chips, NULL, samples, RATE);
    int first = loudest(0, RATE / 50);
    int late = loudest(RATE - RATE / 50, RATE);
    CHECK(first > 1000 && late < first / 4);
    opl(0xB0, KEY_OFF_A4);
    opl(0xB0, KEY_ON_A4);
    chips_render(chips, NULL, samples, RATE / 50);
    CHECK(loudest(0, RATE / 50) > first * 3 / 4);
}

/* The key goes on with the last of so many writes: too soon if any was dropped or overtaken. */
static void test_many_writes(void)
{
    start();
    sine_instrument(0, 0xF0, 0x0F);

    for (int i = 0; i < 2000; i++) {
        opl(0xA1, (uint8_t)i);
    }

    opl(0xB0, KEY_ON_A4);
    chips_render(chips, NULL, samples, 2400);
    CHECK(loudest(0, 2000) == 0 && loudest(2000, 2400) > 1000);

    start();
    sine_instrument(0, 0xF0, 0x0F);

    for (int i = 0; i < 10000; i++) {
        opl(0xA1, (uint8_t)i);
    }

    opl(0xB0, KEY_ON_A4);
    chips_render(chips, NULL, samples, RATE / 2);
    CHECK(loudest(0, 3000) == 0 && loudest(5000, RATE / 2) > 1000);
    int periods = rising_crossings(RATE / 2);
    CHECK(periods > 175 && periods < 190);
}

static void test_speaker(void)
{
    start();
    chips_write(chips, HOST_CHIP_SPEAKER_DIVISOR, 0, 1193);
    chips_render(chips, NULL, samples, 1000);
    CHECK(loudest(0, 1000) == 0);
    chips_write(chips, HOST_CHIP_SPEAKER_GATE, 0, BOTH_BITS);
    chips_render(chips, NULL, samples, RATE);
    int periods = rising_crossings(RATE);
    int high = 0;

    for (int i = 0; i < RATE; i++) {
        high += samples[i] > 0;
    }

    CHECK(periods >= 995 && periods <= 1005);
    CHECK(high > RATE * 48 / 100 && high < RATE * 52 / 100);

    for (int gate = 0; gate < BOTH_BITS; gate++) {
        chips_write(chips, HOST_CHIP_SPEAKER_GATE, 0, (uint16_t)gate);
        chips_render(chips, NULL, samples, 1000);
        CHECK(loudest(0, 1000) == 0);
    }
}

/* Written again every 10 samples, a wave of 48 never gets to its low half. */
static void test_divisor_starts_the_wave_anew(void)
{
    start();
    chips_write(chips, HOST_CHIP_SPEAKER_GATE, 0, BOTH_BITS);

    for (int i = 0; i < 20; i++) {
        chips_write(chips, HOST_CHIP_SPEAKER_DIVISOR, 0, 1193);
        chips_render(chips, NULL, samples + (size_t)i * 10, 10);
    }

    for (int i = 0; i < 200; i++) {
        CHECK(samples[i] > 0);
    }
}

/* A new pitch waits for the wave's next half, so the same one again changes nothing. */
static void test_pitch_lets_the_wave_go_on(void)
{
    static int16_t plain[RATE];

    for (int pass = 0; pass < 2; pass++) {
        start();
        chips_write(chips, HOST_CHIP_SPEAKER_DIVISOR, 0, 1193);
        chips_write(chips, HOST_CHIP_SPEAKER_GATE, 0, BOTH_BITS);

        for (int i = 0; i < RATE / 320; i++) {
            chips_render(chips, NULL, samples + (size_t)i * 320, 320);

            if (pass == 1) {
                chips_write(chips, HOST_CHIP_SPEAKER_PITCH, 0, 1193);
            }
        }

        if (pass == 0) {
            memcpy(plain, samples, sizeof plain);
        }
    }

    CHECK(memcmp(plain, samples, sizeof plain) == 0);
    chips_write(chips, HOST_CHIP_SPEAKER_PITCH, 0, 2386);
    chips_render(chips, NULL, samples, RATE);
    int periods = rising_crossings(RATE);

    CHECK(periods >= 498 && periods <= 503);
}

typedef struct counter {
    unsigned rate, next_rate;
    int ticks;
} counter_t;

static unsigned rate_of(void *context)
{
    const counter_t *c = context;
    return c->rate;
}

static void count_tick(void *context)
{
    counter_t *c = context;
    c->ticks++;
    c->rate = c->next_rate;
}

static int ticks_in_a_second(unsigned rate, unsigned next_rate, int chunk)
{
    counter_t counter = {0, 0, 0};
    host_sound_driver_t driver = {rate_of, count_tick, NULL};

    counter.rate = rate;
    counter.next_rate = next_rate;
    driver.context = &counter;
    start();

    for (int done = 0; done < RATE; done += chunk) {
        chips_render(chips, &driver, samples, chunk);
    }

    return counter.ticks;
}

static void test_ticks(void)
{
    static const int chunks[] = {1, 7, 512};

    for (int i = 0; i < 3; i++) {
        int even = ticks_in_a_second(96, 96, chunks[i]);
        int faster = ticks_in_a_second(96, 150, chunks[i]);
        CHECK(even >= 95 && even <= 97);
        CHECK(faster >= 148 && faster <= 151);
        CHECK(ticks_in_a_second(0, 96, chunks[i]) == 0);
        CHECK(ticks_in_a_second(96, 0, chunks[i]) == 1);
    }
}

static void test_does_not_wrap(void)
{
    start();

    for (int channel = 0; channel < 9; channel++) {
        sine_instrument(channel, 0xF0, 0x0F);
        opl((uint8_t)(0xB0 + channel), KEY_ON_LOW);
    }

    chips_write(chips, HOST_CHIP_SPEAKER_DIVISOR, 0, 1193);
    chips_write(chips, HOST_CHIP_SPEAKER_GATE, 0, BOTH_BITS);
    chips_render(chips, NULL, samples, RATE);
    CHECK(loudest(0, RATE) > 15000);

    for (int i = 1; i < RATE; i++) {
        CHECK(!(abs(samples[i - 1]) > 20000 && abs(samples[i]) > 20000 && (samples[i - 1] > 0) != (samples[i] > 0)));
    }
}

int main(void)
{
    test_silent_at_first();
    test_opl_note();
    test_note_again_at_once();
    test_many_writes();
    test_speaker();
    test_divisor_starts_the_wave_anew();
    test_pitch_lets_the_wave_go_on();
    test_ticks();
    test_does_not_wrap();
    chips_free(chips);
    return check_result();
}
