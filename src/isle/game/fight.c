#include "isle/game/fight.h"

#include <stdlib.h>

#include "isle/game/find.h"
#include "isle/game/object_table.h"
#include "isle/game/tables.h"

enum {
    TIRED_BY = 3,
    SECOND_STROKE = 3, /* frames after the first one */
    DRAGON_NEAR_X = 128,
    DRAGON_NEAR_Y = 64,
    IMAGE_ARROW = 105,
    IMAGE_LONG_ARROW = 113,
    IMAGE_RAID = 141,
    RAID_FRAMES = 6,
    ARROW_TURNS = 10,
    BLAST_REACH = 64,
    THROW_SPEED = 12,

    /* an archer's frame when it lets off */
    POSE_DOWN = 9,
    POSE_UP = 11,
    POSE_SIDE = 13
};

void damage_object(object_t *o, int damage)
{
    o->hp = (int16_t)(o->hp <= damage ? 0 : o->hp - damage);
}

/* ---- blows ---- */

/* Between strokes a unit pauses at random, but not near a statue or the dragon of its side. */
static bool is_eager(game_t *g, const object_t *o)
{
    const dragon_t *d = dragon_of(g, o);

    return o->step_x == 1 || game_random(g, 2) == 0 ||
           (abs(d->x - o->x) < DRAGON_NEAR_X && abs(d->y - o->y) < DRAGON_NEAR_Y);
}

static void strike(game_t *g, object_t *o)
{
    object_t *opponent = object_at(g, o->extra.unit.opponent);

    o->frame++;
    damage_object(opponent, o->strength);
    sound_request_at(g, opponent->building ? EFFECT_BLOW_ON_BUILDING : EFFECT_BLOW, o->x, o->y);
}

/* The second picture of a stroke is the blow. Cavalry and rams have one stroke, the others two. */
static void go_on_striking(game_t *g, object_t *o, int frame)
{
    bool one_stroke = o->kind == KIND_CAVALRY || o->kind == KIND_RAM;
    int step = o->frame - frame;

    if (!one_stroke && step >= SECOND_STROKE) {
        step -= SECOND_STROKE;
    }

    if (step == 0 && is_eager(g, o)) {
        o->frame++;
    } else if (step == 1) {
        strike(g, o);
    } else {
        o->frame = (int16_t)(one_stroke ? frame : frame + game_random(g, 2) * SECOND_STROKE);
    }
}

void fight_turn(game_t *g, int number, int frame)
{
    object_t *o = object_at(g, number);

    if (g->turn_mod24 == 0) {
        damage_object(o, TIRED_BY);
    }

    go_on_striking(g, o, frame);

    const object_t *opponent = object_at(g, o->extra.unit.opponent);

    if (opponent->kind >= KIND_PEASANT && opponent->mode == MODE_FIGHTING && opponent->owner != o->owner) {
        return;
    }

    o->mode = MODE_READY;
    o->step_x = 0;
    o->step_y = 0;
    o->facing = 0;

    if (o->kind == KIND_RAM) {
        o->x -= 8;
    }
}

/* ---- how a fight begins ---- */

/* A ninja dies in the tower with one of the units in it, or with two if he is of the best strength. NinjaRaid,
 * ISLE 1000:870a */
static void raid_tower(game_t *g, object_t *o, int number)
{
    const object_t *tower = object_at(g, number);
    int victims = o->strength == best_strength_of(KIND_NINJA) ? 2 : 1;

    for (int i = 1; i <= g->object_count && victims > 0; i++) {
        object_t *victim = &g->objects[i];

        if (victim->order == ORDER_TRAIN && victim->extra.unit.resident == number) {
            victim->hp = 0;
            victims--;
        }
    }

    o->hp = 0;
    o->order = ORDER_TRAIN;

    if (tower->image != IMAGE_CASTLE) {
        return;
    }

    int x = tower->x - 4 + game_random(g, 3) * 4;
    object_t *scene = effect_new(g, KIND_PARTICLE, o->owner * SIDE_IMAGES + IMAGE_RAID, x, o->y + 1);

    scene->mode = MODE_DUCH;
    scene->frame = RAID_FRAMES;
    scene->extra.unit.follow = 4;
}

static void fall_upon_building(game_t *g, object_t *o, int number)
{
    const object_t *building = object_at(g, number);

    if (o->kind == KIND_NINJA && building->kind == KIND_TOWER && extra_word(building->extra.building.occupants) > 0) {
        raid_tower(g, o, number);
        return;
    }

    o->mode = MODE_STRIKING;
    o->y = (int16_t)(building->y + 1);
    o->x = building->x;
    o->facing = game_random(g, 2) == 0 ? 0 : -1;
}

