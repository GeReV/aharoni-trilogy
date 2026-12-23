#include "skate/game/wait.h"

#include <stdlib.h>

#include "host/host.h"
#include "skate/game/ahead.h"
#include "skate/game/motion.h"
#include "skate/game/quick.h"

enum {
    POLL_MS = 5,
    PRESENT_EVERY_MS = 20,
    MAX_SOUND_MS = 1000,
    MAX_LATE_MS = 100, /* a fade or a scene that is further behind does not catch up */
    UPDATE_MS = 110    /* two ticks */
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

/* When the running tick began. */
static uint32_t tick_start_ms(void)
{
    uint32_t now = host_time_ms();
    return now - (uint32_t)((uint64_t)now * CLOCK_HZ % CLOCKS_PER_TICK_MS / CLOCK_HZ);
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

/* Returns true if it pressed a key. */
static bool repeat_held_key(game_t *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == 0 || (int32_t)(now - g->repeat_at_ms) < 0) {
        return false;
    }

    keys_press(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;

    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: no burst */
    }

    return true;
}

static void switch_mode(game_t *g, uint8_t scan_code)
{
    const char *sign;
    bool was_drawing = motion_is_drawing(g);

    if (scan_code == SC_F9) {
        g->original = !g->original;
        sign = g->original ? "ORIGINAL" : "IMPROVED";
    } else if (g->original) {
        sign = "ORIGINAL"; /* where there is nothing to switch */
    } else if (scan_code == SC_F6) {
        bool faster = g->motion.pacer.fps != FASTER_FPS;
        motion_set_frame_rate(g, faster ? FASTER_FPS : DEFAULT_FPS);
        sign = faster ? "60 FPS" : "30 FPS";
    } else {
        g->smooth = !g->smooth;
        sign = g->smooth ? "SMOOTH ON" : "SMOOTH OFF";
    }

    notice_set(&g->notice, sign, host_time_ms());

    if (was_drawing && !motion_is_drawing(g)) {
        keys_update_done(&g->keys); /* no tap waits for an update any longer */
        quick_hand_over(g);
    }

    if (scan_code == SC_F8) {
        motion_keys_changed(g); /* switched on during a wait: things set off now */
    }
}

/* The keys that switch the improvements. They never reach the game. */
static bool take_mode_key(game_t *g, const host_event_t *event)
{
    bool is_switch = event->scan_code == SC_F6 || event->scan_code == SC_F8 || event->scan_code == SC_F9;

    if (event->type == HOST_EVENT_QUIT || !is_switch) {
        return false;
    }

    if (event->type == HOST_EVENT_KEY_DOWN) {
        switch_mode(g, event->scan_code);
    }

    return true;
}

/* Returns true if a key changed. */
static bool take_events(game_t *g)
{
    host_event_t event;
    bool changed = false;

    while (host_poll_event(&event)) {
        if (take_mode_key(g, &event)) {
            continue;
        }

        changed = true;

        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
            quick_key_down(g, event.scan_code);
            keys_press(&g->keys, event.scan_code);

            if (g->key_repeat) {
                g->repeat_key = event.scan_code;
                g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
            }

            break;
        case HOST_EVENT_KEY_UP:
            if (g->motion.active && !quick_key_up(g, event.scan_code)) {
                keys_release_after_update(&g->keys, event.scan_code); /* it shows already: it has to happen */
            } else {
                keys_release(&g->keys, event.scan_code);
            }

            if (g->repeat_key == event.scan_code) {
                g->repeat_key = 0;
            }

            break;
        case HOST_EVENT_QUIT:
            game_quit(g);
            break;
        }
    }

    if (repeat_held_key(g)) {
        changed = true;
    }

    return changed;
}

/* One round of a wait. */
static void idle(game_t *g, uint32_t *presented_at_ms)
{
    if (host_time_ms() - *presented_at_ms >= PRESENT_EVERY_MS) {
        motion_hold(g);
        *presented_at_ms = host_time_ms();
    }
    host_sleep_ms(POLL_MS);
    take_events(g);
    run_sound(g);
}

