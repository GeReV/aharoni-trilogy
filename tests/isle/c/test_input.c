/* What the player does on an island, headless and through the real waits. */
#include "isle/game/input.h"

#include "isle/game/object_table.h"
#include "isle/game/reports.h"
#include "isle/game/wait.h"
#include "tests/isle/c/small_game.h"

enum {
    MAP_SIZE = 40,
    X = 200,
    Y = 160,
    MENU_X1 = 16, /* of the window with the buildings */
    UNIT_X1 = 56
};

/* A flat, fertile island with one unit under the pointer. */
static object_t *start(bool with_mouse, object_kind_t kind)
{
    small_game_start(with_mouse);

    for (int i = 0; i < 256; i++) {
        small_assets.tiles.infos[i].terrain = 4;
    }

    g.map.width = g.map.height = MAP_SIZE;
    g.island = 1;
    g.settings.level = 1;
    g.players[OWNER_PLAYER].money = 1000 * DOLLAR;
    g.dragons[OWNER_PLAYER].state = DRAGON_FLYING;
    g.dragons[OWNER_PLAYER].x = X;
    g.dragons[OWNER_PLAYER].y = Y;
    g.pointer_x = X;
    g.pointer_y = Y;
    g.cheat_level = 2;
    mouse_center(&g.mouse);
    wait_turn(&g);
    return unit_new(&g, X, Y, 30, kind, ORDER_NONE, OWNER_PLAYER);
}

/* So long from now; for 5 ms. */
static void click(uint32_t delay_ms)
{
    headless_push_button(HOST_EVENT_BUTTON_DOWN, HOST_BUTTON_LEFT, delay_ms);
    headless_push_button(HOST_EVENT_BUTTON_UP, HOST_BUTTON_LEFT, delay_ms + 5);
}

static void type(scan_code_t key, uint32_t delay_ms)
{
    headless_push(HOST_EVENT_KEY_DOWN, (uint8_t)key, delay_ms);
    headless_push(HOST_EVENT_KEY_UP, (uint8_t)key, delay_ms + 200); /* the game looks once a turn which are down */
}

static void a_turn(void)
{
    wait_turn(&g);
    g.window.x1 = 0;
    input_player(&g);
}

static void a_short_click_opens_one_window(void)
{
    start(true, KIND_SWORDSMEN);
    click(20);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 1500);
    a_turn();
    CHECK(g.window.x1 == UNIT_X1);
    a_turn();
    CHECK(g.window.x1 == 0);
}

static void two_clicks_in_a_turn_are_one(void)
{
    start(true, KIND_SWORDSMEN);
    click(10);
    click(30);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 1500);
    a_turn();
    CHECK(g.window.x1 == UNIT_X1);
    a_turn();
    CHECK(g.window.x1 == 0);
}

/* Attack, Defend, Follow, Go: a click on Go marks the unit, and the next one sends it to the pointer. */
static void a_click_on_a_button_gives_the_order(void)
{
    object_t *o = start(true, KIND_SWORDSMEN);

    click(20);
    headless_push_place(250, 132, 1500);
    click(1510);
    a_turn();
    CHECK(g.mark_kind == 1 && g.marked_unit == object_number(&g, o));
    o->x = X - 60;
    wait_turn(&g); /* the first one after a window does not wait */
    click(20);
    a_turn();
    CHECK(g.mark_kind == 0 && o->order == ORDER_GO && g.window.x1 == 0);
}

static void a_peasant_builds_a_home_by_keys_alone(void)
{
    object_t *o = start(false, KIND_PEASANT);

    type(SC_SPACE, 20);
    type(SC_ENTER, 1700); /* Build */
    type(SC_ENTER, 3700); /* the home */
    a_turn();
    CHECK(g.window.x1 == MENU_X1);
    CHECK(o->order == ORDER_BUILD && o->mode == MODE_BUILDING);

    const object_t *site = object_at(&g, o->extra.unit.site_or_shot);

    CHECK(site->kind == KIND_SITE && site->extra.building.real_kind == KIND_HOME);
}

/* The original divided by zero. */
static void the_map_of_an_island_without_homes(void)
{
    start(false, KIND_PEASANT);
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 1500);
    report_island(&g);
    CHECK(g.window.x1 == MENU_X1 && g.sides[0].count[KIND_HOME - KIND_PEASANT] == 0);
}

/* Whether the dragon spits when B is down for 20 ms between two turns. */
static bool spits_after_a_short_press(bool original)
{
    start(true, KIND_PEASANT);
    g.modes.original = original;
    headless_push(HOST_EVENT_KEY_DOWN, SC_B, 30);
    headless_push(HOST_EVENT_KEY_UP, SC_B, 50);
    a_turn();
    return g.dragons[OWNER_PLAYER].state == DRAGON_SPITTING;
}

static void a_short_press_counts(void)
{
    CHECK(spits_after_a_short_press(false));
    CHECK(!spits_after_a_short_press(true));
}

/* A turn sees it, and then it is up. */
static void a_tapped_key_does_not_stay_down(void)
{
    start(false, KIND_PEASANT);
    g.modes.original = false;
    headless_push(HOST_EVENT_KEY_DOWN, SC_LEFT, 30);
    headless_push(HOST_EVENT_KEY_UP, SC_LEFT, 36);
    wait_turn(&g);
    CHECK(g.keys.down[SC_LEFT]);
    input_player(&g);
    CHECK(g.dragons[OWNER_PLAYER].dir_x == -1);
    wait_turn(&g);
    CHECK(!g.keys.down[SC_LEFT]);
    input_player(&g);
    CHECK(g.dragons[OWNER_PLAYER].dir_x == 0);
}

int main(void)
{
    a_short_press_counts();
    a_tapped_key_does_not_stay_down();
    a_short_click_opens_one_window();
    two_clicks_in_a_turn_are_one();
    a_click_on_a_button_gives_the_order();
    a_peasant_builds_a_home_by_keys_alone();
    the_map_of_an_island_without_homes();
    return check_result();
}
