#include "isle/game/input.h"

enum {
    POINTER_REACH_X = 100, /* how far the pointer can be from the dragon */
    POINTER_REACH_Y = 64
};

static int direction_by_keys(const keys_t *keys, const scan_code_t back[3], const scan_code_t forth[3])
{
    for (int i = 0; i < 3; i++) {
        if (keys->down[back[i]]) {
            return -1;
        }
    }

    for (int i = 0; i < 3; i++) {
        if (keys->down[forth[i]]) {
            return 1;
        }
    }

    return 0;
}

static void steer_by_keys(game_t *g, dragon_t *d)
{
    static const scan_code_t left[3] = {SC_LEFT, SC_HOME, SC_END}, right[3] = {SC_RIGHT, SC_PGUP, SC_PGDN};
    static const scan_code_t up[3] = {SC_UP, SC_HOME, SC_PGUP}, down[3] = {SC_DOWN, SC_END, SC_PGDN};

    d->dir_x = (int16_t)direction_by_keys(&g->keys, left, right);
    d->dir_y = (int16_t)direction_by_keys(&g->keys, up, down);
}

/* Moves the pointer, near the dragon, and returns the direction to it. */
static int16_t move_pointer(int16_t *pointer, int motion, int dragon, int reach)
{
    int place = (int16_t)(*pointer + motion);

    if (place > dragon + reach) {
        place = dragon + reach;
    } else if (place < dragon - reach) {
        place = dragon - reach;
    }

    *pointer = (int16_t)place;
    return (int16_t)((place > dragon) - (place < dragon));
}

void input_steer(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];
    int16_t motion_x, motion_y;

    if (d->state != DRAGON_FLYING) {
        return;
    }

    if (g->mouse.key_control) {
        steer_by_keys(g, d);
        return;
    }

    mouse_take_motion(&g->mouse, &motion_x, &motion_y);
    d->dir_x = move_pointer(&g->pointer_x, motion_x, d->x, POINTER_REACH_X);
    d->dir_y = move_pointer(&g->pointer_y, motion_y, d->y, POINTER_REACH_Y);
}
