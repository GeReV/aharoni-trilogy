/* The pointer over an island: where the mouse is in the window, and what the turn is told. */
#include "isle/game/pointer.h"

#include "isle/game/modes.h"
#include "tests/isle/c/small_island.h"

static const map_place_t dragon = {240, 256}; /* as drawn */

static void start(bool original)
{
    small_island_start();
    g.modes.original = original;
    pointer_begin_turn(&g);
}

static bool is_at(int x, int y)
{
    map_place_t place = pointer_shown(&g, dragon, game_camera(&g));

    return place.x == x && place.y == y;
}

static void test_it_is_where_the_mouse_is(void)
{
    static const camera_t further = {90, 163};

    start(false);
    CHECK(pointer_mouse_mode(&g) == HOST_MOUSE_PLACE);
    pointer_put(&g, 0, 0);
    CHECK(is_at(80, 160));
    pointer_put(&g, 319, 150); /* further from the dragon than in the original */
    CHECK(is_at(399, 310));
    CHECK(g.pointer_x == 240 && g.pointer_y == 256); /* these change at the turns */

    map_place_t place = pointer_shown(&g, dragon, further); /* the view goes on below it */

    CHECK(place.x == 409 && place.y == 313);
    pointer_put(&g, 10, 239); /* on the bar */
    CHECK(is_at(90, 160 + VIEW_H - 1));
}

static void test_the_turn_gets_the_place_shown(void)
{
    static const dragon_state_t states[] = {DRAGON_RISING, DRAGON_FLYING, DRAGON_FIGHTING, DRAGON_THROWN};

    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        start(false);
        g.dragons[0].state = (uint8_t)states[i];
        pointer_put(&g, 200, 20);
        pointer_take_place(&g);
        CHECK(g.pointer_x == 280 && g.pointer_y == 180);
    }

    pointer_steer(&g);
    CHECK(g.dragons[0].dir_x == 1 && g.dragons[0].dir_y == -1);
    pointer_put(&g, 0, 199);
    pointer_steer(&g);
    CHECK(g.dragons[0].dir_x == -1 && g.dragons[0].dir_y == 1);
}

/* On the dragon, 40 pixels above its shadow, down to the shadow, and 4 pixels around. */
static void test_it_rests_below_the_mouse(void)
{
    static const struct {
        int x, y, dir_x, dir_y;
    } cases[] = {{160, 96, 0, 0}, {164, 100, 0, 0}, {156, 52, 0, 0},  {160, 75, 0, 0},
                 {165, 96, 1, 0}, {155, 96, -1, 0}, {160, 51, 0, -1}, {160, 101, 0, 1}};

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        start(false);
        pointer_put(&g, cases[i].x, cases[i].y);
        pointer_steer(&g);
        CHECK(g.dragons[0].dir_x == cases[i].dir_x && g.dragons[0].dir_y == cases[i].dir_y);
        CHECK(g.pointer_x == 80 + cases[i].x && g.pointer_y == 160 + cases[i].y);
    }
}

static void test_with_the_keyboard_it_is_on_the_dragon(void)
{
    static const map_place_t drawn = {233, 251};

    start(false);
    pointer_put(&g, 10, 10);
    g.mouse.key_control = true;
    map_place_t place = pointer_shown(&g, drawn, game_camera(&g));

    CHECK(place.x == 233 && place.y == 251);
}

/* The original goes on from the place that was seen. */
static void test_changing_to_the_original_moves_nothing(void)
{
    start(false);
    pointer_put(&g, 180, 116);
    g.modes.original = true;
    pointer_begin_turn(&g);
    CHECK(!g.pointer.active);
    mouse_move(&g.mouse, 10, 10);
    pointer_steer(&g);
    CHECK(g.pointer_x == 270 && g.pointer_y == 281 && g.dragons[0].x == 240 && g.dragons[0].y == 256);
}

static void test_the_original(void)
{
    start(true);
    CHECK(pointer_mouse_mode(&g) == HOST_MOUSE_MOTION);
    mouse_move(&g.mouse, 40, 40);
    CHECK(is_at(240, 256));
    pointer_steer(&g);
    CHECK(g.pointer_x == 280 && g.pointer_y == 276 && g.dragons[0].dir_x == 1 && g.dragons[0].dir_y == 1);
    mouse_move(&g.mouse, 300, 0);
    pointer_steer(&g);
    CHECK(g.pointer_x == 340); /* no further than 100 from the dragon */
}

