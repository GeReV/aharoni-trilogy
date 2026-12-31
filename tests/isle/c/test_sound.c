/* The switches of the sound unit, and which calls are made. */
#include "host/headless/host_headless.h"
#include "isle/game/game.h"
#include "isle/game/sound.h"
#include "tests/common/check.h"

enum {
    SONG_TIMER = 12429, /* 96 ticks a second */
    KEY_ON = 0x20,
    LONG_SONG = 2
};

/* A track for every number, which ends as soon as it begins. */
static const uint8_t events[] = {3, 0, 0x30, 0, 0};
/* Two notes, a second apart. */
static const uint8_t long_events[] = {0, 0, 0x00, 57, 128, 96, 0, 0x00, 58, 128, 96, 0, 0x30, 0, 0};
static songs_t songs;
static driver_t driver;
static game_t g;
static int calls, last_call, last_a, last_b;

static void on_call(game_t *game, sound_call_t call, int a, int b, int c, void *context)
{
    (void)game;
    (void)c;
    (void)context;
    calls++;
    last_call = (int)call;
    last_a = a;
    last_b = b;
}

static struct {
    int count, notes, starts, last_key, last_gate, last_effect_key;
} chips;

static void on_chip(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    (void)context;
    (void)tick;
    chips.count++;

    if (chip == DRIVER_TIMER && value == SONG_TIMER) {
        chips.starts++;
    } else if (chip == DRIVER_OPL2 && reg == 0xB0) {
        chips.last_key = value;
        chips.notes += (value & KEY_ON) != 0;
    } else if (chip == DRIVER_OPL2 && reg == 0xB8) {
        chips.last_effect_key = value;
    } else if (chip == DRIVER_SPEAKER_GATE) {
        chips.last_gate = value;
    }
}

static void start(sound_device_t device)
{
    memset(&g, 0, sizeof g);
    g.hooks.call = on_call;
    songs.count = 6;

    for (int i = 0; i < songs.count; i++) {
        songs.tracks[i].events = events;
        songs.tracks[i].event_count = 1;
    }

    songs.tracks[LONG_SONG].events = long_events;
    songs.tracks[LONG_SONG].event_count = 3;
    memset(&chips, 0, sizeof chips);
    sound_init(&g.sound, &driver, &songs, device, on_chip, NULL);
    calls = 0;
}

static void adlib(void)
{
    start(DEVICE_ADLIB);
    CHECK(g.sound.music_on && g.sound.effects_on && g.sound.track == -1 && !sound_is_playing(&g));
    sound_play_track(&g, 3, false, true);
    CHECK(g.sound.track == 3 && sound_is_playing(&g) && calls == 1);
    sound_toggle_music(&g);
    CHECK(!g.sound.music_on && !sound_is_playing(&g) && calls == 2);
    sound_play_track(&g, 4, false, true);
    CHECK(g.sound.track == 4 && !sound_is_playing(&g));
    sound_toggle_music(&g); /* asks for the track again */
    CHECK(g.sound.music_on && sound_is_playing(&g) && calls == 5 && last_call == CALL_PLAY_TRACK && last_a == 4);
    sound_play_tune(&g, 1);
    sound_stop_tune(&g);
    CHECK(sound_is_playing(&g) && calls == 7);
    driver_tick(&driver);
    CHECK(!sound_is_playing(&g));
}

static void speaker(void)
{
    start(DEVICE_SPEAKER);
    CHECK(!g.sound.music_on && !g.sound.effects_on && !sound_is_playing(&g));
    sound_play_track(&g, 2, true, true);
    CHECK(g.sound.track == 2 && !sound_is_playing(&g));
    sound_play_tune(&g, 1); /* the original never set music_on for the speaker */
    CHECK(!sound_is_playing(&g));
    sound_toggle_music(&g);
    sound_play_tune(&g, 1);
    CHECK(g.sound.music_on && sound_is_playing(&g));
    sound_stop_tune(&g);
    CHECK(!sound_is_playing(&g));
    sound_play_effect(&g, EFFECT_BLOW, 80);
    CHECK(!sound_is_playing(&g));
    sound_play_effect(&g, EFFECT_BLOW, 300);
    CHECK(sound_is_playing(&g) && last_call == CALL_PLAY_EFFECT && last_a == EFFECT_BLOW && last_b == 300 - 256);
}

