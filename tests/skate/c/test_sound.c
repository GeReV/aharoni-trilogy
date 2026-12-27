/* test_sound: the sound driver's writes to the chips, with a hand-made song bank. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "skate/game/songs.h"
#include "skate/game/sound.h"
#include "tests/common/check.h"

enum {
    MAX_WRITES = 4000,
    BANK_AT = 100
};

typedef struct logged {
    uint32_t tick;
    chip_write_t write;
} logged_t;

static logged_t writes[MAX_WRITES];
static int write_count;
static uint8_t bank[SONG_BANK_SIZE];
static uint8_t speaker[SPEAKER_MUSIC_SIZE];
static songs_t songs = {bank, speaker};
static sound_t s;

static void log_write(void *context, uint32_t tick, chip_write_t write)
{
    (void)context;
    if (write_count < MAX_WRITES) {
        writes[write_count].tick = tick;
        writes[write_count].write = write;
    }
    write_count++;
}

/* One song of the given 5-byte events in bank slot 0. */
static void make_bank(const uint8_t *events, int count)
{
    memset(bank, 0, sizeof bank);
    bank[BANK_AT] = 1;
    bank[BANK_AT + 1] = (uint8_t)(count * 5);
    bank[BANK_AT + 2] = 0;
    memcpy(&bank[BANK_AT + 3], events, (size_t)count * 5);
}

static void start(sound_mode_t mode)
{
    write_count = 0;
    sound_init(&s, &songs, mode, log_write, NULL);
    s.on = true;
    sound_start(&s);
}

static void ticks(int n)
{
    for (int i = 0; i < n; i++) {
        sound_tick(&s);
    }
}

static bool wrote(int index, uint32_t tick, int chip, int reg, int value)
{
    const logged_t *w = &writes[index];
    bool ok = w->tick == tick && w->write.chip == chip && w->write.reg == reg && w->write.value == value;
    if (!ok) {
        fprintf(stderr, "write %d: tick %u chip %d reg %#x value %#x\n", index, (unsigned)w->tick, w->write.chip,
                w->write.reg, w->write.value);
    }
    return ok;
}

static void test_reset(void)
{
    start(SOUND_ADLIB);
    CHECK(write_count == 0xF5 + 2);
    CHECK(wrote(0, 0, CHIP_OPL2, 1, 0) && wrote(0xF4, 0, CHIP_OPL2, 0xF5, 0));
    CHECK(wrote(0xF5, 0, CHIP_OPL2, 4, 6) && wrote(0xF6, 0, CHIP_OPL2, 1, 0x20));
    CHECK(s.master_volume == 0x80 && sound_ticks_per_second(&s) == 0);
}

static void test_song(void)
{
    static const uint8_t events[] = {
        0, 0, 0x21, 3,  0,       /* instrument 3 on channel 1 */
        5, 0, 0x01, 24, 0x80,   /* five ticks on: note 24 */
        7, 0, 0x11, 0,  0,       /* note off */
        9, 0, 0x30, 0,  0,       /* the end */
    };
    make_bank(events, 4);
    start(SOUND_ADLIB);
    sound_load_bank(&s, 0, BANK_AT);
    sound_play_song(&s, 0, 0, false);
    CHECK(sound_ticks_per_second(&s) == 96 && s.song_ticks == 0 && s.master_volume == 0x80);
    int first = write_count;
    ticks(1);
    static const uint8_t instrument[][2] = {{0x21, 49}, {0x24, 22}, {0x41, 135}, {0x44, 128}, {0x61, 161}, {0x64, 125},
                                            {0x81, 17}, {0x84, 67}, {0xE1, 0},   {0xE4, 0},   {0xC1, 8}};
    CHECK(write_count == first + 11);
    for (int i = 0; i < 11; i++) {
        CHECK(wrote(first + i, 1, CHIP_OPL2, instrument[i][0], instrument[i][1]));
    }
    CHECK(s.song_ticks == 5 && s.channels[1].volume == 0xFF);
    ticks(4);
    CHECK(write_count == first + 11);
    ticks(1); /* tick 6: the note, its volume first */
    CHECK(write_count == first + 14);
    CHECK(wrote(first + 11, 6, CHIP_OPL2, 0x44, 128));
    CHECK(wrote(first + 12, 6, CHIP_OPL2, 0xA1, 0xB2) && wrote(first + 13, 6, CHIP_OPL2, 0xB1, 0x2A));
    CHECK(s.song_ticks == 12);
    ticks(7);
    CHECK(write_count == first + 15 && wrote(first + 14, 13, CHIP_OPL2, 0xB1, 0x0A) && s.song_ticks == 21);
    ticks(9);
    CHECK(s.tick_enabled == 0 && sound_ticks_per_second(&s) == 0 && s.song_ticks == 21);
    ticks(100);
    CHECK(write_count == first + 15);
}

