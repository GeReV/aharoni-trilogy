/* The repairs. Each rule is tried three times: in the original game, where they are chosen but do not count, in the improved
 * one without them, and with them. The first two must give the original's result. test_new_game.c has the difficulty, and
 * test_saves.c the skin colours. */
#include "isle/game/repairs.h"

#include <stdlib.h>

#include "isle/game/bar.h"
#include "isle/game/buildings.h"
#include "isle/game/choice.h"
#include "isle/game/computer.h"
#include "isle/game/effects.h"
#include "isle/game/land.h"
#include "isle/game/object_window.h"
#include "isle/game/pick.h"
#include "isle/game/reports.h"
#include "isle/game/results.h"
#include "isle/game/scores.h"
#include "isle/game/soldiers.h"
#include "isle/game/sound.h"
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

/* ---- 4: the bonus for swordplay ---- */

static void many_fights_bring_a_whole_bonus(way_t way)
{
    static const struct {
        int won, lost;
        int32_t original, repaired;
    } cases[] = {{13, 0, 2500, 2500}, {14, 0, -2181, 2500}, {26, 0, -20, 2500}, {30, 10, 236, 1875}, {0, 9, 0, 0}};

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        start(way);
        g.settings.difficulty = 2;
        g.settings.fights_won = (int16_t)cases[i].won;
        g.settings.fights_lost = (int16_t)cases[i].lost;
        CHECK(results_bonuses(&g).fight == (way == REPAIRED ? cases[i].repaired : cases[i].original));
    }
}

/* ---- 7: the report ---- */

/* The number before the first dollar sign of the text there. A letter is a square in the colour of its code. */
static int read_dollars(int x, int y)
{
    char text[SCREEN_W / 8 + 1] = {0};
    int length = 0;

    for (int at = x + 4; at < SCREEN_W; at += 8) {
        char letter = (char)g.renderer.pages[g.renderer.shown_page][(y + 4) * SCREEN_W + at];

        if (letter == '$') {
            break;
        }

        text[length++] = letter;
    }

    while (length > 0 && text[length - 1] >= '0' && text[length - 1] <= '9') {
        length--;
    }

    return (int)strtol(&text[length], NULL, 10);
}

static void add_fountain(int x, int y, int owner)
{
    object_t *o = effect_new(&g, KIND_OIL, 0, x, y);

    o->owner = (uint8_t)owner;
    o->building = true;
    o->hp = o->full_hp = 15;
    o->extra.building.real_kind = KIND_OIL;
}

static void the_report_counts_the_oil(way_t way)
{
    int more = way == REPAIRED ? 8 : 0;

    start(way);
    g.hooks.step = answer;
    mouse_init(&g.mouse, false, false);
    memset(script, 0, sizeof script);
    script_at = 0;
    add_fountain(400, 400, OWNER_PLAYER);
    add_fountain(500, 400, OWNER_PLAYER);
    add_fountain(600, 400, OWNER_COMPUTER);
    g.players[OWNER_PLAYER].income = 100;
    g.players[OWNER_PLAYER].mill_bonus = 30;
    g.players[OWNER_PLAYER].spending = 25;
    report_run(&g, OWNER_PLAYER);
    CHECK(read_dollars(44, 118) == 62 + more);
    CHECK(read_dollars(44, 128) == 30 && read_dollars(44, 138) == 8);
    CHECK(read_dollars(144, 118) == 100 + more);
    CHECK(read_dollars(144, 128) == 25);
    CHECK(read_dollars(144, 138) == 75 + more);
}

/* ---- 9: a ram in a tower ---- */

