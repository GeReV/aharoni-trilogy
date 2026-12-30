#include "isle/game/soldiers.h"

#include <stdlib.h>

#include "isle/game/fight.h"
#include "isle/game/find.h"
#include "isle/game/object_table.h"
#include "isle/game/orders.h"
#include "isle/game/repairs.h"
#include "isle/game/tables.h"
#include "isle/game/units.h"
#include "isle/game/walk.h"

enum {
    TRAINING_TURNS = 128,
    GROUP_MEMBER = -1, /* "resident" of a unit that follows the player's commands */

    /* first frames */
    FRAME_FIGHT = 7,
    FRAME_FIGHT_LEFT = 10, /* of cavalry; and of a ram that is attacked */
    FRAME_DIE = 13,
    FRAME_MONK_DIES = 8,
    FRAME_RAM_BREAKS = 11,
    FRAME_SHOOT_DOWN = 8,
    FRAME_SHOOT_UP = 10,
    FRAME_SHOOT_SIDE = 12
};

/* ---- in buildings ---- */

/* 128 turns in a castle make it stronger by one. At the best strength of its kind it leaves. TrainUnit,
 * ISLE 1000:88cc */
static void train(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    int best = best_strength_of(o->kind);

    if (object_at(g, o->extra.unit.resident)->image != IMAGE_CASTLE || o->strength >= best) {
        return;
    }

    o->extra.unit.work_left++;

    if (o->extra.unit.work_left < TRAINING_TURNS) {
        return;
    }

    o->extra.unit.work_left = 0;
    o->strength++;

    if (o->strength == best) {
        unit_leave_building(g, number);
    }
}

typedef enum shelter {
    SHELTER_STANDS,
    SHELTER_RUINED, /* it is a site again: all come out */
    SHELTER_GONE /* and those inside with it */
} shelter_t;

static shelter_t shelter_of(game_t *g, const object_t *o)
{
    int kind = object_at(g, o->extra.unit.resident)->kind;

    if (kind == KIND_SITE) {
        return SHELTER_RUINED;
    }

    return kind < FIRST_TARGET ? SHELTER_GONE : SHELTER_STANDS;
}

/* ---- what they have in common ---- */

/* On the move they tire, at rest they recover. */
static void tire_or_recover(const game_t *g, object_t *o)
{
    if (g->turn_mod24 != 0) {
        return;
    }

    if (o->mode == MODE_DUCH || o->mode == MODE_OBSTACLE) {
        if (o->hp > 0) {
            o->hp--;
        }
    } else if (o->hp < o->full_hp) {
        o->hp++;
    }
}

static void hear_group_command(game_t *g, int number)
{
    if (object_at(g, number)->extra.unit.resident == GROUP_MEMBER) {
        order_from_group(g, number);
    }
}

/* ---- soldiers ---- */

/* An enemy monk may win it over: it gets the colours of the other side, whose pictures are a second set. */
static bool is_converted(game_t *g, object_t *o, const object_t *monk)
{
    int other = 1 - o->owner;

    if (monk->kind != KIND_MONK ||
        game_random(g, 5 - monk->strength + *side_count(g, o->owner, KIND_TEMPLE) * 3) != 0) {
        return false;
    }

    sound_request_at(g, EFFECT_MAGIC, o->x, o->y);
    (*side_count(g, o->owner, o->kind))--;
    (*side_count(g, other, o->kind))++;
    o->image = (int16_t)(o->image + (o->owner == OWNER_PLAYER ? SIDE_IMAGES : -SIDE_IMAGES));
    o->owner = (uint8_t)other;
    return true;
}

static void stay_inside(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    switch (shelter_of(g, o)) {
    case SHELTER_RUINED:
        o->mode = MODE_READY;
        order_default(o);
        break;
    case SHELTER_GONE:
        unit_kill(g, number, FRAME_DIE);
        break;
    case SHELTER_STANDS:
        train(g, number);
        break;
    }
}

static void follow_order(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    switch (o->order) {
    case ORDER_GO:
        unit_go(o);
        break;
    case ORDER_GO_TO:
        unit_go_to_object(g, number);
        break;
    case ORDER_ATTACK:
        walk_after_unit(g, o);
        break;
    case ORDER_DEFEND:
    case ORDER_WAIT_ATTACK:
        walk_hold_post(g, number);
        break;
    default:
        o->extra.unit.follow = 0;
        break;
    }
}

static void act(game_t *g, int number, int speed_x, int speed_y)
{
    object_t *o = object_at(g, number);

    if (o->order == ORDER_NONE) {
        order_default(o);
    }

    hear_group_command(g, number);
    find_nearest_enemy(g, number);
    follow_order(g, number);

    int enemy = g->touching;

    if (enemy > 0 && (o->extra.unit.follow == 0 || o->extra.unit.follow == enemy)) {
        if (!is_converted(g, o, object_at(g, enemy))) {
            fight_begin(g, number, enemy);
        }
    } else if (o->mode == MODE_DUCH || o->mode == MODE_OBSTACLE) {
        walk_step(g, number, speed_x, speed_y);
    }

    if (o->mode == MODE_ORDER_DONE || o->mode == MODE_READY) {
        o->frame = 0;
    }
}

void turn_soldier(game_t *g, int number, int speed_x, int speed_y)
{
    object_t *o = object_at(g, number);

    tire_or_recover(g, o);

    if (o->hp <= 0) {
        unit_kill(g, number, FRAME_DIE);
    } else if (o->mode == MODE_FIGHTING || o->mode == MODE_STRIKING) {
        fight_turn(g, number, o->kind == KIND_CAVALRY && o->facing == -1 ? FRAME_FIGHT_LEFT : FRAME_FIGHT);
    } else if (o->order == ORDER_TRAIN) {
        stay_inside(g, number);
    } else {
        act(g, number, speed_x, speed_y);
    }
}

