#include "isle/game/buildings.h"

#include <stdio.h>

#include "isle/game/bar.h"
#include "isle/game/find.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/orders.h"
#include "isle/game/repairs.h"
#include "isle/game/tables.h"
#include "isle/game/units.h"

enum {
    IMAGE_BLAST = 23,
    IMAGE_MILL_SITE = 68,
    FOUNTAIN_HP = 15,
    FOUNTAIN_TRIES = 100000,
    LAST_STAGE = 3, /* the frame of a site as it begins */
    LONG_BOW_STRENGTH = 5,
    OIL_GAIN = 4,
    MESSAGE_LOST = 1,
    MESSAGE_CANNOT_PAY = 3,
    MESSAGE_OIL = 12,
    MESSAGE_HEALING = 13,
    MESSAGE_LOOT = 54
};

/* ---- fountains ---- */

/* The original looked for ever; an edited map may have no such place. */
static void find_fountain_place(game_t *g, int *x, int *y)
{
    int column = 0, row = 0, tries = 0;
    bool fertile = false;

    while (!fertile && tries < FOUNTAIN_TRIES) {
        column = game_random(g, g->map.width - 20) + 10;
        row = game_random(g, g->map.height - 12) + 6;
        fertile = g->assets->tiles.infos[land_tile(g, column * g->map.height + row)].terrain >= GROUND_FERTILE;
        tries++;
    }

    *x = column * TILE_SIZE + game_random(g, 4) * 4;
    *y = row * TILE_SIZE + 12;
}

static object_model_t fountain_model(game_t *g, int copy)
{
    object_model_t model = {KIND_UNCLAIMED, IMAGE_FOUNTAIN, 0, 0, 0, FOUNTAIN_HP, 0, true};

    find_fountain_place(g, &model.x, &model.y);
    model.owner = copy;
    return model;
}

static void complete_fountain(object_t *o, int kind, int copy)
{
    o->full_hp = o->hp;
    o->owner = OWNER_NOBODY;
    o->extra.building.real_kind = (int8_t)kind;
    o->extra.unit.post_x = (int16_t)copy;
}

void fountain_new(game_t *g, object_kind_t kind, int copy)
{
    object_model_t model = fountain_model(g, copy);

    complete_fountain(object_new(g, &model), kind, copy);
}

/* What bursts comes up again elsewhere. MoveFountain, ISLE 1000:0e3f */
static void move_fountain(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    int kind = o->extra.building.real_kind, copy = o->extra.unit.post_x & 0xFF;
    object_model_t model = fountain_model(g, copy);

    object_init(g, number, &model);
    complete_fountain(o, kind, copy);
}

/* ---- the fall ---- */

/* A piece of debris for each row of its picture, each a pixel higher than the one before. BurstObject,
 * ISLE 1000:425b */
static void burst(game_t *g, int kind, int x, int y)
{
    int height = g->images.map[picture_of(kind)].box_h;

    for (int i = 1; i <= height; i++) {
        object_t *piece = effect_new(g, KIND_PARTICLE, debris[kind - KIND_HOME][0], x + game_random(g, 9) - 4, y);

        piece->frame = (int16_t)game_random(g, 2);
        piece->step_x = (int16_t)(game_random(g, 16) - 8);
        piece->step_y = (int16_t)(-6 - game_random(g, 2));
        piece->extra.air.height = (int16_t)i;
    }
}

/* The enemy's castle has a treasure. */
static void take_loot(game_t *g)
{
    int loot = game_random(g, 450) + 50;
    char text[80];

    snprintf(text, sizeof text, "%d%s", loot, text_message((language_t)g->language, MESSAGE_LOOT));
    bar_add_message(g, text);
    g->players[OWNER_PLAYER].money += loot * DOLLAR;
    bar_show_money(g, OWNER_PLAYER);
}

/* From here on the time that the remains stay lies over the kind that it was. */
static void collapse(game_t *g, object_t *o)
{
    int real_kind = o->extra.building.real_kind;

    sound_request_at(g, EFFECT_COLLAPSE, o->x, o->y);
    burst(g, o->kind, o->x, o->y);

    object_t *blast = effect_new(g, KIND_BLAST, IMAGE_BLAST, o->x, o->y);

    blast->hp = 3;
    blast->full_hp = 3;
    blast->frame = -1;
    o->kind = KIND_RUBBLE;

    if (real_kind == KIND_WIND_MILL) {
        o->image += 2;
    }

    o->frame = LAST_STAGE;
    o->extra.unit.resident = g->island == LAST_ISLAND ? 255 : 18;
}

