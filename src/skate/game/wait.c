#include "skate/game/wait.h"

#include <stdlib.h>

#include "host/host.h"
#include "skate/game/ahead.h"

enum {
    POLL_MS = 5,
    PRESENT_EVERY_MS = 20,
    MAX_SOUND_MS = 1000
};

/* The PC's clock: CLOCK_HZ / 65536 ticks a second. */
#define CLOCK_HZ 1193182u
#define CLOCKS_PER_TICK_MS 65536000u /* 65536 clocks, times 1000 because time comes in milliseconds */

static bool traced(const game_t *g)
{
    return g->hooks.before_update != NULL;
}

/* The BIOS's tick count, low byte. */
static uint8_t tick_now(void)
{
    return (uint8_t)((uint64_t)host_time_ms() * CLOCK_HZ / CLOCKS_PER_TICK_MS);
}

static void present(const game_t *g)
{
    uint8_t rgb[256][3];
    colors_to_rgb(&g->colors, rgb);
    host_present(render_shown_pixels(&g->renderer), rgb);
}

/* The sound driver's ticks for the time since it last ran. */
static void run_sound(game_t *g)
{
    uint32_t now = host_time_ms();
    uint32_t ms = now - g->sound_at_ms;
    g->sound_at_ms = now;
    if (ms > MAX_SOUND_MS) {
        ms = MAX_SOUND_MS;
    }
    unsigned rate = sound_ticks_per_second(&g->sound);
    if (rate == 0) {
        g->sound_owed = 0;
        return;
    }
    g->sound_owed += ms * rate;
    while (g->sound_owed >= 1000) {
        g->sound_owed -= 1000;
        sound_tick(&g->sound);
        if (sound_ticks_per_second(&g->sound) != rate) {
            g->sound_owed = 0; /* the rest of the time was at the new rate; near enough */
            return;
        }
    }
}

static void repeat_held_key(game_t *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == 0 || (int32_t)(now - g->repeat_at_ms) < 0) {
        return;
    }
    keys_press(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;
    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: no burst */
    }
}

static void take_events(game_t *g)
{
    host_event_t event;

    while (host_poll_event(&event)) {
        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
            keys_press(&g->keys, event.scan_code);
            if (g->key_repeat) {
                g->repeat_key = event.scan_code;
                g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
            }
            break;
        case HOST_EVENT_KEY_UP:
            keys_release(&g->keys, event.scan_code);
            if (g->repeat_key == event.scan_code) {
                g->repeat_key = 0;
            }
            break;
        case HOST_EVENT_QUIT:
            game_quit(g);
            break;
        }
    }
    repeat_held_key(g);
}

/* One round of a wait. */
static void idle(game_t *g, uint32_t *presented_at_ms)
{
    if (host_time_ms() - *presented_at_ms >= PRESENT_EVERY_MS) {
        present(g);
        *presented_at_ms = host_time_ms();
    }
    host_sleep_ms(POLL_MS);
    take_events(g);
    run_sound(g);
}

/* Until the time, which is at most a little ahead. */
static void wait_until(game_t *g, uint32_t until_ms)
{
    uint32_t presented_at_ms = host_time_ms();
    present(g);
    take_events(g);
    run_sound(g);
    for (;;) {
        int32_t left = (int32_t)(until_ms - host_time_ms());
        if (left <= 0) {
            return;
        }
        if (left < POLL_MS) {
            host_sleep_ms((unsigned)left);
            take_events(g);
            run_sound(g);
            continue;
        }
        idle(g, &presented_at_ms);
    }
}

void wait_frame(game_t *g)
{
    ahead_leave(g);

    if (traced(g)) {
        g->hooks.before_update(g, PLACE_FRAME, g->hooks.context);
        return;
    }
    uint32_t presented_at_ms = host_time_ms();
    present(g);
    take_events(g);
    run_sound(g);
    while (abs((int)tick_now() - (int)g->last_tick) < 2) {
        idle(g, &presented_at_ms);
    }
    g->last_tick = tick_now();
}

void wait_show_page(game_t *g)
{
    ahead_leave(g);
    render_show_page(&g->renderer, g->page);
    wait_frame(g);
}

void wait_show_pass(game_t *g)
{
    ahead_leave(g);
    render_show_page(&g->renderer, g->page);
    if (traced(g)) {
        g->hooks.before_update(g, PLACE_PASS, g->hooks.context);
        return;
    }
    wait_until(g, host_time_ms() + PASS_MS);
}

void wait_frames_or_key(game_t *g, int frames)
{
    for (int i = 1; i <= frames; i++) {
        if (keys_pending(&g->keys)) {
            return;
        }
        wait_frame(g);
    }
}

uint8_t wait_key(game_t *g)
{
    if (keys_pending(&g->keys)) {
        return keys_take(&g->keys);
    }
    ahead_leave(g);
    if (traced(g)) {
        return g->hooks.before_key_wait(g, g->hooks.context);
    }
    uint32_t presented_at_ms = host_time_ms();
    present(g);
    while (!keys_pending(&g->keys)) {
        idle(g, &presented_at_ms);
    }
    return keys_take(&g->keys);
}

void wait_palette_level(game_t *g, uint8_t level, uint8_t first, uint8_t last)
{
    ahead_leave(g);

    if (traced(g)) {
        sound_tick(&g->sound);
        sound_tick(&g->sound);
        colors_set_level(&g->colors, level, first, last);
        return;
    }
    uint32_t now = host_time_ms();
    uint32_t step = (uint32_t)((uint64_t)now * FADE_STEPS_PER_SECOND / 1000) + 1;
    wait_until(g, (uint32_t)(((uint64_t)step * 1000 + FADE_STEPS_PER_SECOND - 1) / FADE_STEPS_PER_SECOND));
    colors_set_level(&g->colors, level, first, last);
    present(g);
}

void wait_fade_in(game_t *g, uint8_t first, uint8_t last)
{
    for (int k = 1; k <= 63; k++) {
        wait_palette_level(g, (uint8_t)(k * 4), first, last);
    }
}

void wait_fade_out(game_t *g, uint8_t first, uint8_t last)
{
    for (int k = 63; k >= 0; k--) {
        wait_palette_level(g, (uint8_t)(k * 4), first, last);
    }
}
