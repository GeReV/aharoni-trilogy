/* Choosing an area with the mouse and with the keyboard. */
#include "isle/game/choice.h"
#include "tests/isle/c/small_game.h"

/* Three buttons: A above B, and C in another column, a little below A. */
static void start(bool with_mouse)
{
    small_game_start(with_mouse);
    g.images.map[IMAGE_POINTER].view.width = 12;
    g.images.map[IMAGE_POINTER].view.height = 11;
    choice_clear(&g);
    choice_add(&g, 50, 50, 89, 59, SC_A);
    choice_add(&g, 50, 100, 89, 109, SC_B);
    choice_add(&g, 150, 60, 189, 69, SC_D);
}

static uint8_t click_at(int x, int y)
{
    headless_push_place(x, y, 10);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 0);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 0);
    headless_push_place(5, 5, 0); /* the pointer goes on at once */
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 500);
    return choice_wait(&g, 1);
}

static uint8_t clicking(int x, int y)
{
    start(true);
    return click_at(x, y);
}

static void by_mouse(void)
{
    CHECK(clicking(60, 54) == SC_A);
    CHECK(clicking(60, 104) == SC_B);
    CHECK(clicking(160, 64) == SC_D);
    CHECK(clicking(120, 54) == SC_ESC);
    CHECK(clicking(5, 230) == SC_ESC);
}

/* A width of 40 gives 41 columns that count. */
static void edges_belong_to_the_area(void)
{
    CHECK(clicking(50, 54) == SC_A && clicking(49, 54) == SC_ESC);
    CHECK(clicking(90, 54) == SC_A && clicking(91, 54) == SC_ESC);
    CHECK(clicking(60, 50) == SC_A && clicking(60, 49) == SC_ESC);
    CHECK(clicking(60, 60) == SC_A && clicking(60, 61) == SC_ESC);
}

static void of_two_areas_the_last_wins(void)
{
    start(true);
    choice_add(&g, 40, 40, 100, 70, SC_G);
    CHECK(click_at(60, 54) == SC_G);
}

static void a_press_outside_is_forgotten(void)
{
    start(true);
    headless_push_place(120, 54, 10);
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 0);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 0);
    headless_push_place(60, 54, 50); /* over A, but not pressed */
    headless_push(HOST_EVENT_KEY_DOWN, SC_SPACE, 100);
    CHECK(choice_wait(&g, 1) == SC_SPACE);
    CHECK(!mouse_pressed(&g.mouse, MOUSE_LEFT) && g.mouse.x == 320 && g.mouse.y == 96);
}

static void other_ways_out(void)
{
    start(true);
    headless_push(HOST_EVENT_KEY_DOWN, SC_A, 10); /* letters do nothing with the mouse */
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_RIGHT, 100);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_RIGHT, 0);
    CHECK(choice_wait(&g, 1) == 0 && !mouse_pressed(&g.mouse, MOUSE_RIGHT));
}

static bool pages_are_equal(void)
{
    return memcmp(g.renderer.pages[0], g.renderer.pages[1], sizeof g.renderer.pages[0]) == 0;
}

static void the_page_comes_back(void)
{
    start(true);
    memset(g.renderer.pages[0], 77, sizeof g.renderer.pages[0]);
    headless_push_place(100, 100, 10);
    headless_push_place(319, 239, 50);
    headless_push_place(0, 0, 50);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 50);
    CHECK(choice_wait(&g, 1) == SC_ESC && pages_are_equal() && g.renderer.pages[0][5000] == 77);
}

static uint8_t typing(const uint8_t *codes, int count)
{
    for (int i = 0; i < count; i++) {
        headless_push(HOST_EVENT_KEY_DOWN, codes[i], 20);
    }

    return choice_wait(&g, 1);
}

static void by_keyboard(void)
{
    static const uint8_t down[] = {SC_DOWN, SC_ENTER}, right[] = {SC_RIGHT, SC_RIGHT, SC_RIGHT, SC_SPACE};
    static const uint8_t around[] = {SC_DOWN, SC_UP, SC_UP, SC_LEFT, SC_ENTER},
                         last_up[] = {SC_RIGHT, SC_RIGHT, SC_UP, SC_ENTER};
    static const uint8_t last_down[] = {SC_RIGHT, SC_RIGHT, SC_DOWN, SC_ENTER}, out[] = {SC_G, SC_DOWN, SC_ESC};

    start(false);
    CHECK(typing(down, 2) == SC_B && pages_are_equal()); /* C is nearer, but in another column */
    CHECK(typing(right, 4) == SC_D);
    CHECK(typing(around, 5) == SC_A);
    CHECK(typing(last_up, 4) == SC_A);
    CHECK(typing(last_down, 4) == SC_B);
    CHECK(typing(out, 3) == SC_ESC);
}

static void without_areas_any_key_gives_0(void)
{
    static const uint8_t any[] = {SC_G};

    start(false);
    choice_clear(&g);
    keys_press(&g.keys, SC_ESC); /* forgotten */
    CHECK(typing(any, 1) == 0 && !keys_waiting(&g.keys));
}

static void more_areas_than_there_is_room_for(void)
{
    start(false);

    for (int i = 0; i < 50; i++) {
        choice_add(&g, 10, 10, 20, 20, SC_G);
    }

    CHECK(g.area_count == MAX_AREAS);
}

int main(void)
{
    by_mouse();
    edges_belong_to_the_area();
    of_two_areas_the_last_wins();
    a_press_outside_is_forgotten();
    other_ways_out();
    the_page_comes_back();
    by_keyboard();
    without_areas_any_key_gives_0();
    more_areas_than_there_is_room_for();
    return check_result();
}
