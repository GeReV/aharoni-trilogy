/* sound_tool: the game's songs and effects as WAV files, to hear them without playing, or how loud they are. See
 * print_usage. The files are the original's music: never put them into git. Exit: 0 done, 1 error, 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/chips.h"
#include "skate/game/level.h"
#include "skate/game/songs.h"
#include "skate/game/sound.h"

const host_program_t host_program = {"skate_sound_tool", "skate_sound_tool"};

enum {
    RATE = 48000,
    HEADER_SIZE = 44,
    SONG_SECONDS = 60,
    FADE_AFTER_SECONDS = 10,
    FADE_SECONDS = 25,
    EFFECT_SECONDS = 2,
    PAUSE = RATE / 2, /* between the starts of effects in one file, besides their length */
    MAX_SAMPLES = SONG_SECONDS * RATE,
    INTRO_BANK = 0x1BCC2, /* as in intro.c and menu.c */
    MENU_BANK = 0x267CC,
    EFFECT_COUNT = SND_KEY_L5 + 1
};

static const char *const effect_names[EFFECT_COUNT] = {"fire",   "hit",    "points", "splash", "land",  "flyer",
                                                       "hurt",   "killed", "key_l2", "key_l1", "blast", "boss",
                                                       "energy", "wall",   "item",   "key_l3", "key_l5"};

static songs_t songs;
static sound_t sound;
static chips_t *chips;
static uint32_t seed;
static int16_t samples[MAX_SAMPLES];
static int count;
static const char *folder; /* NULL: only say how loud they are */

/* ---- the player ---- */

static void write_chip(void *context, uint32_t tick, chip_write_t write)
{
    static const host_chip_t to[] = {HOST_CHIP_OPL2, HOST_CHIP_SPEAKER_DIVISOR, HOST_CHIP_SPEAKER_GATE};

    (void)context;
    (void)tick;
    chips_write(chips, to[write.chip], write.reg, write.value);
}

static unsigned rate(void *context)
{
    return sound_ticks_per_second(context);
}

static void tick(void *context)
{
    sound_tick(context);
}

static bool begin(sound_mode_t mode)
{
    chips_free(chips);
    chips = chips_new(RATE);

    if (chips == NULL) {
        return false;
    }

    count = 0;
    seed = 1;
    sound_init(&sound, &songs, mode, write_chip, NULL);
    sound_set_on(&sound, true);
    sound_start(&sound);
    return true;
}

static void play_for(int sample_count)
{
    const host_sound_driver_t driver = {rate, tick, &sound};
    int left = MAX_SAMPLES - count;

    sample_count = sample_count < left ? sample_count : left;
    chips_render(chips, &driver, samples + count, sample_count);
    count += sample_count;
}

/* ---- files ---- */

static void put(FILE *file, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        putc((int)(value >> (8 * i) & 0xFF), file);
    }
}

static bool write_wav(const char *name)
{
    char path[1024];

    snprintf(path, sizeof path, "%s/%s.wav", folder, name);
    FILE *file = fopen(path, "wb");

    if (file == NULL) {
        fprintf(stderr, "skate_sound_tool: cannot write %s\n", path);
        return false;
    }

    fputs("RIFF", file);
    put(file, (uint32_t)(HEADER_SIZE - 8 + count * 2), 4);
    fputs("WAVEfmt ", file);
    put(file, 16, 4);
    put(file, 1, 2); /* plain samples */
    put(file, 1, 2); /* mono */
    put(file, RATE, 4);
    put(file, RATE * 2, 4);
    put(file, 2, 2);
    put(file, 16, 2);
    fputs("data", file);
    put(file, (uint32_t)(count * 2), 4);

    for (int i = 0; i < count; i++) {
        put(file, (uint16_t)samples[i], 2);
    }

    bool written = ferror(file) == 0;
    return fclose(file) == 0 && written;
}

static uint32_t square_root(uint64_t value)
{
    uint64_t root = 0;

    for (uint64_t bit = (uint64_t)1 << 31; bit != 0; bit >>= 1) {
        if ((root + bit) * (root + bit) <= value) {
            root += bit;
        }
    }

    return (uint32_t)root;
}