static void a_ram_leaves_its_tower(way_t way)
{
    static const object_kind_t towers[] = {KIND_TOWER, KIND_SITE, KIND_RUBBLE};

    for (int i = 0; i < 3; i++) {
        start(way);

        object_t *tower = building_new(&g, 400, 400, KIND_TOWER, OWNER_PLAYER);
        int tower_number = g.last_created;
        object_t *ram = unit_new(&g, 400, 401, picture_of(KIND_RAM), KIND_RAM, ORDER_TRAIN, OWNER_PLAYER);

        ram->mode = MODE_INSIDE;
        ram->extra.unit.resident = (int16_t)tower_number;
        extra_set_word(tower->extra.building.occupants, 1);
        tower->kind = towers[i];
        turn_ram(&g, g.last_created);

        if (way != REPAIRED || towers[i] == KIND_TOWER) {
            CHECK(ram->kind == KIND_RAM && ram->mode == MODE_INSIDE && ram->order == ORDER_TRAIN);
            CHECK(*side_count(&g, OWNER_PLAYER, KIND_RAM) == 1);
        } else if (towers[i] == KIND_SITE) {
            CHECK(ram->kind == KIND_RAM && ram->mode == MODE_READY && ram->order == ORDER_DEFEND);
        } else {
            CHECK(ram->kind == KIND_FREE && *side_count(&g, OWNER_PLAYER, KIND_RAM) == 0);
        }
    }
}

/* ---- 11: the speaker's tunes ---- */

static bool a_tune_plays(void)
{
    driver_stop_tune(&small_driver);
    sound_play_tune(&g, 1);
    return sound_is_playing(&g);
}

static void the_speaker_begins_with_music(way_t way)
{
    start(way);
    sound_init(&g.sound, &small_driver, NULL, DEVICE_SPEAKER, NULL, NULL);
    CHECK(a_tune_plays() == (way == REPAIRED));
    sound_toggle_music(&g);
    CHECK(a_tune_plays() == (way != REPAIRED));
    sound_toggle_music(&g);
    CHECK(a_tune_plays() == (way == REPAIRED));

    /* What the player has chosen stays when the repairs are switched. */
    g.modes.original = !g.modes.original;
    CHECK(a_tune_plays() == (way == REPAIRED));

    start(way);
    CHECK(!a_tune_plays()); /* the other card has no such tunes */
}

/* ---- 13 and 14: centuries on one island ---- */

/* An island where nothing happens but the years. */
static void start_at(way_t way, int turn, int years)
{
    start(way);
    g.hooks.still = true;
    g.debug_mode = true;
    g.turn = (int16_t)turn;
    g.settings.island_years = g.settings.game_years = (int16_t)years;
    g.enemy_builds = 1;

    for (int i = 0; i < 3; i++) {
        small_assets.tiles.infos[GRASS + i].first = GRASS;
        small_assets.tiles.infos[GRASS + i].length = 3;
    }
}

static bool is_warned(void)
{
    return g.pending.priority == 100 && g.pending.sound == EFFECT_WARNING;
}

static void the_turns_never_run_out(way_t way)
{
    enum {
        TURNS = 40,
        BEFORE = 20
    };

    static int phases[2][TURNS];

    start_at(way, 32000, 500);
    turn_begin(&g);
    turn_finish(&g);
    CHECK(g.turn == (way == REPAIRED ? 12801 : 32001));
    CHECK(g.settings.island_years == 501 && g.settings.game_years == 501);

    if (way != REPAIRED) {
        return;
    }

    /* All that goes by the turn is as it was 300 years before. */
    for (int run = 0; run < 2; run++) {
        start_at(way, 32000 - BEFORE - run * 300 * YEAR, 500);

        for (int i = 0; i < TURNS; i++) {
            turn_begin(&g);
            turn_finish(&g);
            phases[run][i] = g.turn_mod24 * 1000 + g.turn_mod4 * 100 + g.map.cells[15 * g.map.height + 15] - GRASS;
            CHECK(!is_warned());
        }
    }

    CHECK(memcmp(phases[0], phases[1], sizeof phases[0]) == 0);
    CHECK(phases[0][0] != phases[0][4]);

    start_at(way, 32064, 501); /* saved by the original just after */
    turn_finish(&g);
    CHECK(g.turn == 12865);
}

/* What the computer wants to build when it has all that it needs for it. */
static int wanted_building(void)
{
    g.hooks.still = g.debug_mode = false;
    g.players[OWNER_COMPUTER].money = 600 * DOLLAR;
    g.players[OWNER_COMPUTER].spending = 0;
    g.settings.enemy_min_profit = 100;
    g.plan.next_attack = 1000;
    memset(g.plan.favorites, KIND_ARCHER, sizeof g.plan.favorites);
    *side_count(&g, OWNER_COMPUTER, KIND_HOME) = 6;
    computer_turn(&g);
    return g.plan.want_building;
}

