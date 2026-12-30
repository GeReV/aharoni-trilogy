/* Objects keep numbers of other objects, and what is left in their unused bytes may be read as one. Whatever stands there, an
 * island plays on; and an edited picture changes no rule. */
#include "isle/game/find.h"
#include "isle/game/island_start.h"
#include "isle/game/object_table.h"
#include "isle/game/object_window.h"
#include "isle/game/pick.h"
#include "isle/game/play.h"
#include "isle/game/window.h"
#include "tests/isle/c/small_game.h"

enum {
    TURNS = 200,
    WIDTH = 60,
    HEIGHT = 50,
    LARGE = 4,
    ROUNDS = 3,
    RUNS = 42
};

static const object_kind_t kinds[] = {
    KIND_GONE,    KIND_HIDDEN,    KIND_UNCLAIMED, KIND_RUBBLE,    KIND_DYING,   KIND_MOVING,   KIND_PARTICLE,
    KIND_MISSILE, KIND_FIRE_BALL, KIND_TIMED,     KIND_BLAST,     KIND_SHIP,    KIND_SITE,     KIND_PEASANT,
    KIND_MONK,    KIND_SWORDSMEN, KIND_CAVALRY,   KIND_ARCHER,    KIND_NINJA,   KIND_ELEPHANT, KIND_RAM,
    KIND_SPY,     KIND_HOME,      KIND_MONASTERY, KIND_KNIGHTS,   KIND_ARCHERS, KIND_SECRET,   KIND_STABLES,
    KIND_TOWER,   KIND_STATUE,    KIND_TEMPLE,    KIND_WIND_MILL, KIND_OIL,     KIND_HEALING,
};

static const object_order_t orders[] = {ORDER_NONE,   ORDER_WORK,  ORDER_GO,     ORDER_GO_TO, ORDER_GO_SETTLE,
                                        ORDER_ATTACK, ORDER_TRAIN, ORDER_DEFEND, ORDER_BUILD, ORDER_WAIT_ATTACK};

static const object_mode_t modes[] = {MODE_READY,    MODE_DUCH,    MODE_FIGHTING, MODE_BUILDING,  MODE_HARVEST,
                                      MODE_OBSTACLE, MODE_LANDING, MODE_SAIL_OUT, MODE_SAIL_IN,   MODE_SHIP_REAR,
                                      MODE_SHOOTING, MODE_INSIDE,  MODE_STRIKING, MODE_ORDER_DONE};

enum {
    KINDS = sizeof kinds / sizeof kinds[0],
    ORDERS = sizeof orders / sizeof orders[0],
    MODES = sizeof modes / sizeof modes[0]
};

/* In place of the clock: closes the windows, and ends the island after so many turns. */
static void step(game_t *game, game_place_t place, void *context)
{
    int *turns = context;

    if (place == PLACE_CHOICE) {
        keys_press(&game->keys, SC_ESC);
        keys_release(&game->keys, SC_ESC);
    } else if (place == PLACE_SPEED && ++*turns >= TURNS) {
        game->island_result = RESULT_QUIT;
    }
}

static void start(void)
{
    small_game_start(true);
    small_assets.tiles.count = MAX_TILES;

    for (int i = 0; i < EXTRA_COUNT; i++) {
        g.images.extra[i].view = small_square(i, 16, 16);
    }

    for (int i = 0; i < MAX_TILES; i++) {
        small_assets.tiles.tiles[i] = small_square(i, TILE_SIZE, TILE_SIZE);
        small_assets.tiles.infos[i].terrain = (int8_t)(i % 7 == 0 ? 0 : 4);
    }

    g.map.width = WIDTH;
    g.map.height = HEIGHT;

    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        g.map.cells[i] = (uint8_t)(i % 13 == 0 ? 7 : 2);

        if (i % 11 == 0) {
            g.map.cells[i] = 0xCF; /* ripe */
        }
    }

    g.random_seed = 5;
    g.detail_level = 3;
    g.island = 3;
    g.hooks.step = step;

    for (int side = 0; side < SIDES; side++) {
        g.players[side].money = 5000 * DOLLAR;
        g.sides[side].grow_limit = 150;
        g.dragons[side].x = (int16_t)(200 + side * 300);
        g.dragons[side].y = 300;
    }
}

static void play(void)
{
    static int turns;

    turns = 0;
    g.hooks.context = &turns;
    play_island(&g, true);
    CHECK(turns == TURNS);
}

/* shift: other orders and modes for each kind */
static void add_object(int number, int value, int shift)
{
    object_t *o = &g.objects[number];

    memset(o, 0, sizeof *o);
    o->kind = (int8_t)kinds[number % KINDS];
    o->owner = (uint8_t)(number / KINDS % 2);
    o->order = (int8_t)orders[(number / 3 + shift) % ORDERS];
    o->mode = (uint8_t)modes[(number + shift) % MODES];
    o->building = o->kind == KIND_SITE || o->kind >= KIND_HOME || o->kind == KIND_UNCLAIMED;
    o->x = (int16_t)(40 + number * 37 % 800);
    o->y = (int16_t)(40 + number * 53 % 700);
    o->dest_x = 300;
    o->dest_y = 300;
    o->image = 20;
    o->hp = o->full_hp = (int16_t)(number % 5 == 0 ? 0 : 40);

    for (int i = 0; i + 1 < OBJECT_EXTRA_SIZE; i += 2) {
        o->extra.bytes[i] = (uint8_t)(value & 0xFF);
        o->extra.bytes[i + 1] = (uint8_t)(value >> 8 & 0xFF);
    }
}

