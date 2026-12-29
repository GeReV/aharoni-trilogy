#include "isle/game/units.h"

#include <stdlib.h>

#include "isle/game/bar.h"
#include "isle/game/buildings.h"
#include "isle/game/find.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/orders.h"
#include "isle/game/tables.h"
#include "isle/game/walk.h"

enum {
    IMAGE_PUFF = 28,
    HARVEST_TURNS = 10,
    HARVEST_GAIN = 4,
    BUILDING_MONEY = 500 * DOLLAR, /* the computer must have more to build */
    MESSAGE_HEALED = 11,
    TRAINED_MONK = 2,

    /* frames of a peasant */
    FRAME_REAP = 7,
    FRAME_SOW = 9,
    FRAME_TEND = 13,
    FRAME_BUILD = 17,
    FRAME_FIGHT = 18,
    FRAME_DIE = 19
};

int unit_half_strength(int kind)
{
    return (best_strength_of(kind) + least_strength_of(kind)) / 2;
}

/* ---- wounds and death ---- */

void unit_show_wounds(game_t *g, int number)
{
    const object_t *o = object_at(g, number);
    int x = o->x, y = o->y;

    if (o->hp > o->full_hp / 2 || g->detail_level == 0 || o->order == ORDER_TRAIN) {
        return;
    }

    if (g->detail_level != 3 || o->frame != 0) {
        if (o->mode != MODE_FIGHTING) {
            return;
        }

        x += o->facing >= 0 ? -5 : 7;
    }

    if (o->hp >= o->full_hp / 4 && !g->blink) {
        return;
    }

    x += game_random(g, 3) - 1;

    object_t *puff = effect_new(g, KIND_PARTICLE, game_random(g, 2) + IMAGE_PUFF, x, y + 1);

    puff->step_x = (int16_t)(game_random(g, 3) - 1);
    puff->extra.unit.follow = (int16_t)(game_random(g, 3) + 5);
    puff->mode = MODE_PUFF;
}

void unit_kill(game_t *g, int number, int frame)
{
    object_t *o = object_at(g, number);

    if (g->mark_kind == 1 && g->marked_unit == number) {
        g->mark_kind = 0;
    }

    (*side_count(g, o->owner, o->kind))--;

    if (o->order == ORDER_DEFEND && o->owner == OWNER_COMPUTER) {
        g->plan.free_posts++;
    }

    if (o->order == ORDER_TRAIN) {
        uint8_t *occupants = object_at(g, o->extra.unit.resident)->extra.building.occupants;

        extra_set_word(occupants, (int16_t)(extra_word(occupants) - 1));
        o->kind = KIND_FREE;
        return;
    }

    o->kind = KIND_DYING;
    o->frame = (int16_t)frame;
    o->extra.unit.resident = 3;
    o->facing = 0;
}

void turn_dying(object_t *o)
{
    o->extra.unit.resident--;
    o->frame++;

    if (o->extra.unit.resident == 0) {
        o->kind = KIND_FREE;
    }
}

void unit_stand_in_fight(game_t *g, int number, int frame)
{
    object_t *o = object_at(g, number);
    const object_t *opponent = object_at(g, o->extra.unit.opponent);

    o->frame = (int16_t)frame;

    if (opponent->hp == 0 || opponent->extra.unit.opponent != number) {
        o->mode = MODE_READY;
        o->facing = 0;
    }
}

/* ---- on the way ---- */

void unit_go(object_t *o)
{
    if (o->mode == MODE_ORDER_DONE) {
        o->order = ORDER_NONE;
    } else if (o->mode == MODE_READY) {
        o->mode = MODE_DUCH;
    }
}

static void head_for(object_t *o, const object_t *goal)
{
    o->dest_x = goal->x;
    o->dest_y = goal->y;

    if (o->mode == MODE_READY || o->mode == MODE_ORDER_DONE) {
        o->mode = MODE_DUCH;
    }
}

/* Healed at a temple or a fountain; it steps aside. */
static void be_healed(game_t *g, object_t *o, const object_t *goal)
{
    o->hp = o->full_hp;
    bar_add_kind_message(g, o->kind, MESSAGE_HEALED);
    sound_request_at(g, EFFECT_MAGIC, o->x, o->y);
    o->order = ORDER_NONE;
    o->y = (int16_t)(goal->y + 1 + game_random(g, 4));
    o->x = (int16_t)(goal->x - (game_random(g, 3) + 1) * 2);
    o->mode = MODE_READY;

    if (o->owner == OWNER_COMPUTER) {
        o->order = ORDER_DEFEND;
        o->extra.unit.follow = 0;
    }
}

