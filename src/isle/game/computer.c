#include "isle/game/computer.h"

#include "isle/game/find.h"
#include "isle/game/object_table.h"
#include "isle/game/orders.h"
#include "isle/game/repairs.h"
#include "isle/game/tables.h"

enum {
    BUILDING_DOLLARS = 500, /* what it must have to build or train */
    SETTLING_DOLLARS = 540,
    LEAST_PROFIT = 4,
    HOMES = 6
};

/* ---- attacks ---- */

static bool is_reserve(const object_t *o, int side)
{
    return o->order == ORDER_WAIT_ATTACK && o->owner == side && o->mode != MODE_FIGHTING;
}

/* AttackWithReserve, ISLE 1000:5a63 */
static void attack_with_reserve(game_t *g, int target, int side)
{
    for (int i = 1; i <= g->object_count; i++) {
        object_t *o = &g->objects[i];

        if (o->kind >= KIND_SWORDSMEN && o->kind <= KIND_SPY && is_reserve(o, side)) {
            order_attack(o, target);
        }
    }
}

/* All get the same victim: a farming peasant of the other side. A monk looks for one himself. RaidPeasants,
 * ISLE 1000:5af8 */
static void raid_peasants(game_t *g, int side)
{
    int victim = 1;

    for (int i = 1; i <= g->object_count; i++) {
        object_t *o = &g->objects[i];

        if (o->kind < KIND_MONK || o->kind > KIND_SPY || o->kind == KIND_RAM || !is_reserve(o, side)) {
            continue;
        }

        if (o->kind == KIND_MONK) {
            o->order = ORDER_ATTACK;
            continue;
        }

        while (victim <= g->object_count &&
               (g->objects[victim].kind != KIND_PEASANT || g->objects[victim].order != ORDER_WORK ||
                g->objects[victim].owner == side)) {
            victim++;
        }

        if (victim <= g->object_count) {
            order_attack(o, victim);
        }
    }
}

/* Sometimes the dragon comes along, and on the last islands it spits fire. */
static void attack_building(game_t *g)
{
    int target = find_building_to_attack(g, OWNER_COMPUTER);

    attack_with_reserve(g, target, OWNER_COMPUTER);

    if (g->island <= 1 || game_random(g, 3) != 0) {
        return;
    }

    g->target.x = object_at(g, target)->x;
    g->target.y = object_at(g, target)->y;

    if ((g->island == 8 && game_random(g, 5) == 0) || (g->island == 9 && game_random(g, 2) == 0)) {
        g->fire_at_target = true;
    }
}

static void attack(game_t *g)
{
    g->plan.next_attack = (int16_t)((game_random(g, 9) + 2) * YEAR);

    if (g->plan.next_attack > 4 * YEAR) {
        sound_play_track(g, g->settings.song2, false, false);
    }

    if (game_random(g, 2) == 0 || g->turn / YEAR <= 15) {
        attack_building(g);
        return;
    }

    raid_peasants(g, OWNER_COMPUTER);

    if (g->island > 1 && game_random(g, 3) == 0) {
        g->target.fixed = false;
    }
}

/* ---- building and training ---- */

/* A random farmer looks for a place for a home, unless one is on his way. SendHomeBuilder, ISLE 1000:a1b5 */
static void send_home_builder(game_t *g)
{
    if (g->plan.builder_out) {
        return;
    }

    int farmer = find_random_farmer(g, OWNER_COMPUTER);

    if (farmer > 0) {
        order_settle(g, object_at(g, farmer));
    }
}

/* Not after 400 years. The original forgets that when a game is loaded (defect 14). */
static bool may_build(const game_t *g)
{
    if (repair_is_on(g, REPAIR_LATE_YEARS)) {
        return g->settings.island_years <= 400;
    }

    return g->enemy_builds != 0;
}

/* What trains the units that it likes best and is not there yet, or 0. */
static int missing_building(game_t *g)
{
    const plan_t *plan = &g->plan;
    int wanted[FAVORITES + 1];

    wanted[0] = trainer_of(plan->favorites[0]);
    wanted[1] = KIND_ARCHERS;
    wanted[2] = trainer_of(plan->favorites[1]);
    wanted[3] = trainer_of(plan->favorites[2]);
    wanted[4] = trainer_of(plan->favorites[3]);

    for (int i = 0; may_build(g) && i <= FAVORITES; i++) {
        if (*side_count(g, OWNER_COMPUTER, wanted[i]) == 0) {
            return wanted[i];
        }
    }

    return 0;
}

/* The first of its favourites most often. */
static int8_t choose_unit(game_t *g)
{
    static const uint8_t choices[] = {0, 0, 0, 0, 1, 1, 1, 2, 2, 3};
    int choice = game_random(g, 13);

    return (int8_t)(choice < (int)sizeof choices ? g->plan.favorites[choices[choice]] : KIND_ARCHER);
}

static void expand(game_t *g, int dollars, int profit)
{
    player_t *p = &g->players[OWNER_COMPUTER];
    int homes = *side_count(g, OWNER_COMPUTER, KIND_HOME);

    if (homes * 4 + g->settings.enemy_bonus < p->spending + 4 && !g->plan.builder_out) {
        p->money = SETTLING_DOLLARS * DOLLAR;
        send_home_builder(g);
        return;
    }

    if (dollars < BUILDING_DOLLARS || profit < LEAST_PROFIT) {
        return;
    }

    if (homes < HOMES) {
        send_home_builder(g);
        return;
    }

    int building = missing_building(g);

    if (building != 0) {
        g->plan.want_building = (int8_t)building;
    } else {
        g->plan.want_unit = choose_unit(g);
    }
}

static void plan_turn(game_t *g)
{
    player_t *p = &g->players[OWNER_COMPUTER];
    const settings_t *s = &g->settings;

    p->money += s->enemy_bonus;
    p->income = (int16_t)(p->income + s->enemy_bonus);

    int16_t profit = (int16_t)(p->income - p->spending);

    if (profit < s->enemy_min_profit) {
        p->money += s->enemy_min_profit - profit;
        profit = s->enemy_min_profit;
    }

    if (g->turn < g->plan.poor_until) {
        p->money = BUILDING_DOLLARS * DOLLAR - 10;
    }

    int16_t dollars = (int16_t)(p->money / DOLLAR);

    g->plan.want_building = 0;
    g->plan.next_attack--;

    if (g->plan.next_attack == 0) {
        attack(g);
    }

    expand(g, dollars, profit);
}

void computer_turn(game_t *g)
{
    if (g->turn > 1 && !g->debug_mode) {
        plan_turn(g);
    }

    for (int side = 0; side < SIDES; side++) {
        g->players[side].income = 0;
        g->players[side].spending = 0;
    }

    g->plan.builder_out = false;
}

/* 10 for each, but at most a third of the income of the turn. */
void pay_mill_bonus(game_t *g)
{
    for (int side = 0; side < SIDES; side++) {
        player_t *p = &g->players[side];
        int mills = *side_count(g, side, KIND_WIND_MILL);

        p->mill_bonus = 0;

        if (mills > 0) {
            p->mill_bonus = (int16_t)(30 * mills < p->income ? 10 * mills : p->income / 3);
            p->income = (int16_t)(p->income + p->mill_bonus);
            p->money += p->mill_bonus;
        }
    }
}