static void any_reference_is_survived(void)
{
    static const int values[] = {-1, 500, 501, 32767, -32768, 0};

    for (int run = 0; run < RUNS; run++) {
        int value = values[run % (int)(sizeof values / sizeof values[0])];

        start();
        g.object_count = ROUNDS * KINDS;

        for (int number = 1; number <= g.object_count; number++) {
            add_object(number, value, run);
        }

        play();
        CHECK(value != 32767 || g.outside_lookups > 0);
    }
}

static void add_people(void)
{
    for (int side = 0; side < SIDES; side++) {
        for (int i = 0; i < 4; i++) {
            object_t *o = unit_new(&g, 250 + side * 200 + i * 20, 300 + i * 20, 118, KIND_PEASANT, ORDER_WORK, side);

            o->extra.unit.post_x = o->x;
            o->extra.unit.post_y = o->y;
        }

        building_new(&g, 300 + side * 200, 420, KIND_HOME, side);
        building_new(&g, 340 + side * 200, 420, KIND_WIND_MILL, side)->hp = 0;
    }
}

static void a_larger_picture_changes_no_rule(void)
{
    static object_t objects[MAX_OBJECTS + 1];
    uint32_t seed = 0;
    int count = 0;

    for (int pass = 0; pass < 2; pass++) {
        start();

        for (int i = 0; pass == 1 && i < IMAGE_COUNT; i++) {
            g.images.map[i].view = small_square(i % 200 + 20, 16 * LARGE, 16 * LARGE);
        }

        add_people();
        play();

        if (pass == 0) {
            memcpy(objects, g.objects, sizeof objects);
            seed = g.random_seed;
            count = g.object_count;
        }
    }

    CHECK(count > 12 && count == g.object_count && seed == g.random_seed);

    for (int i = 1; i <= count; i++) {
        const object_t *a = &objects[i], *b = &g.objects[i];

        CHECK(a->kind == b->kind && a->x == b->x && a->y == b->y && a->hp == b->hp && a->mode == b->mode);
    }
}

/* The picture grows around the feet, so its corner moves; the place that can be clicked does not. */
static void a_larger_picture_is_clicked_where_the_old_one_was(void)
{
    start();

    object_t *o = unit_new(&g, 250, 300, 118, KIND_PEASANT, ORDER_WORK, OWNER_PLAYER);
    sprite_t *sprite = &g.images.map[o->image + o->frame];

    sprite->box_dx = -6;
    sprite->box_dy = -12;
    sprite->box_w = sprite->box_h = 12;
    sprite->dx = -11;
    sprite->dy = -23;
    sprite->view = small_square(30, 24, 24);
    CHECK(find_at_point(&g, 251, 295, 1) == 1);
    CHECK(find_at_point(&g, 251, 282, 1) == 0);
}

static void close_window(game_t *game, game_place_t place, void *context)
{
    static int turns;

    (void)context;
    step(game, place, &turns);
}

/* Numbers that only a damaged file has. */
static void a_window_shows_any_unit(void)
{
    static const int16_t images[] = {-2966, IMAGE_COUNT, 32767, -32000};
    static const int16_t strengths[] = {60, 200, 32767, -32768};

    for (int i = 0; i < 4; i++) {
        start();
        g.hooks.step = close_window;

        pick_t pick;
        object_t *tower = building_new(&g, 300, 300, KIND_TOWER, OWNER_PLAYER);
        object_t *unit = unit_new(&g, 300, 300, 118, KIND_SWORDSMEN, ORDER_TRAIN, OWNER_PLAYER);

        unit->extra.unit.resident = (int16_t)object_number(&g, tower);
        unit->image = images[i];
        unit->frame = (int16_t)(100 - images[i]);
        unit->strength = strengths[i];
        extra_set_word(tower->extra.building.capacity, 6);
        pick = pick_place(300, 296);
        object_window_run(&g, &pick);
        CHECK(g.window.x2 > g.window.x1);

        start();
        g.hooks.step = close_window;
        unit = unit_new(&g, 250, 300, 118, KIND_PEASANT, ORDER_WORK, OWNER_PLAYER);
        unit->image = images[i];
        unit->frame = (int16_t)(100 - images[i]);
        pick = pick_place(251, 303);
        object_window_run(&g, &pick);
        CHECK(g.window.x2 > g.window.x1);
    }
}

/* A best score of all writes over the number of the computer's people, and island 10 does not set it again. */
static void any_people_can_be_met(void)
{
    static const int16_t people[] = {-32254, 5, 0x7F04, 0};

    for (int i = 0; i < 4; i++) {
        start();
        g.enemy_people = people[i];
        window_caption(&g, 100, 50, OWNER_COMPUTER, "x");
        CHECK(island_enemy_flag(&g) <= 5);
    }

    g.settings.people_flag[2] = 4;
    g.enemy_people = 3;
    CHECK(island_enemy_flag(&g) == 4);
}

int main(void)
{
    a_larger_picture_is_clicked_where_the_old_one_was();
    a_window_shows_any_unit();
    any_people_can_be_met();
    any_reference_is_survived();
    a_larger_picture_changes_no_rule();
    return check_result();
}
