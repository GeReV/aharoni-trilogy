/* The next turn, worked out on a copy. */
#include "isle/game/ahead.h"
#include "isle/game/object_table.h"
#include "isle/game/tables.h"
#include "tests/isle/c/small_game.h"

static view_t next, again;
static game_t before;
static int calls;

static void count_call(game_t *game, sound_call_t call, int a, int b, int c, void *context)
{
    (void)game;
    (void)call;
    (void)a;
    (void)b;
    (void)c;
    (void)context;
    calls++;
}

/* Grass, a home and a peasant for each side, both dragons in the air. */
static void start(void)
{
    small_game_start(true);
    g.map.width = 60;
    g.map.height = 40;
    memset(g.map.cells, 0x60, sizeof g.map.cells);

    for (int i = 0; i < 256; i++) {
        small_assets.tiles.infos[i].terrain = 3;
    }

    g.view_x = 10;
    g.view_y = 160;
    g.detail_level = 3;
    g.island = 1;
    g.settings.level = 1;
    g.turn = 100;
    g.hooks.call = count_call;
    calls = 0;

    for (int side = 0; side < SIDES; side++) {
        building_new(&g, 100 + 700 * side, 300, KIND_HOME, side);
        g.players[side].money = 500 * DOLLAR;
        g.sides[side].home_x = g.dragons[side].x = (int16_t)(100 + 700 * side);
        g.sides[side].home_y = g.dragons[side].y = 300;
        g.sides[side].grow_limit = 1000;
        g.dragons[side].state = DRAGON_FLYING;
        g.dragons[side].height = 40;
    }

    g.pointer_x = 100;
    g.pointer_y = 300;
}

static object_t *walk(void)
{
    object_t *o = unit_new(&g, 200, 250, picture_of(KIND_SWORDSMEN), KIND_SWORDSMEN, ORDER_GO, OWNER_PLAYER);

    o->hp = o->full_hp = 40;
    o->mode = MODE_READY;
    o->dest_x = 300;
    o->dest_y = 250;
    return o;
}

static void test_it_shows_the_next_turn(void)
{
    start();
    walk();
    CHECK(ahead_view(&g, &next));

    int way = next.objects[3].x - 200;

    CHECK(way >= 1 && way <= 8);
    CHECK(next.look.turn == 101 && next.look.blink != g.blink);

    g.keys.down[SC_RSHIFT] = true;
    CHECK(ahead_view(&g, &next) && next.objects[3].x == 200 && next.look.turn == 100);
}

static void test_nothing_else_changes(void)
{
    static uint8_t squares[sizeof small_squares];
    const void *now = &g, *then = &before;

    start();
    walk();
    memcpy(squares, small_squares, sizeof squares);
    memcpy(&before, &g, sizeof g);

    uint32_t time = host_time_ms();
    int presented = headless_present_count();

    CHECK(ahead_view(&g, &next) && ahead_view(&g, &again));
    CHECK(next.objects[3].x == again.objects[3].x && next.camera.x == again.camera.x);
    CHECK(memcmp(then, now, sizeof g) == 0);
    CHECK(memcmp(squares, small_squares, sizeof squares) == 0);
    CHECK(host_time_ms() == time && headless_present_count() == presented);
    CHECK(calls == 0);
}

/* The island ends, or the program would. */
static void test_nothing_to_slide_to(void)
{
    start();
    g.objects[2].kind = KIND_FREE;
    CHECK(!ahead_view(&g, &next));
    CHECK(g.island_result == RESULT_NONE);

    start();
    object_t *school = building_new(&g, 160, 300, KIND_KNIGHTS, OWNER_PLAYER);

    school->extra.training.to_train = KIND_SWORDSMEN;

    while (g.object_count < MAX_OBJECTS) {
        effect_new(&g, KIND_HIDDEN, 0, 0, 0);
    }

    CHECK(!ahead_view(&g, &next));
    CHECK(!g.ahead && g.object_count == MAX_OBJECTS);
    school->extra.training.to_train = 0;
    CHECK(ahead_view(&g, &next));
}

int main(void)
{
    test_it_shows_the_next_turn();
    test_nothing_else_changes();
    test_nothing_to_slide_to();
    return check_result();
}
