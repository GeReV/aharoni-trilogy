#include "host/dos/mouse_dos.h"

#include <i86.h>
#include <string.h>

#include "host/dos/mouse_events.h"
#include "host/dos/timer_dos.h"

enum {
    MOUSE_DRIVER = 0x33,
    THERE_IS_ONE = 0xFFFF,

    /* The driver's places are half pixels, and so are its counts at this speed: 8 of them for 8 places. */
    PLACES_W = 640,
    PLACES_H = 480,
    COUNTS = 8
};

typedef enum driver_function {
    DRIVER_RESET = 0x00,
    DRIVER_PLACE = 0x03,
    DRIVER_PUT = 0x04,
    DRIVER_PRESSES = 0x05,
    DRIVER_RELEASES = 0x06,
    DRIVER_RANGE_ACROSS = 0x07,
    DRIVER_RANGE_DOWN = 0x08,
    DRIVER_MOTION = 0x0B,
    DRIVER_SPEED = 0x0F
} driver_function_t;

static bool looked, has_mouse;
static host_mouse_mode_t mode = HOST_MOUSE_OFF;
static mouse_events_t waiting;
static uint32_t asked_at_ms;
static int place_x, place_y; /* as of the last event taken */
static int asked_x, asked_y; /* as of the last question */
static int moved_x, moved_y;

static union REGS call(driver_function_t function, int bx, int cx, int dx)
{
    union REGS regs;

    memset(&regs, 0, sizeof regs);
    regs.w.ax = (unsigned short)function;
    regs.w.bx = (unsigned short)bx;
    regs.w.cx = (unsigned short)cx;
    regs.w.dx = (unsigned short)dx;
    int386(MOUSE_DRIVER, &regs, &regs);
    return regs;
}

/* The driver is asked: what an unused interrupt points to can look like one. */
bool host_has_mouse(void)
{
    if (!looked) {
        const uint32_t vector = *(volatile uint32_t *)(MOUSE_DRIVER * 4);

        looked = true;
        has_mouse = vector != 0 && call(DRIVER_RESET, 0, 0, 0).w.ax == THERE_IS_ONE;
    }

    return has_mouse;
}

static void ask_place(void)
{
    union REGS regs = call(DRIVER_PLACE, 0, 0, 0);

    asked_x = (int16_t)regs.w.cx / 2;
    asked_y = (int16_t)regs.w.dx / 2;
}

static void ask_motion(void)
{
    union REGS regs = call(DRIVER_MOTION, 0, 0, 0);

    moved_x += (int16_t)regs.w.cx;
    moved_y += (int16_t)regs.w.dx;
}

static void ask_button(host_button_t button)
{
    mouse_report_t report;
    union REGS regs = call(DRIVER_PRESSES, button, 0, 0);

    report.presses = regs.w.bx;
    report.x = (int16_t)((int16_t)regs.w.cx / 2);
    report.y = (int16_t)((int16_t)regs.w.dx / 2);
    regs = call(DRIVER_RELEASES, button, 0, 0);
    report.releases = regs.w.bx;
    report.release_x = (int16_t)((int16_t)regs.w.cx / 2);
    report.release_y = (int16_t)((int16_t)regs.w.dx / 2);
    report.down = (regs.w.ax >> button & 1) != 0;
    mouse_events_report(&waiting, button, &report);
}

static void ask(void)
{
    ask_button(HOST_BUTTON_LEFT);
    ask_button(HOST_BUTTON_RIGHT);

    if (mode == HOST_MOUSE_PLACE) {
        ask_place();
    } else {
        ask_motion();
    }
}

/* What the mouse did while it was off counts for nothing. From one mode to another only its motion is forgotten: a button
 * that is held stays so, or it would seem to be pressed again. */
void host_set_mouse_mode(host_mouse_mode_t new_mode)
{
    if (new_mode == mode || !host_has_mouse()) {
        return;
    }

    bool was_off = mode == HOST_MOUSE_OFF;

    mode = new_mode;

    if (mode == HOST_MOUSE_PLACE) {
        call(DRIVER_RANGE_ACROSS, 0, 0, PLACES_W - 1);
        call(DRIVER_RANGE_DOWN, 0, 0, PLACES_H - 1);
        call(DRIVER_SPEED, 0, COUNTS, COUNTS);
        call(DRIVER_PUT, 0, PLACES_W / 2, PLACES_H / 2);
    }

    if (mode != HOST_MOUSE_OFF) {
        ask();
        ask_motion();
    }

    if (was_off) {
        mouse_events_begin(&waiting, call(DRIVER_PLACE, 0, 0, 0).w.bx);
    }

    place_x = asked_x;
    place_y = asked_y;
    moved_x = moved_y = 0;
}

void host_take_mouse_motion(int *dx, int *dy)
{
    *dx = moved_x;
    *dy = moved_y;
    moved_x = moved_y = 0;
}

void host_mouse_place(int *x, int *y)
{
    *x = place_x;
    *y = place_y;
}

bool mouse_dos_take(host_event_t *event)
{
    if (mode == HOST_MOUSE_OFF) {
        return false;
    }

    bool has_event = mouse_events_take(&waiting, event);

    if (!has_event && timer_dos_ms() != asked_at_ms) {
        asked_at_ms = timer_dos_ms();
        ask();
        has_event = mouse_events_take(&waiting, event);
    }

    /* A click counts where it was made, also if the hand has moved on since. */
    place_x = has_event ? event->x : asked_x;
    place_y = has_event ? event->y : asked_y;
    return has_event;
}

void mouse_dos_stop(void)
{
    if (has_mouse) {
        call(DRIVER_RESET, 0, 0, 0);
    }

    looked = has_mouse = false;
    mode = HOST_MOUSE_OFF;
}
