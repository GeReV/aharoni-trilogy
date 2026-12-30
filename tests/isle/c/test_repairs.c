/* The repairs. Each rule is tried three times: in the original game, where they are chosen but do not count, in the improved
 * one without them, and with them. The first two must give the original's result. test_new_game.c has the difficulty. */
#include "isle/game/repairs.h"

#include "isle/game/buildings.h"
#include "isle/game/effects.h"
#include "isle/game/object_window.h"
#include "isle/game/pick.h"
#include "isle/game/scores.h"
#include "isle/game/units.h"
#include "tests/isle/c/small_island.h"

typedef enum way {
    ORIGINAL,
    UNREPAIRED,
    REPAIRED,
    WAYS
} way_t;

static void start(way_t way)
{
    small_island_start();
    g.modes.original = way == ORIGINAL;
    g.modes.fixes = way != UNREPAIRED;
}

/* ---- the table ---- */

static void each_repair_has_its_line(void)
{
    for (int i = 0; i < REPAIR_COUNT; i++) {
        CHECK(repairs[i].defect > 0 && repairs[i].name != NULL && repairs[i].name[0] != '\0');

        for (int j = 0; j < i; j++) {
            CHECK(repairs[j].defect != repairs[i].defect);
        }
    }

    for (int way = 0; way < WAYS; way++) {
        start((way_t)way);

        for (int i = 0; i < REPAIR_COUNT; i++) {
            CHECK(repair_is_on(&g, (repair_t)i) == (way == REPAIRED));
        }
    }
}

/* ---- 3: the best result ---- */

static void the_best_result_is_the_first_line(way_t way)
{
    static const uint8_t name[NAME_SIZE] = {3, 'N', 'E', 'W'};

    start(way);

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        g.scores.entries[i].points = 200 - i;
    }

    CHECK(scores_add(&g, 500, name));
    CHECK(g.scores.entries[1].points == 200 && g.scores.entries[9].points == 192);

    if (way == REPAIRED) {
        CHECK(g.scores.entries[0].points == 500 && memcmp(g.scores.entries[0].name, name, 4) == 0);
        CHECK(g.pointer_x == 240 && g.pointer_y == 256 && g.enemy_people == 0 && g.unused[0] == 0);
    } else {
        CHECK(g.scores.entries[0].points != 500 && g.unused[2] == 3 && g.unused[3] == 'N');
    }

    /* Not the best: the same in all. */
    start(way);
    g.scores.entries[0].points = 600;
    CHECK(scores_add(&g, 500, name) && g.scores.entries[0].points == 600 && g.scores.entries[1].points == 500);
}

/* ---- 5: the menu of buildings on the last island ---- */

static uint8_t script[8];
static int script_at;

/* At a choice the next key of the script, and after them Esc. */
static void answer(game_t *game, game_place_t place, void *context)
{
    (void)context;

    if (place == PLACE_CHOICE && !keys_waiting(&game->keys)) {
        uint8_t key = script[script_at] != 0 ? script[script_at++] : SC_ESC;

        keys_press(&game->keys, key);
        keys_release(&game->keys, key);
    }
}

/* The kind that a peasant begins after so many steps to the right in the menu, or KIND_GONE. */
static object_kind_t choose_building_at(way_t way, int level, int steps)
{
    start(way);
    g.hooks.step = answer;
    mouse_init(&g.mouse, false, false);
    g.settings.level = (int16_t)level;
    small_assets.tiles.infos[GRASS].terrain = 4; /* a home needs fertile ground */
    unit_new(&g, 400, 400, picture_of(KIND_PEASANT), KIND_PEASANT, ORDER_NONE, OWNER_PLAYER);
    memset(script, 0, sizeof script);
    script_at = 0;
    script[0] = SC_ENTER; /* the first button: build */
    memset(&script[1], SC_RIGHT, (size_t)steps);
    script[1 + steps] = SC_ENTER;

    pick_t pick = pick_place(400, 400);

    object_window_run(&g, &pick);

    const object_t *last = &g.objects[g.object_count];

    return last->kind == KIND_SITE ? (object_kind_t)last->extra.building.real_kind : KIND_GONE;
}

