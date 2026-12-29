/* The two area maps, the crops and the ground, on a map of 50 by 60 cells. */
#include "isle/game/land.h"
#include "tests/common/check.h"

enum {
    W = 50,
    H = 60,
    WATER = 0,
    SAND = 60,
    GRASS = TILE_GRASS
};

static game_t g;
static assets_t assets;

static void start(void)
{
    memset(&g, 0, sizeof g);
    memset(&assets, 0, sizeof assets);
    g.assets = &assets;
    g.map.width = W;
    g.map.height = H;
    assets.tiles.count = 219;
    assets.tiles.infos[SAND].terrain = 3;

    for (int i = GRASS; i < SAND; i++) {
        assets.tiles.infos[i].terrain = 4;
    }

    for (int i = TILE_FIRST_CROP; i < 219; i++) {
        assets.tiles.infos[i].terrain = 4;
    }

    memset(g.map.cells, GRASS, sizeof g.map.cells);
}

static int sum(const uint8_t *counts)
{
    int total = 0;

    for (int i = 0; i < MAX_MAP_CELLS; i++) {
        total += counts[i];
    }

    return total;
}

static int at(const uint8_t *counts, int column, int row)
{
    return counts[column * H + row];
}

static void a_building_in_the_middle(void)
{
    start();
    g.map.cells[10 * H + 10] = TILE_FIRST_CROP + 1;
    land_add_building(&g, 10 * 16 + 8, 10 * 16 + 8);
    CHECK(sum(g.block_count) == 9 && sum(g.build_count) == 9);
    CHECK(at(g.block_count, 9, 9) == 1 && at(g.block_count, 11, 11) == 1 && at(g.block_count, 12, 11) == 0);
    CHECK(g.map.cells[10 * H + 10] == GRASS);
    land_add_home(&g, 20 * 16 + 8, 20 * 16 + 8);
    CHECK(sum(g.block_count) == 18 && sum(g.build_count) == 9 + 63);
    CHECK(at(g.build_count, 16, 17) == 1 && at(g.build_count, 24, 23) == 1 && at(g.build_count, 25, 23) == 0);
    land_remove_home(&g, 20 * 16 + 8, 20 * 16 + 8);
    land_remove_building(&g, 10 * 16 + 8, 10 * 16 + 8);
    CHECK(sum(g.block_count) == 0 && sum(g.build_count) == 0);
}

/* The original makes the rectangle smaller at the left and the top, but does not move it, so it begins in the column or at
 * the end of the column before. At the bottom it takes the map's width for its height. */
static void at_the_edges_the_original_is_wrong(void)
{
    start();
    land_add_building(&g, 8, 10 * 16 + 8); /* column -1 to 1 */
    CHECK(sum(g.block_count) == 3 && at(g.block_count, 0, 9) == 1 && at(g.block_count, 0, 11) == 1);

    start();
    land_add_building(&g, 10 * 16 + 8, 8); /* row -1 to 1: begins at the end of column 8 */
    CHECK(sum(g.block_count) == 6 && at(g.block_count, 8, H - 1) == 1 && at(g.block_count, 9, 0) == 1);
    CHECK(at(g.block_count, 9, 1) == 0 && at(g.block_count, 11, 0) == 1);

    start();
    land_add_building(&g, (W - 1) * 16 + 8, (H - 1) * 16 + 8); /* runs over the far edge, into unused memory */
    CHECK(at(g.block_count, W - 1, H - 1) == 1 && at(g.block_count, W, 0) == 1 && sum(g.block_count) == 9);

    start();
    land_add_home(&g, W * 16 + 5 * 16, 10 * 16); /* column W + 1 on: width 9 - (W + 1) + W - 1 = 7 */
    CHECK(sum(g.build_count) == 7 * 7);
}