/* The same while things move between two updates. */
static void idle_sliding(game_t *g)
{
    motion_round(g);
    run_sound(g);

    bool changed = take_events(g);

    if (quick_take_steps(g) || changed) {
        motion_keys_changed(g);
    }
}

/* Waits for the next picture of a scene or a level; it is due once is_over says so. */
static void wait_for_update(game_t *g, uint32_t from_ms, uint32_t until_ms, bool (*is_over)(const game_t *g))
{
    uint32_t presented_at_ms = host_time_ms();

    motion_wait_begins(g, until_ms);
    take_events(g);
    run_sound(g);

    if (motion_is_drawing(g)) {
        motion_update_done(g, from_ms);
        idle_sliding(g); /* at least once, even when the next update is already due */
    } else {
        motion_show_page(g);
    }

    while (!is_over(g)) {
        if (motion_is_drawing(g)) {
            idle_sliding(g);
        } else {
            idle(g, &presented_at_ms);
        }
    }
}

/* The original compares single bytes, so an update that meets the counter's wrap-around comes a tick early. */
static bool frame_is_over(const game_t *g)
{
    return abs((int)tick_now() - (int)g->last_tick) >= 2;
}

void wait_frame(game_t *g)
{
    ahead_leave(g);

    if (traced(g)) {
        g->hooks.before_update(g, PLACE_FRAME, g->hooks.context);
        return;
    }

    keys_update_done(&g->keys);
    wait_for_update(g, g->update_ms, g->update_ms + UPDATE_MS, frame_is_over);
    g->update_ms = tick_start_ms();
    g->last_tick = tick_now();
}

void wait_show_page(game_t *g)
{
    ahead_leave(g);
    render_show_page(&g->renderer, g->page);
    wait_frame(g);
}

static bool pass_is_over(const game_t *g)
{
    return (int32_t)(host_time_ms() - g->pass_ms) >= 0;
}

void wait_show_pass(game_t *g)
{
    ahead_leave(g);
    render_show_page(&g->renderer, g->page);
    if (traced(g)) {
        g->hooks.before_update(g, PLACE_PASS, g->hooks.context);
        return;
    }

    uint32_t from_ms = g->pass_ms;

    if (host_time_ms() - from_ms > MAX_LATE_MS) {
        from_ms = host_time_ms();
    }

    g->pass_ms = from_ms + PASS_MS;
    keys_update_done(&g->keys);
    wait_for_update(g, from_ms, g->pass_ms, pass_is_over);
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
    motion_hold(g);
    while (!keys_pending(&g->keys)) {
        idle(g, &presented_at_ms);
    }
    return keys_take(&g->keys);
}

/* Without showing anything. */
static void sleep_until(game_t *g, uint32_t until_ms)
{
    int32_t left;

    take_events(g);
    run_sound(g);

    while ((left = (int32_t)(until_ms - host_time_ms())) > 0) {
        host_sleep_ms(left < POLL_MS ? (unsigned)left : POLL_MS);
        take_events(g);
        run_sound(g);
    }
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

    /* A step presents once, however long the display makes that take, and follows from the one before, not from now. */
    uint32_t now_step = (uint32_t)((uint64_t)host_time_ms() * FADE_STEPS_PER_SECOND / 1000);

    if (now_step - g->fade_step > MAX_LATE_MS * FADE_STEPS_PER_SECOND / 1000) {
        g->fade_step = now_step;
    }

    g->fade_step++;
    sleep_until(g, (uint32_t)(((uint64_t)g->fade_step * 1000 + FADE_STEPS_PER_SECOND - 1) / FADE_STEPS_PER_SECOND));
    colors_set_level(&g->colors, level, first, last);
    motion_hold(g);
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

    g->motion.holds_level = false; /* what comes next is another scene */
}