static void the_last_island_has_a_menu(way_t way)
{
    CHECK(choose_building_at(way, 9, 1) == KIND_KNIGHTS);
    CHECK(choose_building_at(way, 10, 0) == (way == REPAIRED ? KIND_HOME : KIND_GONE));
    CHECK(choose_building_at(way, 10, 3) == (way == REPAIRED ? KIND_TOWER : KIND_GONE));
}

/* ---- 6: the agile race ---- */

enum {
    SHOTS = 3000
};

/* How many shots of 3000 at a unit of this side miss. Every missile is given to the player, whoever shot it. */
static int count_misses(int target_owner)
{
    object_t *target = unit_new(&g, 400, 400, picture_of(KIND_SWORDSMEN), KIND_SWORDSMEN, ORDER_NONE, target_owner);
    int number = g.last_created, misses = 0;
    object_t *arrow = effect_new(&g, KIND_MISSILE, 0, 400, 400);

    for (int i = 0; i < SHOTS; i++) {
        target->hp = target->full_hp = 40;
        arrow->kind = KIND_MISSILE;
        arrow->owner = OWNER_PLAYER;
        arrow->mode = MODE_READY;
        arrow->frame = 0;
        arrow->hp = 10;
        arrow->x = arrow->y = 400;
        arrow->step_x = arrow->step_y = 0;
        arrow->extra.unit.resident = (int16_t)number;
        turn_missile(&g, g.last_created);
        misses += arrow->mode == MODE_BUZZER;
    }

    return misses;
}

static bool is_a_third(int misses)
{
    return misses >= 950 && misses <= 1050;
}

static void the_agile_race_is_missed(way_t way)
{
    for (int agile = 0; agile < SIDES; agile++) {
        for (int target = 0; target < SIDES; target++) {
            start(way);
            g.players[agile].race = RACE_AGILE;

            int misses = count_misses(target);
            int protected_target = way == REPAIRED ? target : OWNER_COMPUTER;

            CHECK(agile == protected_target ? is_a_third(misses) : misses == 0);
        }
    }
}

/* ---- 8: Long Bows ---- */

/* The strength of an archer that has just been trained. */
static int trained_strength(way_t way, int owner, int race, int island, object_kind_t kind)
{
    start(way);
    g.debug_mode = true; /* the computer has no plans of its own */
    g.island = (int16_t)island;
    g.players[owner].race = (uint8_t)race;
    building_new(&g, 400, 400, KIND_ARCHERS, owner);

    int number = g.last_created;

    g.objects[number].extra.training.to_train = (int8_t)kind;
    turn_training_building(&g, number);
    CHECK(g.last_created != number && g.objects[g.last_created].kind == KIND_ARCHER);
    return g.objects[g.last_created].strength;
}

static void a_long_bow_stays_strong(way_t way)
{
    int half = unit_half_strength(KIND_ARCHER), best = best_strength_of(KIND_ARCHER);

    CHECK(half == 2 && best == 3);
    CHECK(trained_strength(way, OWNER_PLAYER, RACE_FIRST, 7, KIND_LONG_BOW) == 5);
    CHECK(trained_strength(way, OWNER_PLAYER, RACE_TRAINED, 7, KIND_LONG_BOW) == (way == REPAIRED ? 5 : half));
    CHECK(trained_strength(way, OWNER_COMPUTER, RACE_AGILE, 7, KIND_LONG_BOW) == (way == REPAIRED ? 5 : half));
    CHECK(trained_strength(way, OWNER_COMPUTER, RACE_AGILE, 9, KIND_LONG_BOW) == (way == REPAIRED ? 5 : best));

    /* Ordinary archers are trained as before. */
    CHECK(trained_strength(way, OWNER_PLAYER, RACE_TRAINED, 7, KIND_ARCHER) == half);
    CHECK(trained_strength(way, OWNER_COMPUTER, RACE_AGILE, 9, KIND_ARCHER) == best);
}

int main(void)
{
    each_repair_has_its_line();

    for (int way = 0; way < WAYS; way++) {
        the_best_result_is_the_first_line((way_t)way);
        the_last_island_has_a_menu((way_t)way);
        the_agile_race_is_missed((way_t)way);
        a_long_bow_stays_strong((way_t)way);
    }

    return check_result();
}