static void test_loop_and_fade(void)
{
    static const uint8_t events[] = {
        1, 0, 0x02, 30, 0x80, 1, 0, 0x30, 0, 0,
    };
    make_bank(events, 2);
    start(SOUND_ADLIB);
    sound_load_bank(&s, 1, BANK_AT);
    sound_play_song(&s, 1, 0, true);
    ticks(10);
    CHECK(s.tick_enabled == 1 && s.song_ticks == 5); /* going back to the start adds nothing to the clock */
    sound_fade_out(&s);
    for (int i = 1; i <= 39; i++) {
        ticks(1);
        CHECK(s.master_volume == 128 - 2 * i);
    }
    CHECK(s.tick_enabled == 1);
    ticks(1);
    CHECK(s.master_volume == 0 && s.tick_enabled == 0 && !s.fading);
}

/* Channel 8 is the effects'; a song may not change its instrument. */
static void test_song_leaves_channel_8(void)
{
    static const uint8_t events[] = {
        0, 0, 0x28, 3, 0, 1, 0, 0x30, 0, 0,
    };
    make_bank(events, 2);
    start(SOUND_ADLIB);
    sound_load_bank(&s, 0, BANK_AT);
    sound_play_song(&s, 0, 0, false);
    int first = write_count;
    ticks(1);
    CHECK(write_count == first);
}

static void test_effects(void)
{
    start(SOUND_ADLIB);
    int first = write_count;
    uint32_t seed = 5;
    sound_play_effect(&s, &seed, SND_FIRE);
    CHECK(seed == 5);
    CHECK(write_count > first);
    for (int i = first; i < write_count && i < MAX_WRITES; i++) {
        int reg = writes[i].write.reg;
        bool channel8 = reg == 0xB8 || reg == 0xA8 || reg == 0xC8 || reg == 0x32 || reg == 0x35 ||
                        (reg & 0x1F) == 0x12 || (reg & 0x1F) == 0x15;
        CHECK(channel8);
    }
    sound_play_effect(&s, &seed, SND_FLYER);
    CHECK(seed != 5);
    sound_set_on(&s, false);
    seed = 5;
    first = write_count;
    sound_play_effect(&s, &seed, SND_FLYER);
    CHECK(seed == 5 && write_count == first);

    start(SOUND_SPEAKER);
    seed = 5;
    sound_play_effect(&s, &seed, SND_FLYER);
    CHECK(seed == 5);
}

static void test_speaker_sweep(void)
{
    start(SOUND_SPEAKER);
    CHECK(write_count == 0);
    uint32_t seed = 1;
    sound_play_effect(&s, &seed, SND_FIRE);
    CHECK(write_count == 2 && wrote(0, 0, CHIP_SPEAKER_GATE, 0, 0) && wrote(1, 0, CHIP_SPEAKER_GATE, 0, 3));
    CHECK(sound_ticks_per_second(&s) == 150);
    ticks(1);
    CHECK(wrote(2, 1, CHIP_SPEAKER_DIVISOR, 0, 0x5DC + 50));
    ticks(2);
    CHECK(wrote(3, 3, CHIP_SPEAKER_DIVISOR, 0, 0x5DC + 150));
    ticks(35); /* the 20th step is at tick 39 */
    CHECK(sound_ticks_per_second(&s) == 150);
    ticks(1);
    CHECK(sound_ticks_per_second(&s) == 0 && s.song_ticks == 20);
}

