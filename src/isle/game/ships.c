#include "isle/game/ships.h"

#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/tables.h"
#include "isle/game/units.h"

enum {
    SHIP_LENGTH = 48,
    LANDING_TURNS = 20,
    CREW_KINDS = KIND_RAM - KIND_PEASANT,
    LONG_BOWS = 2,
    LONG_BOW_STRENGTH = 5
};

/* From KIND_PEASANT on: peasants, monks, swordsmen, cavalry, archers, ninjas, elephants. */
static const uint8_t crews[LAST_ISLAND][CREW_KINDS] = {
    {2, 0, 2, 0, 0, 0, 0}, {3, 0, 3, 0, 3, 0, 0}, {2, 0, 1, 2, 2, 0, 0}, {2, 0, 1, 2, 2, 0, 0}, {2, 0, 0, 3, 2, 0, 0},
    {2, 0, 0, 1, 2, 0, 1}, {2, 0, 0, 1, 2, 0, 1}, {2, 0, 0, 1, 0, 0, 1}, {2, 0, 0, 1, 0, 0, 1}, {0, 0, 0, 1, 0, 1, 1},
};

/* They spread out inland; on the last island they attack at once. */
static object_t *land_unit(game_t *g, int x, int y, int side, object_kind_t picture, object_kind_t kind, int spread)
{
    object_t *o = unit_new(g, x, y, picture_of(picture), kind, ORDER_GO, side);

    o->dest_x = (int16_t)(x + 16 + game_random(g, spread) * 2);
    o->dest_y = (int16_t)(game_random(g, 32) + y - 16);

    if (g->island == LAST_ISLAND) {
        o->order = ORDER_ATTACK;
        o->extra.unit.follow = 0;
    }

    return o;
}

/* LandCrew, ISLE 1000:8103 */
static void land_crew(game_t *g, int x, int y, int side)
{
    const uint8_t *crew = crews[g->island >= 1 && g->island <= LAST_ISLAND ? g->island - 1 : 0];

    g->sides[side].home_x = (int16_t)x;

    for (int i = 0; i < CREW_KINDS; i++) {
        object_kind_t kind = (object_kind_t)(KIND_PEASANT + i);

        for (int n = 0; n < crew[i]; n++) {
            object_t *o = land_unit(g, x, y, side, kind, kind, 40);

            if (g->players[OWNER_PLAYER].race == RACE_TRAINED) {
                o->strength = (int16_t)unit_half_strength(kind);
            }
        }
    }

    for (int n = 0; (g->island == 8 || g->island == 9) && n < LONG_BOWS; n++) {
        land_unit(g, x, y, side, KIND_LONG_BOW, KIND_ARCHER, 32)->strength = LONG_BOW_STRENGTH;
    }
}

static void sail_in(game_t *g, object_t *o, object_t *rear)
{
    if (land_ground_at(g, o->x + SHIP_LENGTH + 2, o->y) < GROUND_FIRM) {
        o->x += 2;
        rear->x += 2;
        return;
    }

    o->mode = MODE_LANDING;
    o->extra.unit.resident = LANDING_TURNS;
    land_crew(g, o->x + SHIP_LENGTH, o->y, o->owner < SIDES ? o->owner : SIDES);
    rear->kind = KIND_HIDDEN;
}

static void lie_at_shore(object_t *o, object_t *rear)
{
    o->extra.unit.resident--;

    if (o->extra.unit.resident != 0) {
        return;
    }

    o->mode = MODE_SAIL_OUT;
    rear->kind = KIND_SHIP;
    rear->facing = -1;
    o->x -= 20;
    rear->x += 6;
    o->facing = -1;
}

static void sail_out(object_t *o, object_t *rear)
{
    if (o->x < 0) {
        rear->kind = KIND_FREE;
        o->kind = KIND_FREE;
        return;
    }

    o->x -= 2;
    rear->x -= 2;
}

/* A ship is two objects; the front one, which does everything, follows the rear one. */
void turn_ship(game_t *g, int number)
{
    object_t *o = object_at(g, number), *rear = object_at(g, o->extra.unit.follow);

    switch (o->mode) {
    case MODE_SHIP_REAR:
        o->frame = (int16_t)(1 - o->frame);
        break;
    case MODE_SAIL_IN:
        sail_in(g, o, rear);
        break;
    case MODE_LANDING:
        lie_at_shore(o, rear);
        break;
    case MODE_SAIL_OUT:
        sail_out(o, rear);
        break;
    default:
        break;
    }
}