bool building_stands(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->hp != 0) {
        return true;
    }

    if (o->owner == OWNER_COMPUTER && o->kind == KIND_TOWER && o->image == IMAGE_CASTLE && g->island < LAST_ISLAND) {
        take_loot(g);
    }

    (*side_count(g, o->owner, o->extra.building.real_kind))--;

    if (g->mark_kind == 1 && g->marked_unit == number) {
        g->mark_kind = 0;
    }

    if (o->owner == OWNER_PLAYER) {
        bar_add_kind_message(g, o->extra.building.real_kind, MESSAGE_LOST);
    }

    if (o->kind == KIND_SITE) {
        o->kind = KIND_GONE;
        o->extra.unit.resident = 3;
    } else {
        collapse(g, o);
    }

    if (o->image == IMAGE_HOME || o->image == IMAGE_HOME_1 || o->image == IMAGE_HOME_2) {
        land_remove_home(g, o->x, o->y);
    } else {
        land_remove_building(g, o->x, o->y);
    }

    return false;
}

void turn_remains(object_t *o)
{
    if (o->extra.unit.resident == 0) {
        o->kind = KIND_FREE;
    } else {
        o->extra.unit.resident--;
    }
}

/* ---- money ---- */

void player_take_money(player_t *player, int amount)
{
    player->money = player->money < amount ? 0 : player->money - amount;
}

void building_ruin(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->kind == KIND_WIND_MILL) {
        o->image = IMAGE_MILL_SITE;
    }

    o->kind = KIND_SITE;
    extra_set_word(o->extra.building.site_timer, 0);
    extra_set_word(o->extra.building.next_stage, 5);
}

/* An owner who cannot pay is left with a dollar. PayUpkeep, ISLE 1000:3b26 */
void turn_upkeep(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    player_t *owner = player_of(g, o);
    int cost = upkeep_of(o->kind);

    if (owner->money >= cost) {
        owner->money -= cost;
        owner->spending = (int16_t)(owner->spending + cost);
    } else {
        building_ruin(g, number);
        owner->money = DOLLAR;

        /* The original also tells it of the computer (defect 18). */
        if (o->owner == OWNER_PLAYER || !repair_is_on(g, REPAIR_MONEY_MESSAGE)) {
            bar_add_numbered_message(g, MESSAGE_CANNOT_PAY);
        }
    }

    if (g->turn_mod24 == 0 && o->hp < o->full_hp) {
        o->hp++;
    }
}

/* ---- a site ---- */

void building_start(game_t *g, int builder, object_kind_t kind)
{
    object_t *o = object_at(g, builder);

    player_take_money(player_of(g, o), price_of(kind) * DOLLAR);
    bar_show_money(g, OWNER_PLAYER);

    object_t *site = building_new(g, o->x, o->y, kind, o->owner);

    o->x = site->x;
    o->y = (int16_t)(site->y + 1);
    extra_set_word(site->extra.building.next_stage, (int16_t)build_time_of(site->kind));
    extra_set_word(site->extra.building.site_timer, 2);
    site->frame = LAST_STAGE;
    site->kind = KIND_SITE;
    o->extra.unit.site_or_shot = g->last_created;
    o->facing = 0;
    o->mode = MODE_BUILDING;
    o->order = ORDER_BUILD;
}

/* It falls down a stage when the time runs out; a builder drives the time up, to the next stage. */
void turn_site(game_t *g, int number)
{
    if (!building_stands(g, number)) {
        return;
    }

    object_t *o = object_at(g, number);
    int16_t stage = extra_word(o->extra.building.next_stage);
    int16_t timer = (int16_t)(extra_word(o->extra.building.site_timer) - 1);

    if (timer == -1) {
        timer = (int16_t)(stage - 1);

        if (o->frame == LAST_STAGE) {
            o->hp = 0;
        } else {
            o->frame++;
        }
    }

    if (timer >= stage) {
        timer = 0;
        o->frame--;

        if (o->frame == 0) {
            extra_set_word(o->extra.building.next_stage, 0);
            o->kind = o->extra.building.real_kind;

            if (o->kind == KIND_WIND_MILL) {
                o->image -= 2;
            }
        }
    }

    extra_set_word(o->extra.building.site_timer, timer);
}

