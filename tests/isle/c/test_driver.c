/* What the music driver writes to the chips, and when. */
#include "isle/game/driver.h"

#include <string.h>

#include "host/headless/host_headless.h"
#include "tests/common/check.h"

enum {
    MOST = 4000,
    NOTE = 57 /* 44h and 26h with the octave */
};

static struct {
    uint32_t tick;
    driver_chip_t chip;
    uint8_t reg;
    uint16_t value;
} writes[MOST];

static int count;
static driver_t driver;
static songs_t songs;

/* An instrument at once, a note after 2 ticks, one for the effects' voice with it, its end after 3 and the track's after
 * 4 more. */
static const uint8_t track[] = {0, 0, 0x20, 0, 0,    2, 0, 0x00, NOTE, 128,  0, 0, 0x28,
                                5, 0, 3,    0, 0x10, 0, 0, 4,    0,    0x30, 0, 0};

static void note_write(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    CHECK(context == &songs && headless_sound_lock_depth() <= 1);

    if (count < MOST) {
        writes[count].tick = tick;
        writes[count].chip = chip;
        writes[count].reg = reg;
        writes[count].value = value;
        count++;
    }
}

static bool wrote(int at, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    return at < count && writes[at].chip == chip && writes[at].reg == reg && writes[at].value == value;
}

/* How often, and when last. */
static int writes_of(driver_chip_t chip, uint8_t reg, uint32_t *tick)
{
    int found = 0;

    for (int i = 0; i < count; i++) {
        if (writes[i].chip == chip && writes[i].reg == reg) {
            found++;
            *tick = writes[i].tick;
        }
    }

    return found;
}

static uint16_t last_value(driver_chip_t chip, uint8_t reg)
{
    uint16_t value = 0xFFFF;

    for (int i = 0; i < count; i++) {
        if (writes[i].chip == chip && writes[i].reg == reg) {
            value = writes[i].value;
        }
    }

    return value;
}

static void start(sound_device_t device)
{
    songs.count = 1;
    songs.tracks[0].events = track;
    songs.tracks[0].event_count = (int)sizeof track / EVENT_BYTES;
    driver_init(&driver, &songs, device, note_write, &songs);
    count = 0;
}

static void run(int ticks)
{
    for (int i = 0; i < ticks; i++) {
        driver_tick(&driver);
    }
}

static void test_song(void)
{
    uint32_t tick = 0;

    start(DEVICE_ADLIB);
    CHECK(!driver_is_playing(&driver) && driver_ticks_per_second(&driver) == 0);
    driver_play_song(&driver, 0, false);
    CHECK(driver_is_playing(&driver) && driver_ticks_per_second(&driver) == 96);
    CHECK(wrote(count - 1, DRIVER_TIMER, 0, 12429));
    count = 0;
    run(1);
    CHECK(count == 11 && wrote(0, DRIVER_OPL2, 0x20, 36));
    run(1);
    CHECK(count == 11);
    run(1);
    CHECK(writes_of(DRIVER_OPL2, 0xB0, &tick) == 1 && tick == 3);
    CHECK(writes_of(DRIVER_OPL2, 0x32, &tick) == 0); /* the effects keep their voice */
    run(3);
    CHECK(writes_of(DRIVER_OPL2, 0xB0, &tick) == 2 && tick == 6 && last_value(DRIVER_OPL2, 0xB0) == 0x16);
}

static void test_end(void)
{
    uint32_t tick = 0;

    start(DEVICE_ADLIB);
    driver_play_song(&driver, 0, false);
    run(9);
    CHECK(driver_is_playing(&driver));
    run(1);
    CHECK(!driver_is_playing(&driver) && driver_ticks_per_second(&driver) == 0);
    driver_play_song(&driver, 0, true);
    count = 0;
    run(19);
    CHECK(driver_is_playing(&driver) && writes_of(DRIVER_OPL2, 0x20, &tick) == 3 && tick == 10 + 19);
    driver_stop_song(&driver);
    CHECK(!driver_is_playing(&driver) && wrote(count - 2, DRIVER_OPL2, 0x95, 15) &&
          wrote(count - 1, DRIVER_TIMER, 0, 0));
    driver_play_song(&driver, 1, true); /* there is none */
    CHECK(!driver_is_playing(&driver));
    driver_play_song(&driver, -1, true);
    CHECK(!driver_is_playing(&driver));
}

