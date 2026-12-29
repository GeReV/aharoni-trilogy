#include "isle/game/mouse.h"

#include <string.h>

enum {
    DRIVER_W = 640,
    DRIVER_H = 200,
    CENTER_X = 320,
    CENTER_Y = 96,
    COUNTS_PER_UNIT_Y = 2,
    EDGE = 4,
    LAST_X = 314,
    LAST_Y = 236
};

static int within(int value, int low, int high)
{
    if (value < low) {
        return low;
    }

    return value > high ? high : value;
}

void mouse_init(mouse_t *m, bool present, bool key_control)
{
    memset(m, 0, sizeof *m);
    m->missing = !present;
    m->key_control = key_control || !present;
    mouse_center(m);
}

void mouse_move(mouse_t *m, int counts_x, int counts_y)
{
    int down = m->rest_y + counts_y;

    m->rest_y = (int16_t)(down % COUNTS_PER_UNIT_Y);
    mouse_shift(m, counts_x, down / COUNTS_PER_UNIT_Y);
}

void mouse_shift(mouse_t *m, int dx, int dy)
{
    mouse_put(m, m->x + dx, m->y + dy);
}

void mouse_put(mouse_t *m, int x, int y)
{
    m->x = (int16_t)within(x, 0, DRIVER_W - 1);
    m->y = (int16_t)within(y, 0, DRIVER_H - 1);
}

void mouse_put_in_picture(mouse_t *m, int x, int y)
{
    mouse_put(m, x * 2, (y * 5 + 5) / 6);
}

void mouse_press(mouse_t *m, mouse_button_t button)
{
    m->down[button] = true;
    m->presses[button]++;
    m->press_x[button] = m->x;
    m->press_y[button] = m->y;
}

void mouse_release(mouse_t *m, mouse_button_t button)
{
    m->down[button] = false;
}

void mouse_center(mouse_t *m)
{
    m->x = CENTER_X;
    m->y = CENTER_Y;
}

void mouse_take_motion(mouse_t *m, int16_t *dx, int16_t *dy)
{
    *dx = (int16_t)(m->x - CENTER_X);
    *dy = (int16_t)(m->y - CENTER_Y);
    mouse_center(m);
}

void mouse_place(const mouse_t *m, int *x, int *y)
{
    *x = within(m->x / 2, EDGE, LAST_X);
    *y = within(m->y * 6 / 5, EDGE, LAST_Y);
}

bool mouse_is_down(const mouse_t *m, mouse_button_t button)
{
    return !m->key_control && m->down[button];
}

bool mouse_pressed(mouse_t *m, mouse_button_t button)
{
    if (m->key_control || m->presses[button] == 0) {
        return false;
    }

    m->presses[button] = 0;
    return true;
}