static bool finish(const char *name)
{
    if (folder != NULL) {
        return write_wav(name);
    }

    int peak = 0;
    int clipped = 0;
    uint64_t sum = 0;

    for (int i = 0; i < count; i++) {
        int value = abs(samples[i]);
        peak = value > peak ? value : peak;
        clipped += value == 32767;
        sum += (uint64_t)value * (uint64_t)value;
    }

    printf("%s %d %u %d\n", name, peak, (unsigned)square_root(sum / (uint64_t)count), clipped);
    return true;
}

/* ---- what there is ---- */

static bool start_song(long bank, int song)
{
    if (!begin(SOUND_ADLIB)) {
        return false;
    }

    sound_load_bank(&sound, 0, bank);
    sound_play_song(&sound, 0, song, true);
    return true;
}

static bool write_song(const char *name, long bank, int song)
{
    if (!start_song(bank, song)) {
        return false;
    }

    play_for(SONG_SECONDS * RATE);
    return finish(name);
}

static bool write_songs(void)
{
    bool good = write_song("intro", INTRO_BANK, 0) && write_song("menu", MENU_BANK, 0);

    for (int i = 0; good && i < LEVEL_COUNT; i++) {
        char name[16];
        snprintf(name, sizeof name, "level%d", i);
        good = write_song(name, level_song_offsets[i], 0);
    }

    if (!good || !write_song("flight", level_song_offsets[4], 1) || !begin(SOUND_SPEAKER)) {
        return false;
    }

    sound_start_speaker_music(&sound, 0);
    play_for(SONG_SECONDS * RATE);
    return finish("tune");
}

static bool write_fade(void)
{
    if (!start_song(level_song_offsets[1], 0)) {
        return false;
    }

    play_for(FADE_AFTER_SECONDS * RATE);
    sound_fade_out(&sound);
    play_for((FADE_SECONDS - FADE_AFTER_SECONDS) * RATE);
    return finish("fade");
}

static bool write_mixed(void)
{
    if (!start_song(level_song_offsets[1], 0)) {
        return false;
    }

    play_for(4 * RATE);

    for (int i = 0; i < EFFECT_COUNT; i++) {
        sound_play_effect(&sound, &seed, (sound_effect_t)i);
        play_for(RATE);
    }

    return finish("mixed");
}

static bool write_effects(sound_mode_t mode, const char *ending)
{
    char name[32];

    for (int i = 0; i < EFFECT_COUNT; i++) {
        if (!begin(mode)) {
            return false;
        }

        sound_play_effect(&sound, &seed, (sound_effect_t)i);
        play_for(EFFECT_SECONDS * RATE);
        snprintf(name, sizeof name, "%02d_%s%s", i, effect_names[i], ending);

        if (!finish(name)) {
            return false;
        }
    }

    if (!begin(mode)) {
        return false;
    }

    for (int i = 0; i < EFFECT_COUNT; i++) {
        sound_play_effect(&sound, &seed, (sound_effect_t)i);
        play_for(RATE + PAUSE);
    }

    snprintf(name, sizeof name, "effects%s", ending);
    return finish(name);
}

/* ---- the program ---- */

static void print_usage(FILE *out)
{
    fputs(
        "usage: skate_sound_tool ASSETS DIR\n"
        "       skate_sound_tool --levels ASSETS\n"
        "Writes the game's songs (a minute of each) and effects as WAV files into the folder DIR, which must exist.\n"
        "Files that end in _spk, and tune.wav, are the PC speaker's; the others are the AdLib card's. fade.wav fades\n"
        "out after 10 seconds, and mixed.wav has all the effects over the music of level 1.\n"
        "  --levels  write no files, but print NAME PEAK RMS CLIPPED for each, in samples of at most 32767\n"
        "  ASSETS    the folder with the extracted art and music\n"
        "  --help    show this\n",
        out);
}

int main(int argc, char **argv)
{
    char error[1024];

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
        fprintf(stderr, "skate_sound_tool: %s\n", error);
        return 1;
    }

    bool good = write_songs() && write_fade() && write_mixed() && write_effects(SOUND_ADLIB, "") &&
                write_effects(SOUND_SPEAKER, "_spk");

    chips_free(chips);
    songs_free(&songs);
    return good ? 0 : 1;
}