static void the_nearest_request_wins(void)
{
    start(DEVICE_ADLIB);
    g.pointer_x = 200;
    g.pointer_y = 200;
    sound_clear_request(&g);
    sound_play_request(&g);
    CHECK(calls == 0);
    sound_request_at(&g, EFFECT_BLOW, 200, 240); /* down counts twice: 80 / 16 */
    CHECK(g.pending.priority == 95 && g.pending.sound == EFFECT_BLOW);
    sound_request_at(&g, EFFECT_SHOT, 120, 200);
    CHECK(g.pending.sound == EFFECT_BLOW);
    sound_request_at(&g, EFFECT_SHOT, 216, 200);
    CHECK(g.pending.priority == 99 && g.pending.sound == EFFECT_SHOT);
    sound_play_request(&g);
    CHECK(calls == 1 && last_a == EFFECT_SHOT && last_b == 99);
    sound_request(&g, EFFECT_WARNING, 63);
    sound_play_request(&g);
    CHECK(calls == 1 && g.pending.priority == 63);
    sound_clear_request(&g);
    sound_request_at(&g, EFFECT_SHOT, 5000, 200);
    CHECK(g.pending.priority == 32);
    g.sound.effects_on = false;
    sound_request(&g, EFFECT_WARNING, 100);
    sound_play_request(&g);
    CHECK(calls == 1);
}

static void run(int ticks)
{
    for (int i = 0; i < ticks; i++) {
        driver_tick(&driver);
    }
}

static bool is_silent(sound_device_t device)
{
    if (device == DEVICE_SPEAKER) {
        return (chips.last_gate & 1) == 0;
    }

    return (chips.last_key & KEY_ON) == 0 && (chips.last_effect_key & KEY_ON) == 0;
}

static void f7_keeps_the_song(void)
{
    start(DEVICE_ADLIB);
    g.modes.original = true;
    sound_play_track(&g, LONG_SONG, false, false);
    run(50);
    sound_play_effect(&g, EFFECT_BLOW, 100);
    CHECK(chips.notes == 1);
    CHECK(strcmp(sound_switch_device(&g), "SPEAKER") == 0 && g.sound.device == DEVICE_SPEAKER);
    CHECK(is_silent(DEVICE_ADLIB) && !sound_is_playing(&g));
    sound_play_effect(&g, EFFECT_BLOW, 100);
    run(2);
    sound_play_track(&g, LONG_SONG, true, false); /* as an island does while nothing plays */
    CHECK(strcmp(sound_switch_device(&g), "ADLIB") == 0 && g.sound.device == DEVICE_ADLIB);
    CHECK(is_silent(DEVICE_SPEAKER) && sound_is_playing(&g));
    run(46);
    CHECK(chips.notes == 1);
    run(1);
    CHECK(chips.notes == 2);
}

static void f7_starts_another_song(void)
{
    start(DEVICE_ADLIB);
    sound_play_track(&g, LONG_SONG, false, false);
    run(50);
    sound_switch_device(&g);
    sound_play_track(&g, 3, false, true);
    sound_switch_device(&g);
    CHECK(g.sound.track == 3 && sound_is_playing(&g));
    run(60); /* the short one goes on for ever, as it was asked to, and has no notes */
    CHECK(sound_is_playing(&g) && chips.notes == 1);

    start(DEVICE_ADLIB); /* before anything was asked for */
    chips.starts = 0;
    sound_switch_device(&g);
    sound_switch_device(&g);
    CHECK(!sound_is_playing(&g) && chips.starts == 0);
    start(DEVICE_SPEAKER);
    sound_switch_device(&g);
    CHECK(!sound_is_playing(&g) && chips.starts == 0);
}