static void test_speaker_music(void)
{
    memset(speaker, 0, sizeof speaker);
    static const uint16_t notes[][2] = {{0, 1000}, {3, 2000}, {12, 0}, {0, 3000}};
    for (size_t i = 0; i < 4; i++) {
        speaker[i * 4] = (uint8_t)notes[i][0];
        speaker[i * 4 + 1] = (uint8_t)(notes[i][0] >> 8);
        speaker[i * 4 + 2] = (uint8_t)notes[i][1];
        speaker[i * 4 + 3] = (uint8_t)(notes[i][1] >> 8);
    }
    start(SOUND_SPEAKER);
    sound_start_speaker_music(&s, 0);
    CHECK(sound_ticks_per_second(&s) == 140);
    ticks(1); /* note 0, then 3 ticks to note 1 */
    CHECK(write_count == 2 && wrote(0, 1, CHIP_SPEAKER_DIVISOR, 0, 1000) && wrote(1, 1, CHIP_SPEAKER_GATE, 0, 3));
    CHECK(s.song_ticks == 7 * 3 / 12);
    ticks(3); /* note 1, then 12 */
    CHECK(wrote(2, 4, CHIP_SPEAKER_DIVISOR, 0, 2000) && s.song_ticks == 1 + 7);
    ticks(12); /* note 2 is silence, and the tune starts again at once */
    CHECK(wrote(4, 16, CHIP_SPEAKER_GATE, 0, 2) && wrote(5, 16, CHIP_SPEAKER_DIVISOR, 0, 1000));
    sound_stop_speaker_music(&s);
    CHECK(sound_ticks_per_second(&s) == 0);
}

static void write_bytes(const char *path, size_t size)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    for (size_t i = 0; f != NULL && i < size; i++) {
        fputc(0, f);
    }
    if (f != NULL) {
        fclose(f);
    }
}

static void test_loading(const char *folder)
{
    char path[512], error[512];
    songs_t loaded;
    snprintf(path, sizeof path, "%s/speaker.mus", folder);
    write_bytes(path, SPEAKER_MUSIC_SIZE);
    snprintf(path, sizeof path, "%s/song.mbk", folder);
    remove(path);
    CHECK(!songs_load(&loaded, folder, error, sizeof error));
    CHECK_STR_CONTAINS(error, "song.mbk");
    write_bytes(path, SONG_BANK_SIZE - 1);
    CHECK(!songs_load(&loaded, folder, error, sizeof error));
    CHECK_STR_CONTAINS(error, "song.mbk");
    write_bytes(path, SONG_BANK_SIZE);
    CHECK(songs_load(&loaded, folder, error, sizeof error));
    songs_free(&loaded);
}

/* The writes since the given one that reach this register; the last one's value goes to value. */
static int writes_to(int since, int chip, int reg, int *value)
{
    int found = 0;

    for (int i = since; i < write_count && i < MAX_WRITES; i++) {
        if (writes[i].write.chip == chip && writes[i].write.reg == reg) {
            *value = writes[i].write.value;
            found++;
        }
    }

    return found;
}

/* A song of one note every ten ticks on channel 1, and the ticks to its second note done. */
static void start_long_song(sound_mode_t mode)
{
    static const uint8_t events[] = {
        0, 0, 0x21, 3, 0, 5, 0, 0x01, 24, 0x80, 10, 0, 0x01, 26, 0x80, 10, 0, 0x01, 28, 0x80, 10, 0, 0x30, 0, 0,
    };

    make_bank(events, 5);
    start(mode);
    sound_load_bank(&s, 0, BANK_AT);
    sound_play_song(&s, 0, 0, true);
    ticks(16);
}

