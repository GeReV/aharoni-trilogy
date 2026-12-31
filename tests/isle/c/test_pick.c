/* A click means what was drawn under the pointer. */
#include "isle/game/pick.h"

#include "isle/game/find.h"
#include "isle/game/modes.h"
#include "isle/game/object_window.h"
#include "isle/game/orders.h"
#include "isle/game/pointer.h"
#include "tests/isle/c/small_island.h"

enum {
    X = 260,
    Y = 280,
    FIRST = 3 /* after the two homes */
};

static object_t *stand(int x, int y)
{
    object_t *o = small_island_walker(x, y, x);

    o->order = ORDER_NONE;
    return o;
}

/* Two units that stand side by side, the first of them under the pointer, and a picture of that on the screen. */
static void start(bool original)
{
    small_island_start();
    g.modes.original = original;
    stand(X, Y);
    stand(X - 24, Y);
    g.pointer_x = X;
    g.pointer_y = Y;
    g.dragons[0].state = DRAGON_WON; /* stays where it is, and the pointer too */
    g.dragons[1].state = DRAGON_BEATEN;
    g.dragons[1].height = 10000;
    headless_push_place(X - g.view_x * 8, Y - g.view_y, 0);
    wait_turn(&g);
}

/* The first walks on, and the other takes its place. */
static void walk_on(void)
{
    g.objects[FIRST].x += 24;
    g.objects[FIRST + 1].x += 24;
}

static void test_what_was_seen(void)
{
    start(false);
    pick_take(&g);
    walk_on();
    pick_t pick = pick_use(&g);

    CHECK(pick.from_picture && pick.x == X && pick.y == Y);
    CHECK(pick_nth(&g, &pick, 1) == FIRST && pick_nth(&g, &pick, 2) == 0);
    pick = pick_use(&g); /* it was used */
    CHECK(!pick.from_picture && pick_nth(&g, &pick, 1) == FIRST + 1);
}

static void test_the_original(void)
{
    start(true);
    pick_take(&g);
    walk_on();
    pick_t pick = pick_use(&g);

    CHECK(!pick.from_picture && pick_nth(&g, &pick, 1) == FIRST + 1);
}

static void test_next(void)
{
    start(false);
    stand(X, Y);
    stand(X, Y);
    wait_turn(&g);
    pick_take(&g);
    walk_on();
    g.objects[FIRST + 2].x += 50;
    pick_t pick = pick_use(&g);

    CHECK(pick_nth(&g, &pick, 1) == FIRST && pick_nth(&g, &pick, 2) == FIRST + 2);
    CHECK(pick_nth(&g, &pick, 3) == FIRST + 3 && pick_nth(&g, &pick, 4) == 0);
}

static void test_what_is_gone(void)
{
    static const object_model_t other = {KIND_PEASANT, 120, X, Y, OWNER_PLAYER, 10, 1, false};

    start(false);
    stand(X, Y);
    stand(X, Y);
    stand(X, Y);
    wait_turn(&g);
    pick_take(&g);
    g.objects[FIRST].kind = KIND_FREE;
    g.objects[FIRST + 2].order = ORDER_TRAIN;
    object_init(&g, FIRST + 3, &other);
    pick_t pick = pick_use(&g);

    CHECK(pick_nth(&g, &pick, 1) == FIRST + 4 && pick_nth(&g, &pick, 2) == 0);
}

static void test_nothing_was_there(void)
{
    start(false);
    g.objects[FIRST].x += 60;
    wait_turn(&g);
    pick_take(&g);
    g.objects[FIRST].x -= 60;
    pick_t pick = pick_use(&g);

    CHECK(pick_nth(&g, &pick, 1) == 0);
    uint32_t before = host_time_ms();

    object_window_run(&g, &pick);
    CHECK(host_time_ms() == before); /* no window */
}

static void test_a_press_in_a_window_is_none(void)
{
    start(false);
    motion_present_page(&g);
    pick_take(&g);
    CHECK(!g.pick.from_picture);
}

static void test_a_marked_unit_goes_to_the_place(void)
{
    start(false);
    g.objects[FIRST].x += 100;
    wait_turn(&g);
    pick_take(&g);
    pick_t pick = pick_use(&g);

    walk_on();
    order_to_point(&g, FIRST + 1, &pick, false);
    CHECK(g.objects[FIRST + 1].order == ORDER_GO);
    CHECK(g.objects[FIRST + 1].dest_x == X && g.objects[FIRST + 1].dest_y == Y);
}