static void enter_tower(object_t *o, object_t *tower)
{
    int occupants = extra_word(tower->extra.building.occupants);

    if (occupants >= extra_word(tower->extra.building.capacity)) {
        o->order = ORDER_NONE;
        o->y = (int16_t)(tower->y + 3);
        o->mode = MODE_READY;
        return;
    }

    o->mode = MODE_INSIDE;
    o->order = ORDER_TRAIN;
    extra_set_word(tower->extra.building.occupants, (int16_t)(occupants + 1));
    o->extra.unit.resident = o->extra.unit.follow;
    o->extra.unit.work_left = 0;
}

static void ram_building(game_t *g, object_t *o, const object_t *goal)
{
    o->order = ORDER_NONE;
    o->mode = MODE_STRIKING;
    o->x = (int16_t)(goal->x - 4);
    o->y = (int16_t)(goal->y + 1);
    o->facing = 0;
    o->extra.unit.opponent = o->extra.unit.follow;
    o->step_x = find_is_near_statue(g, o->x, o->y, o->owner) ? 1 : 0;
}

static void arrive_at_building(game_t *g, object_t *o, object_t *goal)
{
    if (goal->owner == o->owner) {
        if (goal->kind == KIND_HEALING || goal->kind == KIND_TEMPLE) {
            be_healed(g, o, goal);
        } else if (goal->kind == KIND_TOWER) {
            enter_tower(o, goal);
        }
    } else if (o->kind == KIND_RAM) {
        ram_building(g, o, goal);
    } else {
        o->order = o->owner != OWNER_PLAYER ? ORDER_ATTACK : ORDER_NONE;
    }
}

static bool can_heal(const object_t *o, const object_t *goal)
{
    return o->kind == KIND_MONK && o->strength == TRAINED_MONK && goal->owner == o->owner &&
           abs(o->x - o->dest_x) < 8 && abs(o->y - o->dest_y) < 4;
}

void unit_go_to_object(game_t *g, int number)
{
    object_t *o = object_at(g, number), *goal = object_at(g, o->extra.unit.follow);

    if (goal->building ? goal->kind < FIRST_TARGET : goal->kind == KIND_DYING) {
        o->order = ORDER_NONE;
        return;
    }

    head_for(o, goal);

    if (goal->building) {
        if (o->x == o->dest_x && o->y == o->dest_y) {
            arrive_at_building(g, o, goal);
        }
    } else if (can_heal(o, goal)) {
        goal->hp = goal->full_hp;
        o->order = ORDER_NONE;
        o->mode = MODE_READY;
        sound_request_at(g, EFFECT_MAGIC, o->x, o->y);
    }
}

/* ---- the fields ---- */

static bool is_ripe(uint8_t tile)
{
    for (int i = 0; i < CROP_COUNT; i++) {
        if (tile == crop_cells[i] + CROP_RIPE) {
            return true;
        }
    }

    return false;
}

static bool is_crop(int tile)
{
    return tile == crop_cells[0] || tile == crop_cells[1] || tile == crop_cells[2];
}

/* A field that was reaped gets its next picture. While it works, "follow" is the time left; else it is the crop. */
static void harvest(game_t *g, object_t *o)
{
    int cell = land_cell(g, o->x, o->y);
    uint8_t tile = land_tile(g, cell);

    if (!is_ripe(tile)) {
        o->extra.unit.follow = crop_cells[game_random(g, CROP_COUNT)];
        o->mode = MODE_READY;
    } else if (o->extra.unit.follow > 0) {
        o->frame = o->frame == FRAME_REAP ? FRAME_REAP + 1 : FRAME_REAP;
        o->extra.unit.follow--;
    } else {
        o->extra.unit.follow = (int16_t)(tile - CROP_RIPE);
        o->mode = MODE_READY;
        land_set_tile(g, cell, (uint8_t)(tile + 1));
    }
}

void unit_move(game_t *g, int number, int speed_x, int speed_y)
{
    object_t *o = object_at(g, number);

    switch (o->mode) {
    case MODE_HARVEST:
        harvest(g, o);
        break;
    case MODE_DUCH:
    case MODE_OBSTACLE:
        walk_step(g, number, speed_x, speed_y);
        break;
    case MODE_ORDER_DONE:
    case MODE_READY:
        o->frame = 0;
        break;
    default:
        break;
    }
}

/* The four frames of sowing and of tending, by the place in the field. */
static int frame_in_field(const object_t *o, int first)
{
    int quarter = o->x % 8 / 2;

    return o->facing >= 0 ? first + quarter : first + 3 - quarter;
}

/* On the field where it stands: begins to harvest a ripe one, sows its crop on a free one, or tends one that grows.
 * FarmStep, ISLE 1000:3b5b */
