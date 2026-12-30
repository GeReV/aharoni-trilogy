#include "isle/game/island_start.h"

#include <string.h>

#include "isle/game/buildings.h"
#include "isle/game/dragons.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/picture.h"

enum {
    SHIPS = 3,
    OIL_COPY = 3, /* the fountain's picture in the templates' colours */
    HEALING_COPY = 0,
    ENEMY_DOLLARS = 500,
    FULL_VOLUME = 128
};

typedef struct landing {
    int16_t x, y;
    bool centered; /* the view begins there */
} landing_t;

/* What is special about an island. */
typedef struct island_setup {
    int16_t dollars;
    int8_t favorites[FAVORITES];
    uint8_t ships, oil, healing; /* the oil well that every island has is not counted */
    landing_t landings[SHIPS];
} island_setup_t;

static const island_setup_t setups[LAST_ISLAND - 1] = {
    {40, {KIND_SWORDSMEN, KIND_SWORDSMEN, KIND_SWORDSMEN, KIND_SWORDSMEN}, 1, 0, 0, {{0, 540, true}}},
    {240, {KIND_CAVALRY, KIND_SWORDSMEN, KIND_CAVALRY, KIND_SWORDSMEN}, 1, 0, 0, {{0, 400, true}}},
    {300, {KIND_CAVALRY, KIND_SWORDSMEN, KIND_CAVALRY, KIND_SPY}, 2, 0, 0, {{0, 380, true}, {20, 420, false}}},
    {340, {KIND_CAVALRY, KIND_SPY, KIND_MONK, KIND_ELEPHANT}, 2, 0, 0, {{0, 780, true}, {20, 800, false}}},
    {400, {KIND_CAVALRY, KIND_SPY, KIND_ELEPHANT, KIND_NINJA}, 2, 1, 0, {{20, 800, true}, {0, 820, false}}},
    {400,
     {KIND_ELEPHANT, KIND_NINJA, KIND_CAVALRY, KIND_MONK},
     3,
     2,
     0,
     {{20, 720, true}, {0, 740, false}, {8, 600, false}}},
    {400,
     {KIND_ELEPHANT, KIND_NINJA, KIND_CAVALRY, KIND_RAM},
     3,
     2,
     1,
     {{8, 380, false}, {20, 450, false}, {0, 420, true}}},
    {450,
     {KIND_ELEPHANT, KIND_NINJA, KIND_CAVALRY, KIND_RAM},
     3,
     3,
     1,
     {{4, 500, false}, {20, 520, true}, {4, 540, false}}},
    {500, {KIND_ELEPHANT, KIND_NINJA, KIND_CAVALRY, KIND_NINJA}, 1, 4, 2, {{0, 200, true}}},
};

/* The people that holds an island. */
typedef struct enemy {
    int8_t last_island;
    uint8_t level, race;
    int16_t min_profit;
    uint8_t dragon_parry, dragon_wait;
    int16_t song1, song2;
} enemy_t;

static const enemy_t enemies[PEOPLE_COUNT] = {
    {1, 0, RACE_FIRST, 0, 0, 0, 5, 1},
    {4, 1, RACE_TRAINED, 12, 3, 1, 5, 0},
    {6, 2, RACE_FIRST, 30, 4, 0, 5, 1},
    {9, 2, RACE_AGILE, 50, 5, 0, 0, 1},
};

void island_load(game_t *g, int number)
{
    const island_t *island = &g->assets->islands[number - 1];

    g->map.width = island->map.width;
    g->map.height = island->map.height;
    memcpy(g->map.cells, island->map.cells, (size_t)island->map.width * (size_t)island->map.height);
    g->object_count = (int16_t)island->object_count;
    memcpy(&g->objects[1], &island->objects[1], (size_t)island->object_count * sizeof g->objects[0]);
    objects_renew(g);
    memcpy(g->sides, island->sides, sizeof island->sides);
    land_rebuild(g);
}