static void after_400_years_the_computer_builds_no_more(way_t way)
{
    bool repaired = way == REPAIRED;

    start_at(way, 399 * YEAR, 399);
    turn_finish(&g);
    CHECK(!is_warned() && wanted_building() == KIND_ARCHERS);

    start_at(way, 400 * YEAR, 400);
    turn_finish(&g);
    CHECK(is_warned() && g.settings.island_years == 401 && wanted_building() == 0);

    /* A game that was saved later, and loaded from the main menu. */
    start_at(way, 450 * YEAR + 1, 451);
    CHECK(wanted_building() == (repaired ? 0 : KIND_ARCHERS));

    /* The same turn once more, 300 years later: only with repair 13. */
    start_at(way, 400 * YEAR, 700);
    turn_finish(&g);
    CHECK(is_warned() == !repaired);

    /* A young island loaded into the place of an old one. */
    start_at(way, 100 * YEAR + 1, 101);
    g.enemy_builds = 0;
    CHECK(wanted_building() == (repaired ? KIND_ARCHERS : 0));
}

/* ---- 15: the land around fountains ---- */

static void fountains_close_no_land(way_t way)
{
    start(way);
    add_fountain(400, 400, OWNER_PLAYER);

    int fountain = g.last_created;

    building_new(&g, 600, 400, KIND_KNIGHTS, OWNER_PLAYER);
    land_rebuild(&g); /* as after loading */
    CHECK(!land_can_build(&g, 600, 400, KIND_MONASTERY));
    CHECK(land_can_build(&g, 400, 400, KIND_MONASTERY) == (way == REPAIRED));

    g.objects[fountain].hp = 0;
    turn_fountain(&g, fountain);
    CHECK(g.objects[fountain].x != 400 || g.objects[fountain].y != 400);
    CHECK(land_can_build(&g, 400, 400, KIND_MONASTERY) == (way == REPAIRED));
}

/* ---- 18: whose money ---- */

static void only_the_players_money_is_told(way_t way)
{
    for (int owner = 0; owner < SIDES; owner++) {
        start(way);
        building_new(&g, 400, 400, KIND_KNIGHTS, owner);
        g.players[owner].money = 0;
        bar_clear_messages(&g);
        turn_upkeep(&g, g.last_created);
        CHECK(g.objects[g.last_created].kind == KIND_SITE);
        CHECK((g.message_lines[0][0] != 0) == (owner == OWNER_PLAYER || way != REPAIRED));
    }
}

/* ---- 24: windows without buttons ---- */

static uint8_t choose_without_buttons(way_t way, uint8_t key)
{
    start(way);
    g.hooks.step = answer;
    mouse_init(&g.mouse, false, false);
    memset(script, 0, sizeof script);
    script_at = 0;
    script[0] = key;
    choice_clear(&g);
    return choice_wait(&g, 1);
}

static void space_goes_on(way_t way)
{
    CHECK(choose_without_buttons(way, SC_SPACE) == (way == REPAIRED ? SC_SPACE : 0));
    CHECK(choose_without_buttons(way, SC_ESC) == 0 && choose_without_buttons(way, SC_ENTER) == 0);
}

int main(void)
{
    each_repair_has_its_line();

    for (int way = 0; way < WAYS; way++) {
        the_best_result_is_the_first_line((way_t)way);
        the_last_island_has_a_menu((way_t)way);
        the_agile_race_is_missed((way_t)way);
        a_long_bow_stays_strong((way_t)way);
        many_fights_bring_a_whole_bonus((way_t)way);
        the_report_counts_the_oil((way_t)way);
        a_ram_leaves_its_tower((way_t)way);
        the_speaker_begins_with_music((way_t)way);
        the_turns_never_run_out((way_t)way);
        after_400_years_the_computer_builds_no_more((way_t)way);
        fountains_close_no_land((way_t)way);
        only_the_players_money_is_told((way_t)way);
        space_goes_on((way_t)way);
    }

    return check_result();
}