/* The title's song goes on for ever; on some islands it is the island's too, and ends. */
static void f7_forgets_an_island_song(void)
{
    for (int with_results = 0; with_results < 2; with_results++) {
        start(DEVICE_ADLIB);
        sound_play_track(&g, LONG_SONG, true, false);
        run(50);
        sound_switch_device(&g);

        if (with_results) {
            sound_play_track(&g, 3, false, false);
        }

        sound_play_track(&g, LONG_SONG, true, true);
        sound_switch_device(&g);
        run(1000);
        CHECK(sound_is_playing(&g));
    }

    /* asked for again after another one: from its beginning, though it ends as before */
    start(DEVICE_ADLIB);
    sound_play_track(&g, LONG_SONG, false, false);
    run(50);
    sound_switch_device(&g);
    sound_play_track(&g, 3, false, false);
    sound_play_track(&g, LONG_SONG, false, false);
    chips.notes = 0;
    sound_switch_device(&g);
    run(5);
    CHECK(chips.notes == 1);
}

static void f7_and_the_speakers_tunes(void)
{
    start(DEVICE_ADLIB);
    sound_play_track(&g, LONG_SONG, false, false);
    sound_play_tune(&g, 2);
    sound_switch_device(&g);
    CHECK(sound_is_playing(&g));
    run(3);
    CHECK((chips.last_gate & 1) != 0);
    sound_switch_device(&g);
    CHECK(is_silent(DEVICE_SPEAKER));
    sound_stop_tune(&g); /* the scene ends */
    sound_switch_device(&g);
    CHECK(!sound_is_playing(&g));
}

static void f7_without_music(void)
{
    for (int i = 0; i < 2; i++) {
        start(DEVICE_ADLIB);
        sound_play_track(&g, LONG_SONG, false, false);
        sound_play_tune(&g, 2);
        run(50);

        if (i == 0) {
            sound_toggle_music(&g);
        }

        sound_switch_device(&g);

        if (i == 1) {
            sound_toggle_music(&g);
        }

        CHECK(i == 1 || !sound_is_playing(&g));
        sound_switch_device(&g);
        CHECK(!sound_is_playing(&g) && !g.sound.music_on);
        sound_toggle_music(&g);
        CHECK(sound_is_playing(&g));
    }

    /* The original's speaker begins without music (defect 11), but its AdLib with it. */
    start(DEVICE_SPEAKER);
    g.modes.original = true;
    sound_play_track(&g, LONG_SONG, false, false);
    sound_switch_device(&g);
    CHECK(sound_is_playing(&g) && g.sound.music_on);
}

/* What play_island does each turn. */
static void an_island_song_starts_again_once(void)
{
    for (int with_music = 0; with_music < 2; with_music++) {
        start(DEVICE_ADLIB);
        sound_play_track(&g, LONG_SONG, false, false);

        if (!with_music) {
            sound_toggle_music(&g);
        }

        run(190);
        memset(&chips, 0, sizeof chips);

        for (int turn = 0; turn < 30; turn++) {
            if (!sound_is_playing(&g)) {
                sound_play_track(&g, LONG_SONG, true, false);
            }

            run(5);
        }

        CHECK(chips.starts == with_music && (with_music || chips.count == 0));
    }
}

static int host_writes;

static void on_host_write(host_chip_t chip, uint8_t reg, uint16_t value)
{
    (void)value;
    host_writes += chip == HOST_CHIP_OPL2 && reg == 0xB0;
}

static void on_the_host(void)
{
    start(DEVICE_ADLIB);
    headless_on_chip_write(on_host_write);
    sound_start(&g.sound, &driver, &songs, DEVICE_ADLIB);
    CHECK(headless_has_sound_driver());
    sound_play_track(&g, LONG_SONG, false, false);
    host_writes = 0;
    headless_advance(1500);
    CHECK(host_writes == 2 && sound_is_playing(&g));
    headless_advance(1000);
    CHECK(!sound_is_playing(&g));
    sound_close(&g);
    CHECK(!headless_has_sound_driver());
    host_writes = 0;
    sound_close(&g);
    CHECK(host_writes == 0);
    headless_on_chip_write(NULL);
}

int main(void)
{
    f7_keeps_the_song();
    f7_starts_another_song();
    f7_forgets_an_island_song();
    f7_and_the_speakers_tunes();
    f7_without_music();
    an_island_song_starts_again_once();
    on_the_host();
    CHECK(headless_sound_lock_depth() == 0);
    adlib();
    speaker();
    the_nearest_request_wins();
    return check_result();
}
