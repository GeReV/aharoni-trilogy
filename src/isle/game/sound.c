#include "isle/game/sound.h"

#include <stdlib.h>
#include <string.h>

#include "host/host.h"
#include "isle/game/game.h"
#include "isle/game/repairs.h"

enum {
    LEAST_PRIORITY = 32,
    LEAST_AUDIBLE = 64,
    NO_SONG = -1
};

static void report(game_t *g, sound_call_t call, int a, int b, int c)
{
    if (g->hooks.call != NULL) {
        g->hooks.call(g, call, a & 0xFF, b & 0xFF, c & 0xFF, g->hooks.context);
    }
}

void sound_init(sound_t *s,
                driver_t *driver,
                const songs_t *songs,
                sound_device_t device,
                driver_writer_t write,
                void *context)
{
    memset(s, 0, sizeof *s);
    s->device = (uint8_t)device;
    s->driver = driver;
    driver_init(driver, songs, device, write, context);

    /* For the speaker the original leaves these as the memory was, which is 0. */
    if (device != DEVICE_SPEAKER) {
        s->music_on = true;
        s->effects_on = true;
        s->track = -1;
    }
}

void sound_start(sound_t *s, driver_t *driver, const songs_t *songs, sound_device_t device)
{
    memset(driver, 0, sizeof *driver); /* the host may ask it at once */
    driver_run_on_host(driver);
    sound_init(s, driver, songs, device, driver_write_to_host, NULL);
    s->on_host = true;
}

void sound_close(game_t *g)
{
    if (!g->sound.on_host) {
        return;
    }

    g->sound.on_host = false;
    driver_close(g->sound.driver);
    host_stop_sound_driver();
}

/* The original leaves the switch off for the speaker (defect 11). */
static bool is_music_on(const game_t *g)
{
    const sound_t *s = &g->sound;

    if (s->device == DEVICE_SPEAKER && !s->music_chosen && repair_is_on(g, REPAIR_SPEAKER_TUNES)) {
        return true;
    }

    return s->music_on;
}

bool sound_is_playing(const game_t *g)
{
    return driver_is_playing(g->sound.driver);
}

/* The one that is asked for; the speaker does not play it. */
static void play_song(sound_t *s)
{
    if (s->device == DEVICE_SPEAKER) {
        return;
    }

    s->song = s->track;
    driver_play_song(s->driver, s->track, s->again);
}

void sound_play_track(game_t *g, int track, bool force, bool again)
{
    sound_t *s = &g->sound;

    if (g->ahead) {
        return;
    }

    report(g, CALL_PLAY_TRACK, track, force, again);

    if (track == s->track && !force) {
        return;
    }

    if (track != s->song || again != s->again) {
        s->song = NO_SONG; /* one that waits for F7 is no longer wanted */
    }

    s->track = (int16_t)track;
    s->again = again;
    s->has_track = true;

    if (s->music_on) {
        play_song(s);
    }
}

void sound_play_effect(game_t *g, uint8_t effect, int volume)
{
    if (g->ahead) {
        return;
    }

    report(g, CALL_PLAY_EFFECT, effect, volume, volume >> 8);
    driver_play_effect(g->sound.driver, effect, volume);
}

void sound_play_tune(game_t *g, int tune)
{
    if (g->ahead) {
        return;
    }

    report(g, CALL_PLAY_TUNE, tune, 0, 0);
    g->sound.tune = tune;

    if (is_music_on(g)) {
        driver_play_tune(g->sound.driver, tune);
    }
}

void sound_stop_tune(game_t *g)
{
    if (g->ahead) {
        return;
    }

    report(g, CALL_STOP_TUNE, 0, 0, 0);
    g->sound.tune = 0;
    driver_stop_tune(g->sound.driver);
}

void sound_toggle_music(game_t *g)
{
    sound_t *s = &g->sound;

    if (g->ahead) {
        return;
    }

    report(g, CALL_TOGGLE_MUSIC, 0, 0, 0);
    s->music_on = !is_music_on(g);
    s->music_chosen = true;

    if (s->device == DEVICE_SPEAKER) {
        return; /* a tune that is on goes on, as in the original */
    }

    if (s->music_on) {
        sound_play_track(g, s->track, true, false);
    } else {
        driver_stop_song(s->driver);
    }
}

static void switch_to_adlib(sound_t *s)
{
    driver_use_device(s->driver, DEVICE_ADLIB);
    s->device = DEVICE_ADLIB;

    if (!s->music_chosen) {
        s->music_on = true; /* as snd_Init does for this card */
    }

    if (!s->music_on || !s->has_track || (s->track == s->song && driver_resume_song(s->driver))) {
        return;
    }

    play_song(s);
}

const char *sound_switch_device(game_t *g)
{
    sound_t *s = &g->sound;

    if (s->device == DEVICE_SPEAKER) {
        switch_to_adlib(s);
        return "ADLIB";
    }

    driver_use_device(s->driver, DEVICE_SPEAKER);
    s->device = DEVICE_SPEAKER;

    if (is_music_on(g)) {
        driver_play_tune(s->driver, s->tune); /* 0: none */
    }

    return "SPEAKER";
}

void sound_clear_request(game_t *g)
{
    g->pending.priority = -1;
}

void sound_request(game_t *g, sound_effect_t effect, int priority)
{
    g->pending.priority = (int16_t)priority;
    g->pending.sound = (uint8_t)effect;
}

void sound_request_at(game_t *g, sound_effect_t effect, int x, int y)
{
    int down = abs(y - g->pointer_y) * 2, across = abs(x - g->pointer_x);
    int priority = 100 - (across > down ? across : down) / TILE_SIZE;

    if (priority < LEAST_PRIORITY) {
        priority = LEAST_PRIORITY;
    }

    if (priority > g->pending.priority) {
        sound_request(g, effect, priority);
    }
}

void sound_play_request(game_t *g)
{
    if (g->pending.priority >= LEAST_AUDIBLE && g->sound.effects_on) {
        sound_play_effect(g, g->pending.sound, g->pending.priority);
    }
}
