#include "isle/game/orders.h"

#include "isle/game/find.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/pick.h"
#include "isle/game/tables.h"
#include "isle/game/walk.h"

void order_go(object_t *o, int target)
{
    o->extra.unit.follow = (int16_t)target;
    o->order = ORDER_GO_TO;
    o->mode = MODE_DUCH;
}

void order_attack(object_t *o, int target)
{
    o->extra.unit.follow = (int16_t)target;
    o->order = ORDER_ATTACK;
    o->mode = MODE_DUCH;
}

static void stay_here(object_t *o, object_order_t order)
{
    o->order = (int8_t)order;
    o->extra.unit.post_x = o->x;
    o->extra.unit.post_y = o->y;
    o->mode = MODE_READY;
    o->extra.unit.follow = 0;
}

void order_defend(object_t *o)
{
    stay_here(o, ORDER_DEFEND);
}

void order_default(object_t *o)
{
    stay_here(o, o->owner == OWNER_PLAYER ? ORDER_DEFEND : ORDER_WAIT_ATTACK);
}

void order_work(game_t *g, object_t *o)
{
    o->order = ORDER_WORK;
    o->mode = MODE_READY;
    o->extra.unit.post_x = (int16_t)(o->x - o->x % TILE_SIZE);
    o->extra.unit.post_y = (int16_t)(o->y - o->y % TILE_SIZE + TILE_SIZE / 2);
    o->dest_x = o->extra.unit.post_x;
    o->dest_y = o->extra.unit.post_y;
    o->extra.unit.follow = crop_cells[game_random(g, CROP_COUNT)];
}

/* ---- a place for a home ---- */

/* Sends it there if a home can stand there. OrderGoSettle, ISLE 1000:4069 */
static bool try_site(const game_t *g, object_t *o, int x, int y)
{
    if (!land_can_build(g, x, y, KIND_HOME)) {
        return false;
    }

    o->dest_x = (int16_t)x;
    o->dest_y = (int16_t)y;
    o->order = ORDER_GO_SETTLE;
    o->mode = MODE_DUCH;
    return true;
}

/* Along a side of a ring: so many cells across, moving x. */
static bool try_row(const game_t *g, object_t *o, int *x, int y, int cells, int direction)
{
    for (; cells > 0; cells--) {
        if (try_site(g, o, *x, y)) {
            return true;
        }

        *x += direction * TILE_SIZE;
    }

    return false;
}

/* The same downwards or upwards, two cells wide: the second one is on the side given. */
static bool try_column(const game_t *g, object_t *o, int x, int *y, int cells, int direction)
{
    for (; cells > 0; cells--) {
        if (try_site(g, o, x, *y) || try_site(g, o, x + direction * TILE_SIZE, *y)) {
            return true;
        }

        *y += direction * TILE_SIZE;
    }

    return false;
}

/* Three rings, each wider than the one before. */
void order_settle(game_t *g, object_t *o)
{
    int half_width = 5, half_height = 4;
    int x = o->x - half_width * TILE_SIZE, y = o->y - half_height * TILE_SIZE;

    x = x - x % TILE_SIZE + 8;
    y = y - y % TILE_SIZE + 7;

    for (; half_width < 10; half_width += 2, half_height++) {
        if (try_row(g, o, &x, y, half_width * 2 - 1, 1) || try_column(g, o, x, &y, half_height * 2, 1) ||
            try_row(g, o, &x, y, half_width * 2 - 1, -1) || try_column(g, o, x, &y, half_height * 2, -1)) {
            return;
        }

        x -= 2 * TILE_SIZE;
        y -= TILE_SIZE;
    }

    order_work(g, o);
}

/* ---- to a point ---- */

/* Whether it has something to do at an object of its own side. */
static bool is_place_for(const object_t *o, const object_t *target)
{
    if (target->kind == KIND_TEMPLE || target->kind == KIND_HEALING) {
        return true;
    }

    if (target->kind == KIND_TOWER) {
        return o->kind >= KIND_MONK;
    }

    return o->kind == KIND_MONK && o->strength == 2 && target->kind >= KIND_PEASANT && target->kind <= KIND_SPY;
}

