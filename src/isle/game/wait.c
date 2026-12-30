#include "isle/game/wait.h"

#include <stdlib.h>

#include "host/host.h"
#include "isle/game/ahead.h"
#include "isle/game/modes.h"
#include "isle/game/motion.h"
#include "isle/game/pick.h"
#include "isle/game/pointer.h"

enum {
    POLL_MS = 5,
    PRESENT_EVERY_MS = 20
};

/* The PC's clock: CLOCK_HZ / 65536 ticks a second. */
#define CLOCK_HZ 1193182u
#define CLOCKS_PER_TICK_MS 65536000u /* 65536 clocks, times 1000 because time comes in milliseconds */

/* Whether the trace runner did the waiting. */
static bool is_traced(game_t *g, game_place_t place)
{
    ahead_leave(g);

    if (g->hooks.step == NULL) {
        return false;
    }

    g->hooks.step(g, place, g->hooks.context);
    return true;
}

/* The BIOS's tick count, low byte. */
static uint8_t tick_now(void)
{
    return (uint8_t)((uint64_t)host_time_ms() * CLOCK_HZ / CLOCKS_PER_TICK_MS);
}

/* ---- events ---- */

static void use_mouse(const game_t *g, host_mouse_mode_t mode)
{
    host_set_mouse_mode(g->mouse.key_control ? HOST_MOUSE_OFF : mode);
}

/* Where the mouse went, as of the last event taken. */
static void follow_mouse(game_t *g, bool has_place)
{
    int x, y;

    if (g->mouse.key_control) {
        return;
    }

    if (has_place) {
        host_mouse_place(&x, &y);
        mouse_put_in_picture(&g->mouse, x, y);
    } else {
        host_take_mouse_motion(&x, &y);

        if (g->in_turn && g->pointer.active) {
            pointer_moved(g, x, y, motion_dragon(g));
        } else {
            mouse_move(&g->mouse, x, y);
        }
    }
}

/* What is under the pointer now is meant, also if the hand moved it since the last picture. */
static void take_pick(game_t *g)
{
    if (g->in_turn) {
        follow_mouse(g, pointer_mouse_mode(g) == HOST_MOUSE_PLACE);
        pick_take(g);
    }
}

static void repeat_held_key(game_t *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == SC_NONE || (int32_t)(now - g->repeat_at_ms) < 0) {
        return;
    }

    keys_repeat(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;

    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: no burst */
    }
}

static void take_key(game_t *g, const host_event_t *event)
{
    /* F5 to F9 are for the modes, and the game knows no codes above 100. */
    if (modes_take_key(g, event) || event->scan_code > LAST_SCAN_CODE) {
        return;
    }

    if (event->type == HOST_EVENT_KEY_UP) {
        if (g->in_turn && modes_is_improved(g)) {
            keys_release_after_turn(&g->keys, event->scan_code);
        } else {
            keys_release(&g->keys, event->scan_code);
        }

        if (g->repeat_key == event->scan_code) {
            g->repeat_key = SC_NONE;
        }

        return;
    }

    keys_press(&g->keys, event->scan_code);

    if (event->scan_code == SC_SPACE || event->scan_code == SC_G) {
        take_pick(g);
    }

    if (g->key_repeat) {
        g->repeat_key = event->scan_code;
        g->repeat_at_ms = host_time_ms() + REPEAT_DELAY_MS;
    }
}

static void take_button(game_t *g, const host_event_t *event, bool has_place)
{
    mouse_button_t button = event->button == HOST_BUTTON_LEFT ? MOUSE_LEFT : MOUSE_RIGHT;

    if (has_place) {
        mouse_put_in_picture(&g->mouse, event->x, event->y);
    }

    if (event->type == HOST_EVENT_BUTTON_DOWN) {
        mouse_press(&g->mouse, button);

        if (button == MOUSE_LEFT) {
            take_pick(g);
        }
    } else {
        mouse_release(&g->mouse, button);
    }
}

/* has_place: the mouse is free, and has a place in the picture. one_button: no more after a button's event. */
static void take_events(game_t *g, bool has_place, bool one_button)
{
    host_event_t event;
    bool done = false;

    while (!done && host_poll_event(&event)) {
        switch (event.type) {
        case HOST_EVENT_KEY_DOWN:
        case HOST_EVENT_KEY_UP:
            take_key(g, &event);
            break;
        case HOST_EVENT_BUTTON_DOWN:
        case HOST_EVENT_BUTTON_UP:
            take_button(g, &event, has_place);
            done = one_button;
            break;
        case HOST_EVENT_QUIT:
            game_quit(g);
            break;
        }
    }

    follow_mouse(g, has_place);
    repeat_held_key(g);
}

/* ---- the clock ---- */

/* The original compares single bytes, so a wait that meets the count's wrap-around ends early. */
static bool is_over(const game_t *g, uint8_t tick, int ticks)
{
    return abs((int)tick - (int)g->last_tick) >= ticks;
}