static void farm(game_t *g, object_t *o)
{
    if (!is_crop(o->extra.unit.follow)) {
        o->extra.unit.follow = crop_cells[game_random(g, CROP_COUNT)];
    }

    int cell = land_cell(g, o->x, o->y);
    uint8_t tile = land_tile(g, cell);
    bool walks_across = o->frame == 6 || o->frame == 7;

    if (is_ripe(tile)) {
        o->mode = MODE_HARVEST;
        o->extra.unit.follow = HARVEST_TURNS;
        return;
    }

    if (!walks_across) {
        return;
    }

    if (g->block_count[cell >= 0 && cell < MAX_MAP_CELLS ? cell : 0] == 0 &&
        (tile == TILE_GRASS || tile == o->extra.unit.follow)) {
        land_set_tile(g, cell, (uint8_t)o->extra.unit.follow);
        o->frame = (int16_t)frame_in_field(o, FRAME_SOW);
    } else if (tile >= TILE_FIRST_CROP) {
        o->frame = (int16_t)frame_in_field(o, FRAME_TEND);
    }
}

/* ---- a peasant ---- */

static void build(game_t *g, object_t *o)
{
    object_t *site = object_at(g, o->extra.unit.site_or_shot);

    if (site->kind == KIND_SITE) {
        o->frame = o->frame == FRAME_BUILD ? FRAME_BUILD + 1 : FRAME_BUILD;
        extra_set_word(site->extra.building.site_timer, (int16_t)(extra_word(site->extra.building.site_timer) + 2));
        return;
    }

    if (site->kind < FIRST_TARGET) {
        o->extra.unit.site_or_shot = 0;
    }

    order_work(g, o);
}

/* The computer builds where one of its farmers happens to be. */
static bool build_for_computer(game_t *g, int number)
{
    const object_t *o = object_at(g, number);
    object_kind_t kind = (object_kind_t)g->plan.want_building;

    if (o->owner != OWNER_COMPUTER || g->plan.want_building <= KIND_HOME ||
        g->players[OWNER_COMPUTER].money <= BUILDING_MONEY || !land_can_build(g, o->x, o->y, kind)) {
        return false;
    }

    building_start(g, number, kind);
    g->plan.want_building = 0;
    return true;
}

/* False if it stopped to build. After ten years it dies. */
static bool work(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->extra.unit.work_left > 0) {
        o->extra.unit.work_left--;

        if (o->extra.unit.work_left == 0) {
            o->hp = 0;
        }
    }

    if (o->mode != MODE_HARVEST) {
        walk_near_post(g, o);
    }

    if (build_for_computer(g, number)) {
        return false;
    }

    player_of(g, o)->money += HARVEST_GAIN;
    player_of(g, o)->income += HARVEST_GAIN;
    return true;
}

static void settle(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    g->plan.builder_out = true;

    if (land_can_build(g, o->x, o->y, KIND_HOME)) {
        building_start(g, number, KIND_HOME);
    } else if (o->mode == MODE_ORDER_DONE) {
        order_work(g, o);
    }

    if (o->mode == MODE_READY) {
        o->mode = MODE_DUCH;
    }
}

static bool follow_order(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    const object_t *site;

    switch (o->order) {
    case ORDER_WORK:
        return work(g, number);
    case ORDER_BUILD:
        site = object_at(g, o->extra.unit.site_or_shot);
        o->mode = MODE_BUILDING;
        o->x = site->x;
        o->y = (int16_t)(site->y + 1);
        break;
    case ORDER_GO:
        unit_go(o);
        break;
    case ORDER_GO_SETTLE:
        settle(g, number);
        break;
    case ORDER_GO_TO:
        unit_go_to_object(g, number);
        break;
    default:
        if (o->owner == OWNER_COMPUTER && !g->debug_mode) {
            order_work(g, o);
        }

        break;
    }

    return true;
}

void turn_peasant(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->hp == 0) {
        unit_kill(g, number, FRAME_DIE);
        return;
    }

    if (o->mode == MODE_FIGHTING) {
        unit_stand_in_fight(g, number, FRAME_FIGHT);
        return;
    }

    if (o->mode == MODE_BUILDING) {
        build(g, o);
        return;
    }

    /* How near the enemy is, for the computer's plan. */
    find_nearest_enemy(g, number);
    o->extra.unit.resident = g->nearest_distance;

    if (!follow_order(g, number)) {
        return;
    }

    unit_move(g, number, 2, 1);

    if (o->order == ORDER_WORK && o->mode != MODE_HARVEST) {
        farm(g, o);
    }
}