static bool can_attack(const object_t *o, const object_t *target)
{
    if ((o->kind >= KIND_SWORDSMEN && o->kind <= KIND_ELEPHANT) || o->kind == KIND_SPY) {
        return true;
    }

    if (o->kind == KIND_RAM) {
        return target->building;
    }

    return o->kind == KIND_MONK && (target->kind == KIND_PEASANT || target->kind == KIND_HOME);
}

static void go_to_point(game_t *g, object_t *o, int x, int y, bool spread)
{
    if (spread) {
        x = x - x % TILE_SIZE + game_random(g, 8) * 2;
        y = y - y % TILE_SIZE + game_random(g, TILE_SIZE);
    }

    walk_to(g, o, x, y);
    o->order = ORDER_GO;
}

void order_to_point(game_t *g, int number, const pick_t *pick, bool spread)
{
    object_t *o = object_at(g, number);
    bool was_inside = o->order == ORDER_TRAIN;
    int nth = 1, found = pick_nth(g, pick, nth);

    while (found != 0) {
        const object_t *target = object_at(g, found);

        if (target->owner == o->owner ? is_place_for(o, target) : can_attack(o, target)) {
            order_go(o, found);
            break;
        }

        nth++;
        found = pick_nth(g, pick, nth);
    }

    if (found == 0) {
        go_to_point(g, o, pick->x, pick->y, spread);
    }

    if (was_inside && o->order != ORDER_TRAIN) {
        unit_leave_building(g, number);
    }
}

void order_from_group(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    pick_t dragon = pick_place(g->dragons[OWNER_PLAYER].x, g->dragons[OWNER_PLAYER].y);

    switch (g->group_command) {
    case COMMAND_RELEASE:
        o->extra.unit.resident = 0;
        break;
    case ORDER_GO:
        order_to_point(g, number, &dragon, true);
        break;
    case ORDER_ATTACK:
        if (o->kind != KIND_RAM) {
            o->order = ORDER_ATTACK;
            o->extra.unit.follow = 0;
        }

        break;
    case ORDER_DEFEND:
        order_defend(o);
        break;
    default:
        break;
    }
}

/* ---- the computer's ---- */

/* An archer goes into a tower with room. The others guard the peasants as long as there are posts, and after that wait
 * for an attack. */
void order_first(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->kind == KIND_MONK) {
        o->order = ORDER_WAIT_ATTACK;
        return;
    }

    if (o->kind == KIND_ARCHER && *side_count(g, o->owner, KIND_TOWER) > 0) {
        int tower = find_emptiest_tower(g, o->owner);

        if (tower > 0) {
            order_go(o, tower);
            return;
        }
    }

    int peasant = find_threatened_peasant(g, o->owner, 200);

    if (peasant == 0) {
        order_default(o);
        return;
    }

    o->extra.unit.post_x = (int16_t)(g->objects[peasant].x + game_random(g, 8) - 4);
    o->extra.unit.post_y = (int16_t)(g->objects[peasant].y + 3 + game_random(g, 3));
    o->order = ORDER_WAIT_ATTACK;

    if (g->plan.free_posts > 0) {
        o->order = ORDER_DEFEND;
        g->plan.free_posts--;
    }

    o->mode = MODE_READY;
}

void unit_mark(game_t *g, int number)
{
    g->mark_kind = 1;
    g->marked_unit = (int16_t)number;
}

void unit_leave_building(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    uint8_t *occupants = object_at(g, o->extra.unit.resident)->extra.building.occupants;

    extra_set_word(occupants, (int16_t)(extra_word(occupants) - 1));
    o->y = (int16_t)(o->y + 2 + game_random(g, 4));
    o->x = (int16_t)(o->x - 4 + game_random(g, 5) * 2);

    if (o->order == ORDER_TRAIN) {
        o->order = ORDER_DEFEND;
    }

    if (o->order == ORDER_DEFEND || o->order == ORDER_WAIT_ATTACK) {
        o->extra.unit.post_x = o->x;
        o->extra.unit.post_y = o->y;
    }

    o->extra.unit.resident = 0;
    o->frame = 0;
}