/* ---- through the real waits ---- */

/* A key, or the button, is pressed in the middle of a wait, after which the units walk on. */
static void press_and_turn(uint8_t key, bool original)
{
    start(original);
    g.dragons[0].state = DRAGON_FLYING;
    g.dragons[0].x = X;
    g.dragons[0].y = Y;
    wait_turn(&g);

    if (key != 0) {
        headless_push(HOST_EVENT_KEY_DOWN, key, 40);
        headless_push(HOST_EVENT_KEY_UP, key, 240);
    } else {
        headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, 40);
        headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, 45);
    }

    wait_turn(&g);
    walk_on();
}

static void test_space_g_and_the_button(void)
{
    press_and_turn(SC_G, false);
    input_player(&g);
    CHECK(g.mark_kind == 1 && g.marked_unit == FIRST);

    press_and_turn(SC_G, true);
    input_player(&g);
    CHECK(g.mark_kind == 1 && g.marked_unit == FIRST + 1);

    for (int i = 0; i < 2; i++) {
        press_and_turn(i == 0 ? SC_SPACE : 0, false);
        g.mark_kind = 1; /* so that no window opens */
        g.marked_unit = FIRST + 1;
        g.objects[FIRST].owner = OWNER_COMPUTER;
        input_player(&g);
        CHECK(g.objects[FIRST + 1].order == ORDER_GO_TO && g.objects[FIRST + 1].extra.unit.follow == FIRST);
    }
}

/* ---- in the middle of a slide ---- */

enum {
    WALKERS = 20,
    CHASES = 55
};

static bool is_seen; /* the picture before the press */
static int16_t seen_x[WALKERS];

static void note_places(void)
{
    const view_t *view = motion_shown(&g);

    if (g.pick.from_picture) {
        return;
    }

    is_seen = view != NULL;

    for (int i = 0; is_seen && i < WALKERS; i++) {
        seen_x[i] = view->objects[FIRST + i].x;
    }
}

/* The first walker that was drawn at the place, with the 2 pixels around it that count too; 0: none. */
static int walker_seen_at(int x)
{
    for (int i = 0; i < WALKERS; i++) {
        if (x >= seen_x[i] - 2 && x <= seen_x[i] + 17) {
            return FIRST + i;
        }
    }

    return 0;
}

/* A row of units walks along below the dragon, and the view goes with it. The picture counts, not the turn. */
static void test_walkers_in_a_slide(void)
{
    int others = 0, stale = 0;

    small_island_start();
    g.modes.original = false;
    g.modes.smooth = true;
    g.modes.fps = 60;
    motion_set_frame_rate(&g, 60);

    for (int i = 0; i < WALKERS; i++) {
        object_t *o = small_island_walker(300 + i * 20, 250, 940);

        o->kind = KIND_CAVALRY; /* faster */
        o->image = (int16_t)picture_of(KIND_CAVALRY);
    }

    headless_on_present(note_places);
    small_island_point(260, 0);
    small_island_turn(); /* the view goes to its place */
    small_island_turn();

    for (int i = 0; i < CHASES; i++) {
        uint32_t delay = (uint32_t)(5 + i * 13 % 70);

        headless_push(HOST_EVENT_KEY_DOWN, SC_G, delay);
        headless_push(HOST_EVENT_KEY_UP, SC_G, delay + 6);
        turn_begin(&g);
        motion_settle(&g);
        wait_turn(&g);
        CHECK(is_seen && g.pick.from_picture);

        int expected = walker_seen_at(g.pick.x);

        CHECK(pick_nth(&g, &g.pick, 1) == expected);
        stale += find_at_point(&g, g.pick.x, g.pick.y, 1) != expected;
        turn_finish(&g);
        others += find_at_point(&g, g.pick.x, g.pick.y, 1) != expected;
        g.mark_kind = 0;
        input_player(&g);
        CHECK((g.mark_kind == 1 ? g.marked_unit : 0) == expected);
        g.mark_kind = 0;
    }

    headless_on_present(NULL);
    CHECK(stale > 0 && others > 0); /* neither this turn's places nor the next one's would do */
}

int main(void)
{
    test_what_was_seen();
    test_the_original();
    test_next();
    test_what_is_gone();
    test_nothing_was_there();
    test_a_press_in_a_window_is_none();
    test_a_marked_unit_goes_to_the_place();
    test_space_g_and_the_button();
    test_walkers_in_a_slide();
    return check_result();
}
