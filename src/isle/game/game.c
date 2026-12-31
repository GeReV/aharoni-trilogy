#include "isle/game/game.h"

#include <stdlib.h>

#include "common/random.h"
#include "host/host.h"
#include "isle/game/ahead.h"

void game_quit(game_t *g)
{
    ahead_leave(g);
    sound_close(g);
    images_free(&g->images);
    host_set_mouse_mode(HOST_MOUSE_OFF);
    host_shutdown();
    exit(0);
}

void game_fail(game_t *g, const char *message)
{
    ahead_leave(g);
    sound_close(g);
    images_free(&g->images);
    host_set_mouse_mode(HOST_MOUSE_OFF);
    host_shutdown();
    host_show_error(message);
    exit(1);
}

int game_random(game_t *g, int limit)
{
    return random_below(&g->random_seed, (uint16_t)limit);
}

map_place_t map_place(int x, int y)
{
    map_place_t place;

    place.x = (int16_t)x;
    place.y = (int16_t)y;
    return place;
}

camera_t game_camera(const game_t *g)
{
    camera_t camera;

    camera.x = g->view_x * 8;
    camera.y = g->view_y;
    return camera;
}