/* ---- finished ones ---- */

/* "next_stage" is the time since the last peasant. He goes farming at once. */
void turn_home(game_t *g, int number)
{
    if (!building_stands(g, number)) {
        return;
    }

    object_t *o = object_at(g, number);
    int waited = extra_word(o->extra.building.next_stage);

    if (side_of(g, o)->grow_limit >= waited) {
        extra_set_word(o->extra.building.next_stage, (int16_t)(waited + 1));
        return;
    }

    order_work(g, unit_new(g, o->x, o->y + 1, picture_of(KIND_PEASANT), KIND_PEASANT, ORDER_NONE, o->owner));
    extra_set_word(o->extra.building.next_stage, 0);
}

/* The computer pays here; the player paid in the window. */
static void train_for_computer(game_t *g, object_t *o)
{
    plan_t *plan = &g->plan;

    if (o->owner != OWNER_COMPUTER || plan->want_unit == 0 || trainer_of(plan->want_unit) != o->kind) {
        return;
    }

    if (plan->want_unit == KIND_ARCHER && g->island >= 7) {
        plan->want_unit = KIND_LONG_BOW;
    }

    o->extra.training.to_train = plan->want_unit;
    g->players[OWNER_COMPUTER].money -= price_of(plan->want_unit) * DOLLAR;
    plan->want_unit = 0;
}

/* Units of the player's trained race, and the computer's on the later islands, do not begin as recruits. */
static void give_training(const game_t *g, object_t *unit, object_kind_t kind)
{
    if (unit->owner == OWNER_COMPUTER && g->island >= 8) {
        unit->strength = (int16_t)best_strength_of(kind);
    } else if ((unit->owner == OWNER_COMPUTER && g->island >= 5) ||
               (unit->owner == OWNER_PLAYER && g->players[OWNER_PLAYER].race == RACE_TRAINED)) {
        unit->strength = (int16_t)unit_half_strength(kind);
    }
}

void turn_training_building(game_t *g, int number)
{
    if (!building_stands(g, number)) {
        return;
    }

    object_t *o = object_at(g, number);

    train_for_computer(g, o);

    int trained = o->extra.training.to_train;

    if (trained == 0) {
        return;
    }

    object_kind_t kind = trained == KIND_LONG_BOW ? KIND_ARCHER : (object_kind_t)trained;
    object_t *unit = unit_new(g, o->x, o->y + 1, picture_of(trained), kind, ORDER_NONE, o->owner);

    if (trained == KIND_LONG_BOW) {
        unit->strength = LONG_BOW_STRENGTH;
    }

    o->extra.training.to_train = 0;

    /* In the original this takes the extra strength of a Long Bow away again (defect 8). */
    if (trained != KIND_LONG_BOW || !repair_is_on(g, REPAIR_LONG_BOW)) {
        give_training(g, unit, kind);
    }

    if (o->owner == OWNER_COMPUTER) {
        order_first(g, g->last_created);
    }
}

void turn_wind_mill(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (building_stands(g, number)) {
        o->frame = (int16_t)((o->frame + 1) % 3);
    }
}

/* It belongs to the first who comes to it. */
void turn_unclaimed_fountain(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    find_nearest_enemy(g, number);

    if (g->touching == 0) {
        return;
    }

    o->kind = o->extra.building.real_kind;
    o->owner = object_at(g, g->touching)->owner;

    if (o->owner == OWNER_PLAYER) {
        bar_add_numbered_message(g, o->kind == KIND_OIL ? MESSAGE_OIL : MESSAGE_HEALING);
    }

    o->frame = 0;
}

void turn_fountain(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->hp == 0) {
        burst(g, o->kind, o->x, o->y);
        move_fountain(g, number);
        return;
    }

    if (o->frame < 2) {
        o->frame++;
    } else {
        o->frame = (int16_t)((o->frame - 1) % 3 + 2);
    }

    if (o->kind == KIND_OIL) {
        player_of(g, o)->money += OIL_GAIN;
    }
}
