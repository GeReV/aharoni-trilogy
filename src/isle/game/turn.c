#include "isle/game/turn.h"

#include <assert.h>
#include <stdio.h>

#include "isle/game/buildings.h"
#include "isle/game/effects.h"
#include "isle/game/object_table.h"
#include "isle/game/ships.h"
#include "isle/game/units.h"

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
    case KIND_MISSILE:
    case KIND_FIRE_BALL:
    case KIND_TIMED:
    case KIND_MONK:
    case KIND_SWORDSMEN:
    case KIND_CAVALRY:
    case KIND_ARCHER:
    case KIND_NINJA:
    case KIND_ELEPHANT:
    case KIND_RAM:
    case KIND_SPY:
        fprintf(stderr, "kind %d has no turn yet\n", o->kind);
        assert(!"a kind without a turn");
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
