#include "isle/game/object_table.h"

#include <string.h>

#include "isle/game/land.h"
#include "isle/game/tables.h"

enum {
    EXTRA_CLEARED = 12, /* of the 16 bytes; the rest keeps what the slot had */
    IMAGE_SHIP_FRONT = 31,
    IMAGE_SHIP_REAR = 32
};

object_t *object_at(game_t *g, int number)
{
    if (number < 0 || number > MAX_OBJECTS) {
        g->outside_lookups++;
        return &g->objects[0];
    }

    return &g->objects[number];
}

int object_number(const game_t *g, const object_t *object)
{
    return (int)(object - g->objects);
}

static int slot_of(int owner)
{
    return owner >= 0 && owner < SIDES ? owner : SIDES;
}

side_t *side_of(game_t *g, const object_t *object)
{
    return &g->sides[slot_of(object->owner)];
}

player_t *player_of(game_t *g, const object_t *object)
{
    return &g->players[slot_of(object->owner)];
}

dragon_t *dragon_of(game_t *g, const object_t *object)
{
    return &g->dragons[slot_of(object->owner)];
}

int16_t *side_count(game_t *g, int owner, int kind)
{
    if (kind < KIND_PEASANT || kind >= KIND_PEASANT + SIDE_KINDS) {
        return &g->sides[SIDES].count[0];
    }

    return &g->sides[slot_of(owner)].count[kind - KIND_PEASANT];
}

int side_army(game_t *g, int owner)
{
    int army = 0;

    for (int kind = KIND_SWORDSMEN; kind <= KIND_SPY; kind++) {
        army += *side_count(g, owner, kind);
    }

    return army;
}

static void renew(game_t *g, int number)
{
    if (number >= 0 && number <= MAX_OBJECTS) {
        g->serials[number] = ++g->next_serial;
    }
}

void objects_renew(game_t *g)
{
    for (int i = 1; i <= MAX_OBJECTS; i++) {
        renew(g, i);
    }
}

void object_init(game_t *g, int number, const object_model_t *model)
{
    object_t *o = object_at(g, number);

    o->x = (int16_t)model->x;
    o->y = (int16_t)model->y;
    o->image = (int16_t)(model->image >= FIRST_SIDE_IMAGE ? model->image + SIDE_IMAGES * model->owner : model->image);
    o->frame = 0;
    o->kind = (int8_t)model->kind;
    o->mode = MODE_BUZZER;
    o->order = ORDER_NONE;
    memset(o->extra.bytes, 0, EXTRA_CLEARED);
    o->building = model->building;
    o->owner = (uint8_t)model->owner;
    o->facing = 0;
    o->hp = (int16_t)model->hp;
    o->strength = (int16_t)model->strength;
    renew(g, number);
}

object_t *object_new(game_t *g, const object_model_t *model)
{
    int number = 1;

    while (number <= g->object_count && g->objects[number].kind != KIND_FREE) {
        number++;
    }

    if (number > MAX_OBJECTS) {
        game_fail(g, "Error #3: the island has no room for more than 500 objects.");
        return &g->objects[0];
    }

    if (number > g->object_count) {
        g->object_count++;
    }

    object_init(g, number, model);
    g->objects[number].full_hp = (int16_t)model->hp;
    g->last_created = (int16_t)number;
    return &g->objects[number];
}

object_t *effect_new(game_t *g, object_kind_t kind, int image, int x, int y)
{
    object_model_t model = {KIND_GONE, 0, 0, 0, OWNER_PLAYER, 0, 0, false};

    model.kind = kind;
    model.image = image;
    model.x = x;
    model.y = y;
    return object_new(g, &model);
}

object_t *unit_new(game_t *g, int x, int y, int image, object_kind_t kind, object_order_t order, int owner)
{
    object_model_t model = {KIND_GONE, 0, 0, 0, OWNER_PLAYER, 0, 0, false};

    model.kind = kind;
    model.image = image;
    model.x = x;
    model.y = y;
    model.owner = owner;
    model.hp = hit_points_of(kind);
    model.strength = least_strength_of(kind);

    object_t *o = object_new(g, &model);

    o->order = (int8_t)order;
    (*side_count(g, owner, kind))++;

    if (kind == KIND_PEASANT) {
        o->extra.unit.work_left = 10 * YEAR;
    }

    o->mode = MODE_READY;
    return o;
}

object_t *building_new(game_t *g, int x, int y, object_kind_t kind, int owner)
{
    object_model_t model = {KIND_GONE, 0, 0, 0, OWNER_PLAYER, 0, 0, true};

    model.kind = kind;
    model.image = picture_of(kind);
    model.x = x;
    model.y = y;
    model.owner = owner;
    model.hp = hit_points_of(kind);

    object_t *o = object_new(g, &model);

    building_set_up(g, o);
    return o;
}

/* A home is as its owner's level has it. */
static void set_up_home(game_t *g, object_t *o)
{
    int level = player_of(g, o)->level;

    if (level != 1 && level != 2) {
        return;
    }

    o->image = level == 1 ? IMAGE_HOME_1 : IMAGE_HOME_2;
    o->hp = (int16_t)(hit_points_of(KIND_HOME) * (level + 1));
    o->full_hp = o->hp;
}

void building_set_up(game_t *g, object_t *object)
{
    bool large = object->kind == KIND_CASTLE || object->kind == KIND_FORTRESS;

    object->y = (int16_t)(object->y - object->y % TILE_SIZE + TILE_SIZE / 2);
    object->x = (int16_t)(object->x - object->x % TILE_SIZE + TILE_SIZE / 2);

    if (large) {
        object->kind = KIND_TOWER;
    }

    if (object->kind == KIND_HOME) {
        set_up_home(g, object);
    } else if (object->kind == KIND_TOWER) {
        extra_set_word(object->extra.building.capacity, large ? 6 : 2);
        extra_set_word(object->extra.building.reach, large ? 144 : 96);
    }

    object->extra.building.real_kind = object->kind;
    (*side_count(g, object->owner, object->kind))++;

    if (object->kind == KIND_TOWER) {
        object->y += 2;
    } else if (object->kind == KIND_STATUE) {
        object->y -= 2;
    }

    if (object->kind == KIND_HOME) {
        land_add_home(g, object->x, object->y);
    } else {
        land_add_building(g, object->x, object->y);
    }
}

void ship_new(game_t *g, int x, int y, int owner)
{
    x -= 10;

    object_t *front = effect_new(g, KIND_SHIP, IMAGE_SHIP_FRONT, x, y);

    front->owner = (uint8_t)owner;
    front->mode = MODE_SAIL_IN;

    object_t *rear = effect_new(g, KIND_SHIP, IMAGE_SHIP_REAR, x, y + 2);

    rear->owner = (uint8_t)owner;
    rear->mode = MODE_SHIP_REAR;
    front->extra.unit.follow = g->last_created;
    g->sides[OWNER_PLAYER].home_y = (int16_t)(y + 20);
    g->sides[OWNER_PLAYER].home_x = 40;
}