/* An enemy who fights a real fighter already keeps his place. */
static bool is_well_matched(game_t *g, const object_t *enemy)
{
    const object_t *opponent = object_at(g, enemy->extra.unit.opponent);

    return enemy->mode == MODE_FIGHTING && opponent->kind != KIND_PEASANT && opponent->kind != KIND_MONK &&
           opponent->kind != KIND_ARCHER && opponent->kind != KIND_RAM;
}

static void fall_upon_unit(game_t *g, object_t *o, int number, int enemy_number)
{
    object_t *enemy = object_at(g, enemy_number);

    if (is_well_matched(g, enemy)) {
        o->x = enemy->x;
        o->facing = enemy->facing < 0 ? 0 : -1;
    } else {
        enemy->x = (int16_t)((enemy->x + o->x) / 2 & ~1);
        o->x = enemy->x;
        enemy->facing = -1;
        enemy->extra.unit.opponent = (int16_t)number;
        enemy->mode = MODE_FIGHTING;
        o->facing = 0;
    }

    o->mode = MODE_FIGHTING;
    o->y = enemy->y;
    enemy->step_x = find_is_near_statue(g, enemy->x, enemy->y, enemy->owner) ? 1 : 0;
}

void fight_begin(game_t *g, int number, int enemy_number)
{
    object_t *o = object_at(g, number), *enemy = object_at(g, enemy_number);

    if (enemy->building) {
        fall_upon_building(g, o, enemy_number);
    } else {
        fall_upon_unit(g, o, number, enemy_number);
    }

    o->extra.unit.opponent = (int16_t)enemy_number;
    enemy->mode = MODE_FIGHTING;
    o->step_x = find_is_near_statue(g, o->x, o->y, o->owner) ? 1 : 0;
}

/* ---- shots ---- */

static void aim_sideways(object_t *arrow, int across, int down, int facing)
{
    arrow->step_x = (int16_t)(facing < 0 ? -26 : 26);
    arrow->facing = (int8_t)facing;

    if (abs(down) * 2 < abs(across)) {
        arrow->frame = 2;
        arrow->step_y = 0;
    } else {
        arrow->frame = (int16_t)(down < 0 ? 3 : 1);
        arrow->step_y = (int16_t)(down < 0 ? -8 : 8);
    }
}

/* It belongs to side 0, whoever shoots it. */
void shoot(game_t *g, const object_t *archer)
{
    const object_t *target = object_at(g, archer->extra.unit.site_or_shot);
    object_model_t model = {KIND_MISSILE, 0, 0, 0, OWNER_PLAYER, ARROW_TURNS, 0, false};

    model.image = archer->strength == least_strength_of(KIND_ARCHER) ? IMAGE_ARROW : IMAGE_LONG_ARROW;
    model.x = archer->x;
    model.y = archer->y;
    model.strength = archer->strength;
    sound_request_at(g, EFFECT_SHOT, archer->x, archer->y);

    object_t *arrow = object_new(g, &model);

    arrow->mode = MODE_SHOOTING;
    arrow->extra.unit.resident = archer->extra.unit.site_or_shot;

    switch (archer->frame) {
    case POSE_DOWN:
        arrow->frame = 0;
        arrow->step_y = 8;
        arrow->step_x = 0;
        break;
    case POSE_UP:
        arrow->frame = 4;
        arrow->step_y = -8;
        arrow->step_x = 0;
        break;
    case POSE_SIDE:
        aim_sideways(arrow, target->x - archer->x, target->y - archer->y, archer->facing);
        break;
    default:
        break;
    }
}

/* ---- explosions ---- */

static void throw_dragon(dragon_t *d, int x, int y)
{
    if (d->state != DRAGON_FLYING && d->state != DRAGON_FIGHTING && d->state != DRAGON_THROWN) {
        return;
    }

    d->dir_x = (int16_t)(d->x >= x ? 1 : -1);
    d->dir_y = (int16_t)(d->y >= y ? 1 : -1);
    d->speed_x = THROW_SPEED;
    d->speed_y = THROW_SPEED;
    d->state = DRAGON_THROWN;
    d->counter = 0;
}

/* The nearer, the more they lose. The dragons may be anywhere. */
void explode_at(game_t *g, int x, int y)
{
    sound_request_at(g, EFFECT_EXPLOSION, x, y);

    for (int i = 1; i <= g->object_count; i++) {
        object_t *o = &g->objects[i];
        int across = abs(o->x - x), down = abs(o->y - y) * 2;
        int distance = across > down ? across : down;

        if (o->kind >= FIRST_TARGET && o->order != ORDER_TRAIN && distance < BLAST_REACH) {
            damage_object(o, BLAST_REACH - distance);
        }
    }

    for (int side = 0; side < SIDES; side++) {
        throw_dragon(&g->dragons[side], x, y);
    }
}