static void test_switch_keeps_the_songs_place(void)
{
    uint32_t seed = 1;
    int value = -1;

    start_long_song(SOUND_ADLIB);
    uint16_t song_ticks = s.song_ticks;
    int since = write_count;
    sound_switch_card(&s);
    CHECK(s.mode == SOUND_SPEAKER && sound_ticks_per_second(&s) == 0);
    CHECK(writes_to(since, CHIP_OPL2, 0xB1, &value) == 1 && (value & 0x20) == 0); /* the note ends */
    CHECK(writes_to(since, CHIP_OPL2, 0x44, &value) > 0 && (value & 0x3F) == 0x3F); /* and does not ring on */
    CHECK(writes_to(since, CHIP_OPL2, 0x55, &value) > 0 && (value & 0x3F) == 0x3F); /* nor does an effect */

    since = write_count;
    sound_play_effect(&s, &seed, SND_FIRE);
    CHECK(sound_ticks_per_second(&s) == 150);
    ticks(5);
    CHECK(writes_to(since, CHIP_SPEAKER_DIVISOR, 0, &value) == 3 && writes_to(since, CHIP_OPL2, 0xB8, &value) == 0);

    since = write_count;
    sound_switch_card(&s); /* in the middle of the effect */
    CHECK(s.mode == SOUND_ADLIB && sound_ticks_per_second(&s) == 96 && s.song_ticks >= song_ticks);
    CHECK(writes_to(since, CHIP_SPEAKER_GATE, 0, &value) == 1 && (value & 1) == 0);
    CHECK(writes_to(since, CHIP_OPL2, 0x44, &value) == 1 && value == 128); /* as loud as before */
    since = write_count;
    ticks(9);
    CHECK(write_count == since);
    ticks(1);
    CHECK(writes_to(since, CHIP_OPL2, 0xB1, &value) == 1 && (value & 0x20) != 0); /* the third note, in time */
}

static void test_switch_to_the_song_of_the_level(void)
{
    int value = -1;

    start_long_song(SOUND_SPEAKER); /* the speaker does not play it */
    CHECK(sound_ticks_per_second(&s) == 0);
    int since = write_count;
    sound_switch_card(&s);
    CHECK(sound_ticks_per_second(&s) == 96 && s.song_position == s.song_start);
    CHECK(writes_to(since, CHIP_OPL2, 1, &value) == 2 && value == 0x20); /* the chip was never set up */
    ticks(6);
    CHECK(writes_to(since, CHIP_OPL2, 0xB1, &value) > 0 && (value & 0x20) != 0);

    /* another level begins on the speaker */
    sound_switch_card(&s);
    sound_play_song(&s, 0, 0, true);
    sound_switch_card(&s);
    CHECK(sound_ticks_per_second(&s) == 96 && s.song_position == s.song_start);
}

static void test_switch_without_a_song(void)
{
    uint32_t seed = 1;
    int value = -1;

    /* it fades out before, or while the speaker is on */
    for (int before = 0; before < 2; before++) {
        start_long_song(SOUND_ADLIB);

        if (before == 1) {
            sound_fade_out(&s);
        }

        sound_switch_card(&s);

        if (before == 0) {
            sound_fade_out(&s);
        }

        sound_switch_card(&s);
        CHECK(sound_ticks_per_second(&s) == 0);
    }

    int since = write_count;
    sound_play_effect(&s, &seed, SND_FIRE);
    CHECK(writes_to(since, CHIP_OPL2, 0xB8, &value) == 2 && (value & 0x20) != 0);

    /* switched off, both are silent */
    start_long_song(SOUND_ADLIB);
    sound_switch_card(&s);
    sound_set_on(&s, false);
    sound_switch_card(&s);
    since = write_count;
    ticks(100);
    CHECK(sound_ticks_per_second(&s) == 0 && (writes_to(since, CHIP_OPL2, 0xB1, &value) == 0 || (value & 0x20) == 0));
}

