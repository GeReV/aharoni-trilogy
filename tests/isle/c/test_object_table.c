/* Creating objects: what a new one sets and what it keeps of its slot. */
#include "isle/game/object_table.h"
#include "tests/common/check.h"

static game_t g;

static void start(void)
{
    memset(&g, 0, sizeof g);
    g.map.width = 50;
    g.map.height = 60;
}

static void a_new_object_keeps_old_bytes(void)
{
    static const object_model_t model = {KIND_BLAST, 23, 100, 200, 0, 7, 9, true};
    object_t *o = &g.objects[1];

    start();
    g.object_count = 2;
    memset(g.objects, 0x55, 3 * sizeof g.objects[0]);
    o->kind = KIND_FREE;
    CHECK(object_new(&g, &model) == o && g.last_created == 1 && g.object_count == 2);
    CHECK(o->x == 100 && o->y == 200 && o->image == 23 && o->frame == 0 && o->kind == KIND_BLAST && o->mode == 0);
    CHECK(o->order == ORDER_NONE && o->building && o->owner == 0 && o->facing == 0 && o->hp == 7 && o->full_hp == 7);
    CHECK(o->strength == 9 && o->step_x == 0x5555 && o->step_y == 0x5555 && o->dest_x == 0x5555);

    for (int i = 0; i < OBJECT_EXTRA_SIZE; i++) {
        CHECK(o->extra.bytes[i] == (i < 12 ? 0 : 0x55));
    }

    CHECK(object_new(&g, &model) == &g.objects[3] && g.object_count == 3);
}

static void units(void)
{
    object_t *o;

    start();
    o = unit_new(&g, 10, 20, 118, KIND_PEASANT, ORDER_NONE, 1);
    CHECK(o->image == 118 + 178 && o->extra.unit.work_left == 640 && o->mode == MODE_READY && o->hp == 30);
    CHECK(g.sides[1].count[0] == 1 && g.sides[0].count[0] == 0 && !o->building);
    o = unit_new(&g, 10, 20, 257, KIND_ELEPHANT, ORDER_GO, 0);
    CHECK(o->image == 257 && o->strength == 10 && o->hp == 140 && o->order == ORDER_GO);
    CHECK(o->extra.unit.work_left == 0 && *side_count(&g, 0, KIND_ELEPHANT) == 1 && object_number(&g, o) == 2);
}

static void buildings(void)
{
    object_t *o;

    start();
    o = building_new(&g, 165, 165, KIND_CASTLE, 0);
    CHECK(o->kind == KIND_TOWER && o->x == 168 && o->y == 170 && o->image == 62 && o->hp == 240);
    CHECK(extra_word(o->extra.building.capacity) == 6 && extra_word(o->extra.building.reach) == 144);
    CHECK(o->extra.building.real_kind == KIND_TOWER && *side_count(&g, 0, KIND_TOWER) == 1);
    CHECK(g.block_count[10 * 60 + 10] == 1 && o->building);
    o = building_new(&g, 400, 400, KIND_TOWER, 1);
    CHECK(extra_word(o->extra.building.capacity) == 2 && extra_word(o->extra.building.reach) == 96);
    o = building_new(&g, 500, 400, KIND_STATUE, 0);
    CHECK(o->y == 400 + 8 - 2);

    static const int images[3] = {85, 34, 89}, hp[3] = {50, 100, 150};

    for (int level = 0; level < 3; level++) {
        g.players[1].level = (uint8_t)level;
        o = building_new(&g, 100, 600, KIND_HOME, 1);
        CHECK(o->image == images[level] && o->hp == hp[level] && o->full_hp == hp[level]);
    }
}

static void a_ship(void)
{
    start();
    ship_new(&g, 0, 540, 0);
    CHECK(g.object_count == 2 && g.last_created == 2 && g.objects[1].mode == MODE_SAIL_IN);
    CHECK(g.objects[1].x == -10 && g.objects[2].y == 542 && g.objects[2].mode == MODE_SHIP_REAR);
    CHECK(g.objects[1].extra.unit.follow == 2 && g.sides[0].home_x == 40 && g.sides[0].home_y == 560);
}

static void references_that_lead_nowhere(void)
{
    object_t nobody = {0};

    start();
    CHECK(object_at(&g, 0) == g.objects && object_at(&g, 500) == &g.objects[500] && g.outside_lookups == 0);
    CHECK(object_at(&g, -3) == g.objects && object_at(&g, 501) == g.objects && g.outside_lookups == 2);
    nobody.owner = OWNER_NOBODY;
    CHECK(side_of(&g, &nobody) == &g.sides[2] && player_of(&g, &nobody) == &g.players[2]);
    CHECK(side_count(&g, 0, KIND_OIL) != side_count(&g, 0, KIND_WIND_MILL));
}

int main(void)
{
    a_new_object_keeps_old_bytes();
    units();
    buildings();
    a_ship();
    references_that_lead_nowhere();
    return check_result();
}