/* The last island keeps what the one before it had: it is only seen in the opening. */
static void meet_enemy(game_t *g)
{
    int people = 0;

    while (people < PEOPLE_COUNT && g->island > enemies[people].last_island) {
        people++;
    }

    if (people == PEOPLE_COUNT) {
        return;
    }

    const enemy_t *enemy = &enemies[people];
    player_t *p = &g->players[OWNER_COMPUTER];
    settings_t *s = &g->settings;

    g->enemy_people = (int16_t)(people + 1);
    p->level = enemy->level;
    p->race = enemy->race;
    s->enemy_min_profit = enemy->min_profit;
    s->song1 = enemy->song1;
    s->song2 = enemy->song2;

    if (people > 0) { /* the first one's dragon never comes */
        s->dragon_parry = enemy->dragon_parry;
        s->dragon_wait = enemy->dragon_wait;
    }
}

static void set_rules(game_t *g)
{
    settings_t *s = &g->settings;

    s->level = g->island;

    /* On island 9 this gives level 10, for which there is no building on offer. */
    if (g->players[OWNER_PLAYER].race == RACE_FIRST && g->island <= 9) {
        s->level++;
    }

    s->fights_won = 0;
    s->fights_lost = 0;
    s->enemy_bonus = (int16_t)(s->difficulty * 20);
    s->humanity = 0;

    if (g->island >= 4) {
        s->enemy_bonus = (int16_t)(s->enemy_bonus + (g->island - 3) * 10);
    }
}

static void set_up(game_t *g, const island_setup_t *setup)
{
    g->players[OWNER_PLAYER].money = setup->dollars * DOLLAR;
    memcpy(g->plan.favorites, setup->favorites, sizeof g->plan.favorites);

    for (int i = 0; i < setup->ships; i++) {
        ship_new(g, setup->landings[i].x, setup->landings[i].y, OWNER_PLAYER);

        if (setup->landings[i].centered) {
            picture_center_on(g, g->last_created);
        }
    }

    for (int i = 0; i < setup->oil; i++) {
        fountain_new(g, KIND_OIL, OIL_COPY);
    }

    for (int i = 0; i < setup->healing; i++) {
        fountain_new(g, KIND_HEALING, HEALING_COPY);
    }
}

int island_enemy_people(const game_t *g)
{
    return g->enemy_people > 0 && g->enemy_people <= PEOPLE_COUNT ? g->enemy_people : 0;
}

uint8_t island_enemy_flag(const game_t *g)
{
    int people = island_enemy_people(g);

    return people > 0 ? g->settings.people_flag[people - 1] : 0;
}

void island_start(game_t *g, int number)
{
    g->island = (int16_t)number;
    island_load(g, number);
    sound_play_effect(g, EFFECT_BLOW, FULL_VOLUME);
    memset(&g->players[OWNER_COMPUTER], 0, sizeof g->players[OWNER_COMPUTER]);
    memset(&g->plan, 0, sizeof g->plan);
    memset(g->dragons, 0, sizeof g->dragons);
    g->players[OWNER_COMPUTER].money = ENEMY_DOLLARS * DOLLAR;
    g->plan.next_attack = 35 * YEAR;
    g->plan.poor_until = 30 * YEAR;
    g->plan.spare2 = (int16_t)((number == 5 ? 5 : 10) * YEAR);
    set_rules(g);
    meet_enemy(g);
    fountain_new(g, KIND_OIL, OIL_COPY);

    if (number < LAST_ISLAND) {
        set_up(g, &setups[number - 1]);
    }

    g->players[OWNER_COMPUTER].color = island_enemy_flag(g);
    images_color_side(&g->images, SET_COMPUTER, g->players[OWNER_COMPUTER].color);
    images_color_dragon(&g->images, OWNER_COMPUTER, g->players[OWNER_COMPUTER].color);
    dragon_reset(g, OWNER_COMPUTER);
    dragon_reset(g, OWNER_PLAYER);
    dragons_send_home(g);
}
