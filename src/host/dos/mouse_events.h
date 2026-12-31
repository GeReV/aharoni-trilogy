/* mouse_events.h: from what a mouse driver counts to button events. Plain C, so that it is tested on any machine. */
#ifndef HOST_DOS_MOUSE_EVENTS_H
#define HOST_DOS_MOUSE_EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "host/host.h"

enum {
    MOUSE_RING_SIZE = 32,
    MOUSE_BUTTONS = 2
};

/* What the driver says of one button. */
typedef struct mouse_report {
    bool down; /* now */
    int presses, releases; /* since the last question */
    int16_t x, y; /* of the last press, in the picture */
    int16_t release_x, release_y;
} mouse_report_t;

typedef struct mouse_button_state {
    bool down; /* as the events say */
    int presses, releases; /* counted, but not in an event yet */
    bool doubted; /* the last report counted nothing, and did not fit */
} mouse_button_state_t;

/* All zero to begin with. */
typedef struct mouse_events {
    mouse_button_state_t buttons[MOUSE_BUTTONS];
    host_event_t events[MOUSE_RING_SIZE];
    unsigned taken, added; /* ever */
} mouse_events_t;

/* Nothing waits. held: a bit for each button that is down now; there is no event for that, only for its release. */
void mouse_events_begin(mouse_events_t *m, unsigned held);

/* Presses and releases come out in turns, a click for each. The counts may come from questions one after the other: what
 * happens between them is told with the next report. */
void mouse_events_report(mouse_events_t *m, host_button_t button, const mouse_report_t *report);

/* Takes the next event; false when there is none. */
bool mouse_events_take(mouse_events_t *m, host_event_t *event);

#endif
