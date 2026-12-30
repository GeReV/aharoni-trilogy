/* The pointer over an island: how the hand moves it, and what the turn is told. */
#include "isle/game/pointer.h"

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
    map_place_t place = pointer_shown(&g, dragon);

    return place.x == x && place.y == y;
}

static void test_the_hand_moves_it(void)
{
    start(false);
    CHECK(pointer_mouse_mode(&g) == HOST_MOUSE_MOTION);
    CHECK(is_at(240, 256));
    pointer_moved(&g, 40, 40, dragon);
    CHECK(is_at(260, 276));
    pointer_moved(&g, 1, -1, dragon);
    pointer_moved(&g, 1, -1, dragon);
    CHECK(is_at(261, 275));
    CHECK(g.pointer_x == 240 && g.pointer_y == 256);

    pointer_moved(&g, 1, 0, dragon);
    pointer_steer(&g);
    pointer_begin_turn(&g);
    pointer_moved(&g, 1, 0, dragon);
    CHECK(is_at(262, 275)); /* the single one was kept over the turn */
}

static void test_it_stays_near_the_dragon(void)
{
    start(false);
    pointer_moved(&g, 5000, 5000, dragon);
    CHECK(is_at(340, 320));
    pointer_moved(&g, -2, -2, dragon);
    CHECK(is_at(339, 319));
    pointer_moved(&g, -5000, -5000, dragon);
    CHECK(is_at(140, 192));
    pointer_moved(&g, 2, 2, dragon);
    CHECK(is_at(141, 193));
}

static void test_it_stands_when_the_dragon_does_not_fly(void)
{
    static const dragon_state_t states[] = {DRAGON_RISING, DRAGON_BEATEN, DRAGON_FIGHTING, DRAGON_SPITTING,
                                            DRAGON_THROWN};

    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        start(false);
        pointer_moved(&g, 20, 0, dragon);
        g.dragons[0].state = (uint8_t)states[i];
        pointer_moved(&g, 40, 40, dragon);
        CHECK(is_at(250, 256));
        g.dragons[0].state = DRAGON_FLYING;
        CHECK(is_at(250, 256));
    }
}

static void test_the_turn_gets_the_place_shown(void)
{
    start(false);
    pointer_moved(&g, 40, -40, dragon);
    pointer_steer(&g);
    CHECK(g.pointer_x == 260 && g.pointer_y == 236 && g.dragons[0].dir_x == 1 && g.dragons[0].dir_y == -1);

    g.dragons[0].x = 260;
    g.dragons[0].y = 100; /* it was thrown away: the pointer comes along */
    pointer_steer(&g);
    CHECK(g.pointer_x == 260 && g.pointer_y == 164 && g.dragons[0].dir_x == 0 && g.dragons[0].dir_y == 1);
}

static void test_with_the_keyboard_it_is_on_the_dragon(void)
{
    static const map_place_t drawn = {233, 251};

    start(false);
    g.mouse.key_control = true;
    map_place_t place = pointer_shown(&g, drawn);

    CHECK(place.x == 233 && place.y == 251);
}

static void test_changing_the_mode_moves_nothing(void)
{
    start(false);
    pointer_moved(&g, 40, 40, dragon);
    g.modes.original = true;
    pointer_begin_turn(&g);
    CHECK(!g.pointer.active);
    mouse_move(&g.mouse, 10, 10);
    pointer_steer(&g);
    CHECK(g.pointer_x == 270 && g.pointer_y == 281 && g.dragons[0].x == 240 && g.dragons[0].y == 256);

    pointer_begin_turn(&g);
    mouse_move(&g.mouse, 10, 10);
    g.modes.original = false;
    pointer_begin_turn(&g);
    CHECK(is_at(280, 286));
    pointer_steer(&g);
    CHECK(g.pointer_x == 280 && g.pointer_y == 286);
}

static void test_the_original(void)
{
    start(true);
    mouse_move(&g.mouse, 40, 40);
    CHECK(is_at(240, 256));
    pointer_steer(&g);
    CHECK(g.pointer_x == 280 && g.pointer_y == 276 && g.dragons[0].dir_x == 1 && g.dragons[0].dir_y == 1);
}

/* The mouse is moved in a window, which a click opens. */
static void test_after_a_window(void)
{
    small_island_start();
    g.modes.original = false;
    small_island_turn();
    small_island_walker(270, 256, 270)->order = ORDER_NONE;
    headless_push_motion(60, 0, 10);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 20);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 30);
    small_island_turn();
    CHECK(pointer_shown(&g, dragon).x == 270);
    headless_push_place(20, 20, 600);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 2000);
    headless_push(HOST_EVENT_KEY_UP, SC_ESC, 2010);
    uint32_t before = host_time_ms();

    small_island_turn();
    CHECK(host_time_ms() - before > 1500); /* there was one */
    CHECK(g.pointer_x == 270 && g.pointer_y == 256);
    small_island_turn();
    CHECK(g.pointer_x == 270 && g.pointer_y == 256);
}

int main(void)
{
    test_the_hand_moves_it();
    test_it_stays_near_the_dragon();
    test_it_stands_when_the_dragon_does_not_fly();
    test_the_turn_gets_the_place_shown();
    test_with_the_keyboard_it_is_on_the_dragon();
    test_changing_the_mode_moves_nothing();
    test_the_original();
    test_after_a_window();
    return check_result();
}