static void test_effect_beside_a_song(void)
{
    start(DEVICE_ADLIB);
    driver_play_song(&driver, 0, true);
    run(3);
    count = 0;
    driver_play_effect(&driver, 5, 100);
    CHECK(count == 1 + 11 + 3 || count == 1 + 11 + 4);

    for (int i = 0; i < count; i++) {
        uint8_t reg = writes[i].reg;

        CHECK(writes[i].chip == DRIVER_OPL2);
        CHECK(reg == 0xA8 || reg == 0xB8 || reg == 0xC8 || (reg & 0x1F) == 0x12 || (reg & 0x1F) == 0x15);
    }

    CHECK(driver_is_playing(&driver) && last_value(DRIVER_OPL2, 0xB8) == 0x26 + (1 << 2)); /* note 20 */
    count = 0;
    driver_play_effect(&driver, 11, 100);
    CHECK(count == 0);
}

static void test_sweeps(void)
{
    start(DEVICE_SPEAKER);
    driver_play_effect(&driver, 0, 80);
    CHECK(count == 0 && !driver_is_playing(&driver));
    driver_play_effect(&driver, 0, 81);
    CHECK(count == 3 && wrote(0, DRIVER_SPEAKER_GATE, 0, 0) && wrote(1, DRIVER_SPEAKER_GATE, 0, 3));
    CHECK(wrote(2, DRIVER_TIMER, 0, 7955) && driver_ticks_per_second(&driver) == 150);
    count = 0;
    run(11);

    for (int i = 0; i < 6; i++) {
        CHECK(wrote(i, DRIVER_SPEAKER_DIVISOR, 0, (uint16_t)(4160 + 160 * i)) && writes[i].tick == 1 + 2 * (uint32_t)i);
    }

    CHECK(count == 8 && wrote(6, DRIVER_SPEAKER_GATE, 0, 2) && wrote(7, DRIVER_TIMER, 0, 0));
    CHECK(!driver_is_playing(&driver));
    count = 0;
    driver_play_effect(&driver, 1, 100);
    run(3);
    CHECK(wrote(3, DRIVER_SPEAKER_DIVISOR, 0, 4010) &&
          wrote(4, DRIVER_SPEAKER_DIVISOR, 0, 4016)); /* its change changes */
}

static void test_tune(void)
{
    start(DEVICE_SPEAKER);
    driver_play_tune(&driver, 1);
    CHECK(count == 1 && wrote(0, DRIVER_TIMER, 0, 3977) && driver_ticks_per_second(&driver) == 300);
    count = 0;
    run(399); /* what the start-up left to count */
    CHECK(count == 0);
    run(1);
    CHECK(count == 2 && wrote(0, DRIVER_SPEAKER_DIVISOR, 0, 3618) && wrote(1, DRIVER_SPEAKER_GATE, 0, 3));

    int vibrato = 1, step = 5;

    for (int i = 0; i < 12 * 3; i++) {
        count = 0;
        run(2);
        CHECK(count == 2 && wrote(0, DRIVER_SPEAKER_PITCH, 0, (uint16_t)(3618 + vibrato)));
        vibrato += step;

        if (vibrato > 40 || vibrato < -20) {
            step = -step;
        }
    }

    count = 0;
    run(2);
    CHECK(count == 1 && wrote(0, DRIVER_SPEAKER_GATE, 0, 2)); /* a rest */
    run(72);
    CHECK(count == 1);
    count = 0;
    driver_stop_tune(&driver);
    CHECK(count == 1 && wrote(0, DRIVER_SPEAKER_GATE, 0, 2) && !driver_is_playing(&driver));
}

