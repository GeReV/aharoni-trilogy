#include "isle/game/pointer.h"

#include "isle/game/modes.h"
#include "isle/game/motion.h"

enum {
    REACH_X = 100, /* how far it can be from the dragon in the original game */
    REACH_Y = 64,
    NEAR = 4 /* in the improved game it is still on the dragon */
};

static int within(int value, int middle, int reach)
{
    if (value > middle + reach) {
        return middle + reach;
    }

    return value < middle - reach ? middle - reach : value;
}

host_mouse_mode_t pointer_mouse_mode(const game_t *g)
{
    return modes_is_improved(g) ? HOST_MOUSE_PLACE : HOST_MOUSE_MOTION;
}

void pointer_begin_turn(game_t *g)
{
    pointer_live_t *live = &g->pointer;
    int x, y;

    if (live->active == modes_is_improved(g)) {
        return;
    }

    if (live->active) {
        map_place_t place = motion_pointer(g); /* the original goes on from there */

        live->active = false;
        mouse_center(&g->mouse);
        mouse_shift(&g->mouse, place.x - g->pointer_x, place.y - g->pointer_y);
        return;
    }

    live->active = true;
    host_mouse_place(&x, &y);
    pointer_put(g, x, y);
}

void pointer_put(game_t *g, int x, int y)
{
    g->pointer.x = (int16_t)x;
    g->pointer.y = (int16_t)(y < VIEW_H ? y : VIEW_H - 1); /* below that is the bar */
}

map_place_t pointer_shown(const game_t *g, map_place_t dragon, camera_t camera)
{
    if (!g->pointer.active) {
        return map_place(g->pointer_x, g->pointer_y);
    }

    if (g->mouse.key_control) {
        return dragon;
    }

    return map_place(camera.x + g->pointer.x, camera.y + g->pointer.y);
}

/* From the turn's own view and not the last picture's, so that smooth motion does not change the game. */
void pointer_take_place(game_t *g)
{
    if (g->pointer.active && !g->mouse.key_control) {
        camera_t camera = game_camera(g);

        g->pointer_x = (int16_t)(camera.x + g->pointer.x);
        g->pointer_y = (int16_t)(camera.y + g->pointer.y);
    }
}

/* -1, 0 or 1: which way to go to be there. */
static int16_t way_to(int value, int low, int high)
{
    return (int16_t)((value > high) - (value < low));
}

void pointer_steer(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];
    int16_t dx, dy;

    if (g->pointer.active) {
        /* It rests when the mouse is anywhere on it, from the dragon down to its shadow. */
        pointer_take_place(g);
        d->dir_x = way_to(g->pointer_x, d->x - NEAR, d->x + NEAR);
        d->dir_y = way_to(g->pointer_y, d->y - d->height - NEAR, d->y + NEAR);
        return;
    }

    mouse_take_motion(&g->mouse, &dx, &dy);
    g->pointer_x = (int16_t)within((int16_t)(g->pointer_x + dx), d->x, REACH_X);
    g->pointer_y = (int16_t)within((int16_t)(g->pointer_y + dy), d->y, REACH_Y);
    d->dir_x = way_to(g->pointer_x, d->x, d->x);
    d->dir_y = way_to(g->pointer_y, d->y, d->y);
}
