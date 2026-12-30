#include "isle/game/turn.h"

#include "isle/game/bar.h"
#include "isle/game/buildings.h"
#include "isle/game/computer.h"
#include "isle/game/dragons.h"
#include "isle/game/effects.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/picture.h"
#include "isle/game/repairs.h"
#include "isle/game/ships.h"
#include "isle/game/soldiers.h"
#include "isle/game/units.h"

enum {
    MESSAGE_30_YEARS = 55,
    MESSAGE_400_YEARS = 56,
    WARNING_VOLUME = 100,
    LAST_TURN = 500 * YEAR, /* where the count goes back; 12 years later it would overflow */
    TURNS_BACK = 300 * YEAR, /* a multiple of 100 years and of every shorter period */
    YEARS_OF_BUILDING = 400
};

static void turn_kind(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    switch (o->kind) {
    case KIND_GONE:
    case KIND_RUBBLE:
        turn_remains(o);
        break;
    case KIND_UNCLAIMED:
        turn_unclaimed_fountain(g, number);
        break;
    case KIND_DYING:
        turn_dying(o);
        break;
    case KIND_PARTICLE:
        turn_particle(o);
        break;
    case KIND_BLAST:
        turn_blast(g, number);
        break;
    case KIND_SHIP:
        turn_ship(g, number);
        break;
    case KIND_SITE:
        turn_site(g, number);
        break;
    case KIND_PEASANT:
        turn_peasant(g, number);
        break;
    case KIND_HOME:
        turn_home(g, number);
        break;
    case KIND_MONASTERY:
    case KIND_KNIGHTS:
    case KIND_ARCHERS:
    case KIND_SECRET:
    case KIND_STABLES:
        turn_training_building(g, number);
        break;
    case KIND_TOWER:
    case KIND_STATUE:
    case KIND_TEMPLE:
        building_stands(g, number);
        break;
    case KIND_WIND_MILL:
        turn_wind_mill(g, number);
        break;
    case KIND_OIL:
    case KIND_HEALING:
        turn_fountain(g, number);
        break;
    case KIND_MOVING:
        turn_moving(o);
        break;
    case KIND_MISSILE:
        turn_missile(g, number);
        break;
    case KIND_FIRE_BALL:
        turn_fire_ball(o);
        break;
    case KIND_TIMED:
        turn_timed(o);
        break;
    case KIND_MONK:
        turn_monk(g, number);
        break;
    case KIND_SWORDSMEN:
    case KIND_ELEPHANT:
        turn_soldier(g, number, 2, 1);
        break;
    case KIND_CAVALRY:
        turn_soldier(g, number, 6, 3);
        break;
    case KIND_NINJA:
    case KIND_SPY:
        turn_soldier(g, number, 4, 2);
        break;
    case KIND_ARCHER:
        turn_archer(g, number);
        break;
    case KIND_RAM:
        turn_ram(g, number);
        break;
    default:
        break;
    }
}

void turn_object(game_t *g, int number)
{
    const object_t *o = object_at(g, number);

    if (o->kind == KIND_FREE) {
        return;
    }

    if (o->owner == OWNER_COMPUTER) {
        g->enemy_alive = true;
    }

    if (o->order == ORDER_WAIT_ATTACK) {
        g->any_reserve = 1;
    }

    if (o->kind >= KIND_HOME && o->kind <= KIND_WIND_MILL) {
        turn_upkeep(g, number);
    }

    if (o->kind >= KIND_PEASANT && o->kind <= KIND_SPY) {
        unit_show_wounds(g, number);
    }

    turn_kind(g, number);
}

/* ---- the whole island ---- */

static void warn(game_t *g, int text)
{
    bar_add_numbered_message(g, text);
    sound_request(g, EFFECT_WARNING, WARNING_VOLUME);
}

/* The original goes by the turn, which repair 13 sets back. */
static bool is_after_400_years(const game_t *g)
{
    if (repair_is_on(g, REPAIR_LATE_YEARS)) {
        return g->settings.island_years == YEARS_OF_BUILDING + 1;
    }

    return g->turn == YEARS_OF_BUILDING * YEAR;
}

static void end_year(game_t *g)
{
    settings_t *s = &g->settings;

    s->island_years++;

    if (g->turn == 30 * YEAR) {
        warn(g, MESSAGE_30_YEARS);
    }

    if (is_after_400_years(g)) {
        g->enemy_builds = 0;
        warn(g, MESSAGE_400_YEARS);
    }

    /* The original meant 24 from island 5 on, but never comes to it. */
    if (g->turn % (100 * YEAR) == 0 && g->island >= 3) {
        s->enemy_bonus = (int16_t)(s->enemy_bonus + 8);
    }

    bar_show_year(g);
    s->game_years++;

    /* The original's count overflows, and then its rules break (defect 13). */
    if (g->turn >= LAST_TURN && repair_is_on(g, REPAIR_TURN_COUNT)) {
        g->turn = (int16_t)(g->turn - TURNS_BACK);
    }
}

static bool is_in_hand(const game_t *g, const object_t *o)
{
    return !g->hooks.still && (!g->hooks.peaceful || o->kind < KIND_MONK || o->kind > KIND_SPY);
}

static void move_everything(game_t *g)
{
    land_grow_crops(g);

    if (!g->hooks.still) {
        computer_turn(g);
    }

    g->enemy_alive = g->hooks.still;
    g->any_reserve = 0;

    for (int i = 1, count = g->object_count; i <= count; i++) { /* those made meanwhile wait for the next turn */
        if (is_in_hand(g, &g->objects[i])) {
            turn_object(g, i);
        }
    }

    dragons_move(g);
    pay_mill_bonus(g);
}

static void look_for_end(game_t *g)
{
    if (!g->enemy_alive) {
        g->island_result = RESULT_WON;
    }

    if (!g->debug_mode && g->turn > 6 * YEAR &&
        *side_count(g, OWNER_PLAYER, KIND_HOME) + *side_count(g, OWNER_PLAYER, KIND_PEASANT) == 0) {
        g->island_result = RESULT_LOST;
    }
}

static void take_turn(game_t *g)
{
    move_everything(g);
    look_for_end(g);

    if (g->turn % 16 == 0 && g->players[OWNER_PLAYER].money / DOLLAR != g->money_shown) {
        bar_show_money(g, OWNER_PLAYER);
    }

    if (g->turn % YEAR == 0) {
        end_year(g);
    }

    g->turn++;
}

void turn_begin(game_t *g)
{
    g->blink = !g->blink;
    g->turn_mod24 = (int16_t)(g->turn % TURN_PERIOD);
    g->turn_mod4 = (int16_t)(g->turn % 4);
}

void turn_finish(game_t *g)
{
    sound_clear_request(g);
    picture_animate_tiles(g);

    if (!g->keys.down[SC_RSHIFT]) {
        take_turn(g);
    }
}