/* How many ticks a tune lasts, or limit. */
static int length(int tune, int limit)
{
    int ticks = 0;

    start(DEVICE_SPEAKER);
    driver_play_effect(&driver, 0, 100); /* leaves a short wait */
    run(20);
    driver_play_tune(&driver, tune);

    while (driver_is_playing(&driver) && ticks < limit) {
        run(1);
        ticks++;
    }

    return ticks;
}

static void test_tunes_end(void)
{
    int second = length(2, 1000000), third = length(3, 1000000);

    CHECK(second > 8 * 1420 && second < 8 * 1440); /* 25 notes of 715 calls */
    CHECK(third > 8 * 1960 && third < 8 * 1990); /* 29 notes of 989 calls */
    CHECK(length(1, 300 * 82 * 9) == 300 * 82 * 9);
    CHECK(length(0, 10) == 0 && length(4, 10) == 0);
}

static void test_other_device(void)
{
    start(DEVICE_ADLIB);
    driver_play_tune(&driver, 1);
    driver_stop_tune(&driver);
    CHECK(count == 0 && !driver_is_playing(&driver));
    start(DEVICE_SPEAKER);
    driver_play_song(&driver, 0, true);
    driver_stop_song(&driver);
    CHECK(count == 0 && !driver_is_playing(&driver));
}

static void test_switch(void)
{
    start(DEVICE_ADLIB);
    driver_play_song(&driver, 0, false);
    run(4);
    driver_play_effect(&driver, 5, 100);
    count = 0;
    driver_use_device(&driver, DEVICE_SPEAKER);
    CHECK(last_value(DRIVER_OPL2, 0xB0) == 0x16 && last_value(DRIVER_OPL2, 0xB8) == 0x0A); /* keys off */
    CHECK(!driver_is_playing(&driver));
    run(50);
    driver_play_tune(&driver, 1);
    run(2);
    count = 0;
    driver_use_device(&driver, DEVICE_ADLIB);
    CHECK(wrote(0, DRIVER_SPEAKER_GATE, 0, 2) && !driver_is_playing(&driver));
    CHECK(driver_resume_song(&driver) && driver_is_playing(&driver) && driver_ticks_per_second(&driver) == 96);
    count = 0;
    run(1);
    CHECK(count == 0);
    run(1);
    CHECK(count == 1 && wrote(0, DRIVER_OPL2, 0xB0, 0x16)); /* where it was */
    run(4);
    CHECK(!driver_is_playing(&driver));
    driver_use_device(&driver, DEVICE_SPEAKER);
    driver_use_device(&driver, DEVICE_ADLIB);
    CHECK(!driver_resume_song(&driver) && !driver_is_playing(&driver)); /* it had ended */
    count = 0;
    driver_use_device(&driver, DEVICE_ADLIB);
    CHECK(count == 0);
}

static void test_switch_from_the_speaker(void)
{
    start(DEVICE_SPEAKER);
    driver_use_device(&driver, DEVICE_ADLIB);
    CHECK(last_value(DRIVER_OPL2, 1) == 0x20); /* the card was never made ready */
    CHECK(!driver_resume_song(&driver));
    driver_play_song(&driver, 0, false);
    CHECK(driver_is_playing(&driver));
}

static void test_close(void)
{
    start(DEVICE_ADLIB);
    driver_play_song(&driver, 0, true);
    run(4);
    driver_close(&driver);
    CHECK(last_value(DRIVER_OPL2, 0xB0) == 0 && !driver_is_playing(&driver));
    start(DEVICE_SPEAKER);
    driver_play_tune(&driver, 1);
    run(1000);
    driver_close(&driver);
    CHECK(last_value(DRIVER_SPEAKER_GATE, 0) == 2 && !driver_is_playing(&driver));
}

int main(void)
{
    test_song();
    test_end();
    test_effect_beside_a_song();
    test_sweeps();
    test_tune();
    test_tunes_end();
    test_other_device();
    test_switch();
    test_switch_from_the_speaker();
    test_close();
    CHECK(headless_sound_lock_depth() == 0);
    return check_result();
}