/* The intro starts a song for each card, and its credits follow the clock of whichever plays. */
static void begin_intro(sound_mode_t mode)
{
    static const uint8_t tune[] = {0, 0, 100, 0, 24, 0, 200, 0, 24, 0, 44, 1, 24, 0, 0, 0, 0, 0, 0, 0};

    memset(speaker, 0, sizeof speaker);
    memcpy(speaker, tune, sizeof tune);
    start_long_song(mode);
    sound_play_song(&s, 0, 0, true);
    sound_start_speaker_music(&s, 0);
    CHECK(sound_ticks_per_second(&s) == (mode == SOUND_ADLIB ? 96U : 140U) && s.song_ticks == 0);
    ticks(16);
}

/* From the AdLib to the speaker, whose next tone has this divisor, and back. */
static void there_and_back(int divisor)
{
    uint16_t clock = s.song_ticks;
    int since = write_count;
    int value = -1;

    sound_switch_card(&s);
    CHECK(sound_ticks_per_second(&s) == 140 && s.song_ticks == clock);
    ticks(9);
    CHECK(writes_to(since, CHIP_SPEAKER_DIVISOR, 0, &value) == 1 && value == divisor);
    CHECK(s.song_ticks == clock + 14);

    sound_switch_card(&s);
    CHECK(sound_ticks_per_second(&s) == 96 && s.song_ticks == clock + 14);
    sound_stop_speaker_music(&s); /* the intro ends: the AdLib plays on, as in the original */
    CHECK(sound_ticks_per_second(&s) == 96);
    sound_switch_card(&s);
    CHECK(sound_ticks_per_second(&s) == 0); /* and the tune is over */
}

static void test_switch_in_the_intro(void)
{
    begin_intro(SOUND_ADLIB);
    there_and_back(100); /* the tune begins */

    begin_intro(SOUND_SPEAKER);
    sound_switch_card(&s);
    CHECK(s.song_ticks == 14 && s.song_position == s.song_start); /* the song begins, the clock runs on */
    ticks(16);
    there_and_back(200); /* the tune goes on where it was */
}

static int deepest;

static void log_depth(void *context, uint32_t tick, chip_write_t write)
{
    (void)context;
    (void)tick;
    (void)write;
    deepest = headless_sound_lock_depth() > deepest ? headless_sound_lock_depth() : deepest;
    CHECK(headless_sound_lock_depth() > 0);
}

/* What the game calls keeps the host's sound thread out while it changes the driver, and lets it in again. */
static void test_locks(void)
{
    static const uint8_t events[] = {0, 0, 0x30, 0, 0};
    uint32_t seed = 1;

    make_bank(events, 1);

    for (int mode = SOUND_ADLIB; mode <= SOUND_SPEAKER; mode += SOUND_SPEAKER) {
        deepest = 0;
        sound_init(&s, &songs, (sound_mode_t)mode, log_depth, NULL);
        sound_start(&s);
        sound_set_on(&s, true);
        sound_load_bank(&s, 0, BANK_AT);
        sound_play_song(&s, 0, 0, true);
        sound_play_effect(&s, &seed, SND_FIRE);
        sound_play_effect(&s, &seed, SND_FLYER);
        sound_fade_out(&s);
        sound_silence(&s);
        sound_start_speaker_music(&s, 0);
        sound_stop_speaker_music(&s);
        sound_switch_card(&s);
        sound_switch_card(&s);
        sound_shutdown(&s);
        CHECK(deepest == 1 && headless_sound_lock_depth() == 0);
    }

    CHECK(sound_song_ticks(&s) == s.song_ticks && headless_sound_lock_depth() == 0);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_sound EMPTY_FOLDER\n");
        return 2;
    }
    test_reset();
    test_song();
    test_loop_and_fade();
    test_song_leaves_channel_8();
    test_effects();
    test_speaker_sweep();
    test_speaker_music();
    test_switch_keeps_the_songs_place();
    test_switch_to_the_song_of_the_level();
    test_switch_without_a_song();
    test_switch_in_the_intro();
    test_locks();
    test_loading(argv[1]);
    return check_result();
}