static void nothing_is_written_outside(void)
{
    static const int places[] = {-32000, -500, 0, 8, 500, 32000};

    start();

    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            land_add_home(&g, places[i], places[j]);
            land_add_building(&g, places[i], places[j]);
            land_remove_home(&g, places[i], places[j]);
            land_remove_building(&g, places[i], places[j]);
        }
    }

    CHECK(g.map.width == W && g.view_x == 0); /* the sanitizers see the rest */
}

/* It is counted down from cells that were never counted up: the original does not clip here. */
static void taking_away_does_not_clip(void)
{
    start();
    land_add_building(&g, 8, 10 * 16 + 8);
    land_remove_building(&g, 8, 10 * 16 + 8);
    CHECK(at(g.block_count, 0, 9) == 0 && at(g.block_count, 1, 9) == 255);
}

static void rebuild(void)
{
    start();
    g.object_count = 3;
    g.objects[1].building = g.objects[2].building = g.objects[3].building = true;
    g.objects[1].x = g.objects[1].y = 10 * 16;
    g.objects[2].x = g.objects[2].y = 20 * 16;
    g.objects[1].kind = KIND_SITE;
    g.objects[1].extra.building.real_kind = KIND_HOME;
    g.objects[2].kind = KIND_TOWER;
    g.objects[2].extra.building.real_kind = KIND_TOWER;
    g.objects[3].kind = KIND_RUBBLE;
    g.build_count[0] = 7;
    land_rebuild(&g);
    CHECK(sum(g.build_count) == 63 + 9 && sum(g.block_count) == 18);
}

static void crops_grow_until_they_are_ripe(void)
{
    static const uint8_t sown[3] = {0xCC, 0xD1, 0xD6};

    start();

    for (int i = 0; i < 3; i++) {
        memset(g.map.cells, sown[i], sizeof g.map.cells);

        for (int j = 0; j < 3000; j++) {
            land_grow_crops(&g);
        }

        for (int j = 0; j < MAX_MAP_CELLS; j++) {
            CHECK(g.map.cells[j] == (j < W * H ? sown[i] + 3 : sown[i]));
        }

        memset(g.map.cells, sown[i] + 4, sizeof g.map.cells); /* reaped */

        for (int j = 0; j < 1500; j++) {
            land_grow_crops(&g);
        }

        CHECK(g.map.cells[0] == GRASS && g.map.cells[W * H - 1] == GRASS);
    }
}

static void ground(void)
{
    start();
    g.map.cells[0] = SAND;
    g.map.cells[1] = WATER;
    CHECK(land_ground_at(&g, 8, 8) == 3 && land_ground_at(&g, 8, 24) == 0 && land_ground_at(&g, 24, 8) == 4);
    CHECK(land_ground_at(&g, -32000, 0) == 0 && land_ground_at(&g, W * 16, 0) == 0);
    CHECK(land_can_build(&g, 24, 8, KIND_HOME) && !land_can_build(&g, 8, 8, KIND_HOME));
    CHECK(land_can_build(&g, 8, 8, KIND_TOWER) && !land_can_build(&g, 8, 24, KIND_TOWER));
    CHECK(!land_can_build(&g, -500, -500, KIND_TOWER) && !land_can_build(&g, 32000, 32000, KIND_HOME));
    g.build_count[H] = 1;
    CHECK(!land_can_build(&g, 24, 8, KIND_HOME) && land_can_build(&g, 24, 8, KIND_TOWER));
    g.block_count[H] = 1;
    CHECK(!land_can_build(&g, 24, 8, KIND_TOWER));
    CHECK(land_tile(&g, -1) == 0 && land_tile(&g, MAX_MAP_CELLS) == 0 && g.outside_lookups == 2);
}

int main(void)
{
    a_building_in_the_middle();
    at_the_edges_the_original_is_wrong();
    nothing_is_written_outside();
    taking_away_does_not_clip();
    rebuild();
    crops_grow_until_they_are_ripe();
    ground();
    return check_result();
}