/* When that will be. */
static uint32_t end_of_wait(const game_t *g, int ticks)
{
    uint64_t tick = (uint64_t)host_time_ms() * CLOCK_HZ / CLOCKS_PER_TICK_MS;

    if (is_over(g, (uint8_t)tick, ticks)) {
        return host_time_ms();
    }

    while (!is_over(g, (uint8_t)tick, ticks)) {
        tick++;
    }

    return (uint32_t)((tick * CLOCKS_PER_TICK_MS + CLOCK_HZ - 1) / CLOCK_HZ);
}

static void wait_ticks(game_t *g, int ticks)
{
    uint32_t presented_at_ms;

    use_mouse(g, HOST_MOUSE_PLACE);
    motion_present_page(g);
    presented_at_ms = host_time_ms();
    take_events(g, true, false);

    while (!is_over(g, tick_now(), ticks)) {
        host_sleep_ms(POLL_MS);
        take_events(g, true, false);

        if (host_time_ms() - presented_at_ms >= PRESENT_EVERY_MS) {
            motion_present_page(g);
            presented_at_ms = host_time_ms();
        }
    }

    g->last_tick = tick_now();
}

/* The events of a turn's wait. A key may switch the mode in the middle of it. */
static void take_turn_events(game_t *g, uint32_t until_ms)
{
    modes_t before = g->modes;

    take_events(g, pointer_mouse_mode(g) == HOST_MOUSE_PLACE, false);

    if (before.original != g->modes.original || before.smooth != g->modes.smooth) {
        use_mouse(g, pointer_mouse_mode(g));
        motion_turn_begins(g, until_ms);
    }
}

static void wait_ticks_of_turn(game_t *g, int ticks)
{
    uint32_t until_ms = end_of_wait(g, ticks);

    use_mouse(g, pointer_mouse_mode(g));
    motion_turn_begins(g, until_ms);
    take_turn_events(g, until_ms);

    /* A slide that goes on keeps the rhythm of its rounds, or a picture would come late. */
    bool has_picture = !g->motion.composed;

    if (has_picture) {
        motion_round(g);
    }

    while (!is_over(g, tick_now(), ticks) || !has_picture) {
        host_sleep_ms(motion_sleep_ms(g));
        take_turn_events(g, until_ms);
        motion_round(g);
        has_picture = true;
    }

    take_turn_events(g, until_ms);
    g->last_tick = tick_now();
}

void wait_speed(game_t *g)
{
    if (!is_traced(g, PLACE_SPEED)) {
        wait_ticks(g, g->game_speed + 1);
    }
}

void wait_turn(game_t *g)
{
    g->in_turn = true;

    if (!is_traced(g, PLACE_SPEED)) {
        wait_ticks_of_turn(g, g->game_speed + 1);
    }

    g->in_turn = false;
}

void wait_two_ticks(game_t *g)
{
    if (!is_traced(g, PLACE_TWO_TICKS)) {
        wait_ticks(g, 2);
    }
}

void wait_tick(game_t *g)
{
    if (!is_traced(g, PLACE_TICK)) {
        wait_ticks(g, 1);
    }
}

void wait_ms(game_t *g, unsigned ms)
{
    uint32_t until_ms = host_time_ms() + ms;
    int32_t left;

    ahead_leave(g);

    if (g->hooks.step != NULL) {
        return;
    }

    /* The place begins with the next choice, which sets the mode. */
    motion_present_page(g);
    take_events(g, false, false);

    while ((left = (int32_t)(until_ms - host_time_ms())) > 0) {
        host_sleep_ms(left < POLL_MS ? (unsigned)left : POLL_MS);
        take_events(g, false, false);
    }
}

/* ---- the player ---- */

void wait_choice(game_t *g)
{
    if (is_traced(g, PLACE_CHOICE)) {
        return;
    }

    use_mouse(g, HOST_MOUSE_PLACE);
    motion_present_page(g);
    host_sleep_ms(POLL_MS);
    take_events(g, true, true);
}

void wait_key_rounds(game_t *g, int rounds)
{
    keys_flush(&g->keys);

    for (; rounds > 0 && !keys_waiting(&g->keys); rounds--) {
        wait_speed(g);
    }

    keys_flush(&g->keys);
}

void wait_key_or_click(game_t *g)
{
    keys_flush(&g->keys);

    while (true) {
        wait_choice(g);

        if (keys_waiting(&g->keys)) {
            keys_read(&g->keys);
            return;
        }

        if (mouse_pressed(&g->mouse, MOUSE_LEFT)) {
            return;
        }
    }
}

uint8_t wait_key(game_t *g)
{
    while (!keys_waiting(&g->keys)) {
        wait_choice(g);
    }

    return keys_read(&g->keys);
}
