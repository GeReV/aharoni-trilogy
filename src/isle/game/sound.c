#include "isle/game/sound.h"

#include <stdlib.h>
#include <string.h>

#include "isle/game/game.h"
#include "isle/game/repairs.h"

enum {
    LEAST_PRIORITY = 32,
    LEAST_AUDIBLE = 64,
    SPEAKER_SILENT = 80 /* the speaker has no volume: effects up to this one are not played */
};

static void report(game_t *g, sound_call_t call, int a, int b, int c)
{
    if (g->hooks.call != NULL) {
        g->hooks.call(g, call, a & 0xFF, b & 0xFF, c & 0xFF, g->hooks.context);
    }
}

void sound_init(sound_t *s, sound_device_t device)
{
    memset(s, 0, sizeof *s);
    s->device = (uint8_t)device;

    /* For the speaker the original leaves these as the memory was, which is 0. */
    if (device != DEVICE_SPEAKER) {
        s->music_on = true;
        s->effects_on = true;
        s->track = -1;
    }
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

void sound_play_track(game_t *g, int track, bool force, bool again)
{
    sound_t *s = &g->sound;

    report(g, CALL_PLAY_TRACK, track, force, again);

    if (track == s->track && !force) {
        return;
    }

    if (s->music_on && s->device != DEVICE_SPEAKER) {
        s->tick_enabled = 1;
    }

    s->track = (int16_t)track;
}

void sound_play_effect(game_t *g, uint8_t effect, int volume)
{
    report(g, CALL_PLAY_EFFECT, effect, volume, volume >> 8);

    if (g->sound.device == DEVICE_SPEAKER && volume > SPEAKER_SILENT) {
        g->sound.tick_enabled = 1;
    }
}

void sound_play_tune(game_t *g, int tune)
{
    report(g, CALL_PLAY_TUNE, tune, 0, 0);

    if (g->sound.device == DEVICE_SPEAKER && is_music_on(g)) {
        g->sound.tick_enabled = 1;
    }
}

void sound_stop_tune(game_t *g)
{
    report(g, CALL_STOP_TUNE, 0, 0, 0);

    if (g->sound.device == DEVICE_SPEAKER) {
        g->sound.tick_enabled = 0;
    }
}

void sound_toggle_music(game_t *g)
{
    sound_t *s = &g->sound;

    report(g, CALL_TOGGLE_MUSIC, 0, 0, 0);
    s->music_on = !is_music_on(g);
    s->music_chosen = true;

    if (s->device == DEVICE_SPEAKER) {
        return;
    }

    if (s->music_on) {
        sound_play_track(g, s->track, true, false);
    } else {
        s->tick_enabled = 0;
    }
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