/* ---- through the real waits ---- */

static int wrong_places, pictures;
static int mouse_x, mouse_y;

static void look(void)
{
    const view_t *view = motion_shown(&g);
    map_place_t place = motion_pointer(&g);

    if (view != NULL) {
        pictures++;
        wrong_places += place.x - view->camera.x != mouse_x || place.y - view->camera.y != mouse_y ? 1 : 0;
    }
}

static void fly(int x, int turns)
{
    small_island_point(x, 0);

    for (int i = 0; i < turns; i++) {
        small_island_turn();
        mouse_x = x;
        mouse_y = 114;
        headless_on_present(look);
    }

    headless_on_present(NULL);
}

/* The mouse stands at the window's edge, or has left it there: the dragon flies on, and the view with it. */
static void test_the_edge_of_the_window(void)
{
    small_island_start();
    g.modes.original = false;
    g.modes.smooth = true;
    wrong_places = pictures = 0;
    fly(319, 20);
    CHECK(g.dragons[0].x == 240 + 19 * 8 && g.dragons[0].y == 256);
    fly(0, 30);
    CHECK(g.dragons[0].x < 240 && g.dragons[0].y == 256);
    CHECK(pictures > 100 && wrong_places == 0);
}

/* Smooth motion is not part of the rules. */
static void test_smooth_or_not_is_the_same_game(void)
{
    static const int16_t places[][2] = {{319, 10}, {200, 190}, {3, 70}, {160, 90}, {240, 0}, {171, 239}};
    int16_t ways[2][48][4];

    for (int smooth = 0; smooth < 2; smooth++) {
        small_island_start();
        g.modes.original = false;
        g.modes.smooth = smooth == 1;

        for (int i = 0; i < 48; i++) {
            if (i % 8 == 0) {
                headless_push_place(places[i / 8][0], places[i / 8][1], 40);
            }

            small_island_turn();
            ways[smooth][i][0] = g.dragons[0].x;
            ways[smooth][i][1] = g.dragons[0].y;
            ways[smooth][i][2] = g.pointer_x;
            ways[smooth][i][3] = g.pointer_y;
        }
    }

    CHECK(memcmp(ways[0], ways[1], sizeof ways[0]) == 0);
}

/* The mouse is moved in a window, which a click opens; then the pointer is where it was left. */
static void test_after_a_window(void)
{
    small_island_start();
    g.modes.original = false;
    small_island_turn();
    int x = 270 - g.view_x * 8, y = 260 - g.view_y;

    small_island_walker(265, 256, 265)->order = ORDER_NONE;
    headless_push_place(x, y, 10);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 20);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 30);
    small_island_turn();
    headless_push_place(20, 30, 600);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 2000);
    headless_push(HOST_EVENT_KEY_UP, SC_ESC, 2010);
    uint32_t before = host_time_ms();

    small_island_turn();
    CHECK(host_time_ms() - before > 1500); /* there was one */
    map_place_t place = motion_pointer(&g);
    const view_t *view = motion_shown(&g);

    CHECK(view != NULL && place.x - view->camera.x == 20 && place.y - view->camera.y == 30);
}

static void test_what_the_mouse_reports(void)
{
    small_island_start();
    g.modes.original = false;
    small_island_turn();
    CHECK(headless_mouse_mode() == HOST_MOUSE_PLACE); /* nothing holds it in the window */
    headless_push(HOST_EVENT_KEY_DOWN, SC_F9, 30);
    headless_push_motion(24, 0, 60); /* already counts */
    small_island_turn();
    CHECK(g.modes.original && headless_mouse_mode() == HOST_MOUSE_MOTION);
    int before = g.pointer_x;

    small_island_turn();
    CHECK(g.pointer_x == before + 24);
}

int main(void)
{
    test_it_is_where_the_mouse_is();
    test_the_turn_gets_the_place_shown();
    test_it_rests_below_the_mouse();
    test_with_the_keyboard_it_is_on_the_dragon();
    test_changing_to_the_original_moves_nothing();
    test_the_original();
    test_the_edge_of_the_window();
    test_smooth_or_not_is_the_same_game();
    test_after_a_window();
    test_what_the_mouse_reports();
    return check_result();
}
