/* The mouse as the original's driver reports it. */
#include "isle/game/mouse.h"
#include "tests/common/check.h"

static mouse_t m;

static bool moved(int dx, int dy)
{
    int16_t x, y;

    mouse_take_motion(&m, &x, &y);
    return x == dx && y == dy;
}

static bool is_at(int x, int y)
{
    int found_x, found_y;

    mouse_place(&m, &found_x, &found_y);
    return found_x == x && found_y == y;
}

static void motion_stops_at_the_edges(void)
{
    mouse_init(&m, true, false);
    CHECK(moved(0, 0));
    mouse_move(&m, 400, 0);
    CHECK(moved(319, 0) && moved(0, 0));
    mouse_move(&m, -400, -1000);
    CHECK(moved(-320, -96));
    mouse_move(&m, 0, 1000);
    CHECK(moved(0, 103));
}

static void two_counts_down_are_a_unit(void)
{
    mouse_init(&m, true, false);
    mouse_move(&m, 10, 10);
    CHECK(moved(10, 5));
    mouse_move(&m, 0, 1);
    CHECK(moved(0, 0));
    mouse_move(&m, 0, 1);
    CHECK(moved(0, 1));
    mouse_move(&m, 0, -3);
    CHECK(moved(0, -1));
    mouse_move(&m, 0, -1);
    CHECK(moved(0, -1));
}

static void presses_count_once(void)
{
    mouse_init(&m, true, false);
    CHECK(!mouse_pressed(&m, MOUSE_LEFT));
    mouse_press(&m, MOUSE_LEFT);
    CHECK(mouse_is_down(&m, MOUSE_LEFT) && !mouse_is_down(&m, MOUSE_RIGHT));
    mouse_release(&m, MOUSE_LEFT);
    mouse_press(&m, MOUSE_LEFT);
    mouse_release(&m, MOUSE_LEFT);
    CHECK(!mouse_is_down(&m, MOUSE_LEFT) && !mouse_pressed(&m, MOUSE_RIGHT));
    CHECK(mouse_pressed(&m, MOUSE_LEFT) && !mouse_pressed(&m, MOUSE_LEFT));
}

static void places_stay_inside_the_picture(void)
{
    mouse_init(&m, true, false);
    CHECK(is_at(160, 115));
    mouse_put(&m, -5, -5);
    CHECK(is_at(4, 4));
    mouse_put(&m, 1000, 1000);
    CHECK(is_at(314, 236));

    for (int x = 4; x <= 314; x++) {
        mouse_put_in_picture(&m, x, 100);
        CHECK(is_at(x, 100));
    }

    for (int y = 4; y <= 236; y++) {
        mouse_put_in_picture(&m, 100, y);
        int found_x, found_y;
        mouse_place(&m, &found_x, &found_y);
        CHECK(found_y == y || (found_y == y + 1 && y % 6 == 5)); /* the driver has fewer rows than the picture */
    }

    mouse_put_in_picture(&m, 0, 0);
    CHECK(is_at(4, 4));
    mouse_put_in_picture(&m, 319, 239);
    CHECK(is_at(314, 236));
}

static void with_the_keyboard_it_says_nothing(void)
{
    mouse_init(&m, true, true);
    CHECK(!m.missing && m.key_control);
    mouse_press(&m, MOUSE_LEFT);
    CHECK(!mouse_pressed(&m, MOUSE_LEFT) && !mouse_is_down(&m, MOUSE_LEFT));
    mouse_init(&m, false, false);
    CHECK(m.missing && m.key_control);
}

int main(void)
{
    motion_stops_at_the_edges();
    two_counts_down_are_a_unit();
    presses_count_once();
    places_stay_inside_the_picture();
    with_the_keyboard_it_says_nothing();
    return check_result();
}
