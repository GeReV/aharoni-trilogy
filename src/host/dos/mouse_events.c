#include "host/dos/mouse_events.h"

#include <string.h>

enum {
    MOST_CLICKS = MOUSE_RING_SIZE / MOUSE_BUTTONS / 2 /* at once: no hand is faster */
};

void mouse_events_begin(mouse_events_t *m, unsigned held)
{
    memset(m, 0, sizeof *m);

    for (int i = 0; i < MOUSE_BUTTONS; i++) {
        m->buttons[i].down = (held >> i & 1) != 0;
    }
}

static void count(mouse_button_state_t *state, const mouse_report_t *report)
{
    state->presses += report->presses;
    state->releases += report->releases;

    int most = state->presses > state->releases ? state->presses : state->releases;

    if (most > MOST_CLICKS) { /* as many of both are left out, so that the last event stays */
        int left_out = most - MOST_CLICKS;

        state->presses = state->presses > left_out ? state->presses - left_out : 0;
        state->releases = state->releases > left_out ? state->releases - left_out : 0;
    }
}

/* A count that is missing or left over comes right with the next report; if that says nothing either, the driver has
 * miscounted, and what it says of the button now is right. */
static void correct(mouse_button_state_t *state, const mouse_report_t *report)
{
    bool is_quiet = report->presses == 0 && report->releases == 0;
    bool fits = report->down == state->down && state->presses == 0 && state->releases == 0;
    bool doubted = state->doubted;

    state->doubted = is_quiet && !fits;

    if (doubted && state->doubted) {
        state->presses = report->down && !state->down ? 1 : 0;
        state->releases = !report->down && state->down ? 1 : 0;
        state->doubted = false;
    }
}

static void add(mouse_events_t *m, host_button_t button, const mouse_report_t *report)
{
    host_event_t *event = &m->events[m->added % MOUSE_RING_SIZE];
    bool down = m->buttons[button].down;

    memset(event, 0, sizeof *event);
    event->type = down ? HOST_EVENT_BUTTON_DOWN : HOST_EVENT_BUTTON_UP;
    event->button = (uint8_t)button;
    event->x = (int16_t)(down ? report->x : report->release_x);
    event->y = (int16_t)(down ? report->y : report->release_y);
    m->added++;
}

void mouse_events_report(mouse_events_t *m, host_button_t button, const mouse_report_t *report)
{
    mouse_button_state_t *state = &m->buttons[button];

    count(state, report);
    correct(state, report);

    while (m->added - m->taken < MOUSE_RING_SIZE) {
        int *left = state->down ? &state->releases : &state->presses;

        if (*left == 0) {
            return;
        }

        (*left)--;
        state->down = !state->down;
        add(m, button, report);
    }
}

bool mouse_events_take(mouse_events_t *m, host_event_t *event)
{
    if (m->taken == m->added) {
        return false;
    }

    *event = m->events[m->taken % MOUSE_RING_SIZE];
    m->taken++;
    return true;
}
