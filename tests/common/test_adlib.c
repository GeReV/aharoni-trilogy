/* What the AdLib's voices write to the card. */
#include "common/adlib.h"

#include <string.h>

#include "tests/common/check.h"

enum {
    MOST = 400,
    NOTE = 57 /* the tenth of the fifth octave */
};

static struct {
    uint8_t reg, value;
} writes[MOST];

static int count;
static adlib_t card;

static void note_write(void *context, uint8_t reg, uint8_t value)
{
    CHECK(context == &count);

    if (count < MOST) {
        writes[count].reg = reg;
        writes[count].value = value;
    }

    count++;
}

static void start(void)
{
    memset(&card, 0, sizeof card);
    card.write = note_write;
    card.context = &count;
    adlib_reset(&card);
}

static bool wrote(int at, uint8_t reg, uint8_t value)
{
    return at < count && writes[at].reg == reg && writes[at].value == value;
}

static void test_reset(void)
{
    count = 0;
    start();
    CHECK(count == 247 && card.master == ADLIB_FULL_VOLUME);

    for (int i = 0; i < 245; i++) {
        CHECK(wrote(i, (uint8_t)(i + 1), 0));
    }

    CHECK(wrote(245, 4, 6) && wrote(246, 1, 0x20));
}

static void test_instrument(void)
{
    static const uint8_t expected[][2] = {{0x20, 0x24}, {0x23, 0x31}, {0x40, 0x4F}, {0x43, 0},
                                          {0x60, 0xF2}, {0x63, 0x52}, {0x80, 0x0B}, {0x83, 0x0B},
                                          {0xE0, 0},    {0xE3, 0},    {0xC0, 0x0E}};

    start();
    count = 0;
    adlib_set_instrument(&card, 0, 0);
    CHECK(count == 11);

    for (int i = 0; i < 11; i++) {
        CHECK(wrote(i, expected[i][0], expected[i][1]));
    }
}

static void test_note(void)
{
    start();
    adlib_set_instrument(&card, 0, 0);
    count = 0;
    adlib_play_note(&card, 0, NOTE, 128);
    CHECK(count == 3 && wrote(0, 0x43, 0)); /* full; the first operator is not heard by itself */
    CHECK(wrote(1, 0xA0, 0x44) && wrote(2, 0xB0, 0x26 + (4 << 2)));
    adlib_play_note(&card, 0, NOTE, 128);
    CHECK(count == 5); /* the level is known */
    adlib_play_note(&card, 0, NOTE, 64);
    CHECK(count == 8 && wrote(5, 0x43, 63 - 31));
    adlib_note_off(&card, 0);
    CHECK(count == 9 && wrote(8, 0xB0, 0x16));
    adlib_set_volume(&card, 64);
    CHECK(card.master == 64 && wrote(9, 0x43, 63 - 15));
}

static void test_effect(void)
{
    start();
    adlib_set_volume(&card, 0); /* the music's has no part in it */
    count = 0;
    adlib_begin_effect(&card, 0);
    adlib_play_effect_note(&card, NOTE, 128);
    CHECK(count == 15 && wrote(0, 0xB8, 0) && wrote(1, 0x32, 0x24) && wrote(11, 0xC8, 0x0E));
    CHECK(wrote(12, 0x55, 0) && wrote(13, 0xA8, 0x44) && wrote(14, 0xB8, 0x36));
    adlib_begin_effect(&card, 0);
    CHECK(wrote(15, 0xB8, 0x16)); /* the last one ends */
}

static void test_silence(void)
{
    start();
    adlib_set_instrument(&card, 0, 0);
    adlib_play_note(&card, 0, NOTE, 128);
    count = 0;
    adlib_silence(&card);
    CHECK(card.master == 0 && count == 8 + 8 + 22 && wrote(0, 0x43, 63) && wrote(8, 0xB0, 0x16));
    CHECK(wrote(16, 0x80, 15) && wrote(37, 0x95, 15));
}

static void test_mute(void)
{
    start();
    adlib_begin_effect(&card, 0);
    adlib_play_effect_note(&card, NOTE, 128);
    count = 0;
    adlib_mute(&card);
    CHECK(count == 8 + 8 + 3 && wrote(16, 0xB8, 0x16) && wrote(17, 0x52, 0x3F) && wrote(18, 0x55, 0x3F));
}

static void test_out_of_range(void)
{
    start();
    count = 0;
    adlib_set_instrument(&card, 8, 0); /* a song cannot take the effects' voice */
    adlib_set_instrument(&card, 9, 0);
    adlib_set_instrument(&card, 0, ADLIB_INSTRUMENTS);
    adlib_begin_effect(&card, ADLIB_INSTRUMENTS);
    adlib_play_note(&card, 8, NOTE, 128);
    adlib_play_note(&card, 15, NOTE, 128);
    adlib_note_off(&card, 8);
    adlib_note_off(&card, 15);
    CHECK(count == 1 && wrote(0, 0xB8, 0));
    card.write = NULL;
    adlib_reset(&card);
}

int main(void)
{
    test_reset();
    test_instrument();
    test_note();
    test_effect();
    test_silence();
    test_mute();
    test_out_of_range();
    return check_result();
}