/* ---- monks ---- */

static void monk_stays_inside(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    switch (shelter_of(g, o)) {
    case SHELTER_RUINED:
        o->order = ORDER_NONE;
        o->mode = MODE_READY;
        break;
    case SHELTER_GONE:
        unit_kill(g, number, FRAME_MONK_DIES);
        break;
    case SHELTER_STANDS:
        train(g, number);
        break;
    }
}

/* The computer's goes to the nearest peasant or home. */
static void look_for_people(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    find_peasant_or_home(g, number);

    if (g->nearest > 0) {
        o->order = ORDER_GO_TO;
        o->extra.unit.follow = g->nearest;
        o->mode = MODE_DUCH;
        o->extra.unit.post_x = 2;
    }
}

void turn_monk(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->hp == 0) {
        unit_kill(g, number, FRAME_MONK_DIES);
        return;
    }

    if (o->mode == MODE_FIGHTING) {
        unit_stand_in_fight(g, number, FRAME_FIGHT);
        return;
    }

    if (o->order == ORDER_TRAIN) {
        monk_stays_inside(g, number);
        return;
    }

    hear_group_command(g, number);

    if (o->order == ORDER_GO) {
        unit_go(o);
    } else if (o->order == ORDER_GO_TO) {
        unit_go_to_object(g, number);
    } else if (o->owner == OWNER_COMPUTER) {
        look_for_people(g, number);
    }

    unit_move(g, number, 2, 1);
}

/* Archers and rams do not get stronger there. */
static void stay_in_tower(game_t *g, int number, int dying_frame)
{
    object_t *o = object_at(g, number);
    shelter_t shelter = shelter_of(g, o);

    if (shelter == SHELTER_RUINED) {
        o->mode = MODE_READY;
        order_default(o);
    } else if (shelter == SHELTER_GONE) {
        unit_kill(g, number, dying_frame);
    }
}

/* ---- battering rams ---- */

void turn_ram(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->hp == 0) {
        unit_kill(g, number, FRAME_RAM_BREAKS);
        return;
    }

    if (o->mode == MODE_FIGHTING) {
        unit_stand_in_fight(g, number, FRAME_FIGHT_LEFT);
        return;
    }

    if (o->mode == MODE_STRIKING) {
        fight_turn(g, number, FRAME_FIGHT);
        return;
    }

    if (o->order == ORDER_NONE) {
        order_default(o);
    }

    hear_group_command(g, number);

    if (o->order == ORDER_GO) {
        unit_go(o);
    } else if (o->order == ORDER_GO_TO) {
        unit_go_to_object(g, number);
    } else if (o->order == ORDER_TRAIN && repair_is_on(g, REPAIR_LOST_RAM)) {
        stay_in_tower(g, number, FRAME_RAM_BREAKS); /* the original forgets it there (defect 9) */
    }

    unit_move(g, number, 2, 1);
}

/* ---- archers ---- */

static void take_aim(game_t *g, object_t *o)
{
    const object_t *target = object_at(g, g->in_range);
    int across = target->x - o->x, down = target->y - o->y;

    o->extra.unit.site_or_shot = g->in_range;
    o->mode = MODE_SHOOTING;

    if (abs(across) * 4 < abs(down)) {
        o->frame = down < 0 ? FRAME_SHOOT_UP : FRAME_SHOOT_DOWN;
        return;
    }

    o->frame = FRAME_SHOOT_SIDE;

    if (across <= 0) {
        o->facing = -1;
    }
}

/* With an enemy in range it shoots every other time; otherwise it walks on. MoveArcher, ISLE 1000:3e7d */
static void move_archer(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    o->facing = 0;

    if (g->in_range > 0 && game_random(g, 2) == 0) {
        take_aim(g, o);
    }

    if (o->order != ORDER_TRAIN && (o->mode == MODE_DUCH || o->mode == MODE_OBSTACLE)) {
        walk_step(g, number, 2, 1);
    }

    if (o->mode == MODE_ORDER_DONE || o->mode == MODE_READY) {
        o->frame = 0;
    }
}

static void draw_bow(game_t *g, object_t *o)
{
    o->frame++;

    if (o->frame % 2 == 0) {
        o->mode = MODE_READY;
        o->frame -= 9;
    } else {
        shoot(g, o);
    }
}

static void archer_follows_order(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    switch (o->order) {
    case ORDER_GO:
        unit_go(o);
        break;
    case ORDER_GO_TO:
        unit_go_to_object(g, number);
        break;
    case ORDER_DEFEND:
    case ORDER_WAIT_ATTACK:
        walk_hold_post(g, number);
        break;
    case ORDER_TRAIN:
        stay_in_tower(g, number, FRAME_DIE); /* where it goes on shooting */
        break;
    case ORDER_ATTACK:
        walk_after_building(g, o);
        break;
    default:
        break;
    }
}

void turn_archer(game_t *g, int number)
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

    if (o->mode == MODE_SHOOTING) {
        draw_bow(g, o);
        return;
    }

    tire_or_recover(g, o);
    find_enemy_in_range(g, number);

    if (o->order == ORDER_NONE) {
        order_default(o);
    }

    hear_group_command(g, number);
    archer_follows_order(g, number);
    move_archer(g, number);
}
