/* sound_tool: the game's music and effects as WAV files, to hear them without playing, or how loud they are. See
 * print_usage. The files are the original's music: never put them into git. Exit: 0 done, 1 error, 2 usage. */
#include <stdio.h>
#include <string.h>

#include "host/chips.h"
#include "isle/game/driver.h"
#include "tests/common/recording.h"

const host_program_t host_program = {"isle_sound_tool", "isle_sound_tool"};

enum {
    RATE = 48000,
    TRACKS = 6,
    MOST_SECONDS = 60,
    EFFECT_SECONDS = 1,
    VOLUME = 100, /* the loudest that the game asks for in play */
    ISLAND_TRACK = 5
};

static const struct {
    uint8_t effect;
    const char *name;
} effects[] = {{0, "shot"},          {1, "magic"},   {4, "dragon_beaten"}, {5, "blow"},
               {6, "blow_building"}, {7, "warning"}, {9, "explosion"},     {10, "collapse"}};

enum {
    EFFECT_COUNT = sizeof effects / sizeof effects[0]
};

static songs_t songs;
static driver_t driver;
static chips_t *chips;
static int16_t samples[MOST_SECONDS * RATE];
static int count;
static const char *folder; /* NULL: only say how loud they are */

static void write_chip(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    static const host_chip_t to[] = {HOST_CHIP_OPL2, HOST_CHIP_SPEAKER_DIVISOR, HOST_CHIP_SPEAKER_GATE,
                                     HOST_CHIP_SPEAKER_PITCH};

    (void)context;
    (void)tick;

    if (chip != DRIVER_TIMER) {
        chips_write(chips, to[chip], reg, value);
    }
}

static unsigned rate(void *context)
{
    return driver_ticks_per_second(context);
}

static void tick(void *context)
{
    driver_tick(context);
}

static bool begin(sound_device_t device)
{
    chips_free(chips);
    chips = chips_new(RATE);

    if (chips == NULL) {
        return false;
    }

    count = 0;
    driver_init(&driver, &songs, device, write_chip, NULL);

    /* A tune begins with what is left of the last wait: after a short sound, at once, as in the middle of a game. */
    if (device == DEVICE_SPEAKER) {
        driver.tick_count = 1;
    }

    return true;
}

static void play_for(int seconds, bool to_the_end)
{
    const host_sound_driver_t host_driver = {rate, tick, &driver};

    for (int i = 0; i < seconds * 10 && count < MOST_SECONDS * RATE; i++) {
        if (to_the_end && !driver_is_playing(&driver)) {
            return;
        }

        chips_render(chips, &host_driver, samples + count, RATE / 10);
        count += RATE / 10;
    }
}

static bool finish(const char *name)
{
    if (folder != NULL) {
        return recording_write(folder, name, samples, count, RATE);
    }

    recording_print_levels(name, samples, count);
    return true;
}

static bool write_music(void)
{
    char name[32];

    for (int i = 0; i < TRACKS; i++) {
        if (!begin(DEVICE_ADLIB)) {
            return false;
        }

        driver_play_song(&driver, i, false);
        play_for(MOST_SECONDS, true);
        snprintf(name, sizeof name, "track%d", i);

        if (!finish(name)) {
            return false;
        }
    }

    for (int i = 1; i <= TUNES; i++) {
        if (!begin(DEVICE_SPEAKER)) {
            return false;
        }

        driver_play_tune(&driver, i);
        play_for(MOST_SECONDS, true);
        snprintf(name, sizeof name, "tune%d", i);

        if (!finish(name)) {
            return false;
        }
    }

    return true;
}

static bool write_effects(sound_device_t device, const char *ending)
{
    char name[48];

    for (int i = 0; i < EFFECT_COUNT; i++) {
        if (!begin(device)) {
            return false;
        }

        driver_play_effect(&driver, effects[i].effect, VOLUME);
        play_for(EFFECT_SECONDS, false);
        snprintf(name, sizeof name, "%02d_%s%s", effects[i].effect, effects[i].name, ending);

        if (!finish(name)) {
            return false;
        }
    }

    if (!begin(device)) {
        return false;
    }

    for (int i = 0; i < EFFECT_COUNT; i++) {
        driver_play_effect(&driver, effects[i].effect, VOLUME);
        play_for(EFFECT_SECONDS, false);
    }

    snprintf(name, sizeof name, "effects%s", ending);
    return finish(name);
}

/* As in play: an island's song with an effect every second. */
static bool write_mixed(void)
{
    if (!begin(DEVICE_ADLIB)) {
        return false;
    }

    driver_play_song(&driver, ISLAND_TRACK, false);
    play_for(4, false);

    for (int i = 0; i < 3 * EFFECT_COUNT; i++) {
        driver_play_effect(&driver, effects[i % EFFECT_COUNT].effect, VOLUME);
        play_for(1, false);
    }

    return finish("mixed");
}

static void print_usage(FILE *out)
{
    fputs(
        "usage: isle_sound_tool ASSETS DIR\n"
        "       isle_sound_tool --levels ASSETS\n"
        "Writes the game's music (at most a minute of each) and effects as WAV files into the folder DIR, which must\n"
        "exist. Files that end in _spk, and tune1 to tune3, are the PC speaker's; the others are the AdLib card's.\n"
        "mixed.wav has all the effects over the music of an island.\n"
        "  --levels  write no files, but print NAME PEAK RMS CLIPPED for each, in samples of at most 32767\n"
        "  ASSETS    the folder with the extracted art and music\n"
        "  --help    show this\n",
        out);
}

int main(int argc, char **argv)
{
    char error[1100];

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    bool only_levels = argc == 3 && strcmp(argv[1], "--levels") == 0;

    if (argc != 3 || (!only_levels && argv[1][0] == '-')) {
        print_usage(stderr);
        return 2;
    }

    folder = only_levels ? NULL : argv[2];

    if (!songs_load(&songs, only_levels ? argv[2] : argv[1], error, sizeof error)) {
        fprintf(stderr, "isle_sound_tool: %s\n", error);
        return 1;
    }

    bool good =
        write_music() && write_effects(DEVICE_ADLIB, "") && write_effects(DEVICE_SPEAKER, "_spk") && write_mixed();

    chips_free(chips);
    songs_free(&songs);
    return good ? 0 : 1;
}
