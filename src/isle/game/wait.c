#include "isle/game/wait.h"

#include <stdlib.h>
#include <string.h>

#include "host/host.h"
#include "isle/game/ahead.h"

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

/* The palette changes from screen to screen: the lightest and the darkest colour of this one. */
static void find_sign_colors(const colors_t *colors, uint8_t *light, uint8_t *dark)
{
    int most = -1, least = 4 * 63;

    for (int i = 0; i < 256; i++) {
        const uint8_t *part = colors->parts[i];
        int sum = part[0] + part[1] + part[2];

        if (sum > most) {
            most = sum;
            *light = (uint8_t)i;
        }

        if (sum < least) {
            least = sum;
            *dark = (uint8_t)i;
        }
    }
}

static void present(const game_t *g)
{
    static uint8_t with_sign[SCREEN_W * SCREEN_H];
    const uint8_t *pixels = render_shown_pixels(&g->renderer);
    uint8_t rgb[256][3];

    colors_to_rgb(&g->colors, rgb);

    if (notice_is_shown(&g->notice, host_time_ms())) {
        uint8_t light = 0, dark = 0;

        find_sign_colors(&g->colors, &light, &dark);
        memcpy(with_sign, pixels, sizeof with_sign);
        notice_paint(&g->notice, with_sign, SCREEN_W / 2, light, dark);
        pixels = with_sign;
    }

    host_present(pixels, (const uint8_t(*)[3])rgb);
}

/* ---- events ---- */

static void use_mouse(const game_t *g, host_mouse_mode_t mode)
{
    host_set_mouse_mode(g->mouse.key_control ? HOST_MOUSE_OFF : mode);
}

/* F5 to F9 are kept for the player's settings, and the game knows no codes above 100. */
static bool is_for_the_game(uint8_t scan_code)
{
    return scan_code <= LAST_SCAN_CODE && (scan_code < SC_F5 || scan_code > SC_F9);
}

static void repeat_held_key(game_t *g)
{
    uint32_t now = host_time_ms();

    if (g->repeat_key == SC_NONE || (int32_t)(now - g->repeat_at_ms) < 0) {
        return;
    }

    keys_press(&g->keys, g->repeat_key);
    g->repeat_at_ms += REPEAT_INTERVAL_MS;

    if ((int32_t)(now - g->repeat_at_ms) >= 0) {
        g->repeat_at_ms = now + REPEAT_INTERVAL_MS; /* far behind: no burst */
    }
}

static void take_key(game_t *g, const host_event_t *event)
{
    if (!is_for_the_game(event->scan_code)) {
        return;
    }

    if (event->type == HOST_EVENT_KEY_UP) {
        keys_release(&g->keys, event->scan_code);

        if (g->repeat_key == event->scan_code) {
            g->repeat_key = SC_NONE;
        }

        return;
    }

    keys_press(&g->keys, event->scan_code);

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
    } else {
        mouse_release(&g->mouse, button);
    }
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
        mouse_move(&g->mouse, x, y);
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
static void wait_ticks(game_t *g, int ticks, host_mouse_mode_t mode)
{
    uint32_t presented_at_ms;

    use_mouse(g, mode);
    present(g);
    presented_at_ms = host_time_ms();
    take_events(g, mode == HOST_MOUSE_PLACE, false);

    while (abs((int)tick_now() - (int)g->last_tick) < ticks) {
        host_sleep_ms(POLL_MS);
        take_events(g, mode == HOST_MOUSE_PLACE, false);

        if (host_time_ms() - presented_at_ms >= PRESENT_EVERY_MS) {
            present(g);
            presented_at_ms = host_time_ms();
        }
    }

    g->last_tick = tick_now();
}

void wait_speed(game_t *g)
{
    if (!is_traced(g, PLACE_SPEED)) {
        wait_ticks(g, g->game_speed + 1, HOST_MOUSE_PLACE);
    }
}

void wait_turn(game_t *g)
{
    if (!is_traced(g, PLACE_SPEED)) {
        wait_ticks(g, g->game_speed + 1, HOST_MOUSE_MOTION);
    }
}

void wait_two_ticks(game_t *g)
{
    if (!is_traced(g, PLACE_TWO_TICKS)) {
        wait_ticks(g, 2, HOST_MOUSE_PLACE);
    }
}

void wait_tick(game_t *g)
{
    if (!is_traced(g, PLACE_TICK)) {
        wait_ticks(g, 1, HOST_MOUSE_PLACE);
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
    present(g);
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
    present(g);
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
