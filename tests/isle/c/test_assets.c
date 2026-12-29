/* Loads the folders that tests/isle/tools/make_fixture.py wrote into fixtures/. */
#include <stdio.h>
#include <string.h>

#include "isle/render/assets.h"
#include "tests/common/check.h"

static char error[512];

static assets_t *load(const char *name)
{
    char path[100];

    snprintf(path, sizeof path, "fixtures/%s", name);
    error[0] = '\0';
    return assets_load(path, error, sizeof error);
}

static void sprites_are_as_the_manifest_says(const assets_t *assets)
{
    const sprite_t *sprite = &assets->sheets[SHEET_MAP][3];

    CHECK(sprite->view.width == 7 && sprite->view.height == 5 && sprite->view.stride == 16);
    CHECK(sprite->view.pixels[0] == 25);
    CHECK(sprite->dx == -128 && sprite->dy == 127);
    CHECK(sprite->box_dx == -3 && sprite->box_dy == 4 && sprite->box_w == 40 && sprite->box_h == 30);
    CHECK(assets->sheets[SHEET_UNITS][177].view.width == 16);
    CHECK(assets->sheets[SHEET_BAR][2].view.pixels[17] == 17);
}

static void tiles_and_font(const assets_t *assets)
{
    CHECK(assets->tiles.count == 219);
    CHECK(assets->tiles.tiles[218].width == TILE_SIZE && assets->tiles.tiles[218].height == TILE_SIZE);
    CHECK(assets->tiles.tiles[17].pixels[0] == 17 && assets->tiles.tiles[17].pixels[1] == 47);
    CHECK(assets->tiles.infos[7].terrain == 4 && assets->tiles.infos[7].length == 0);
    CHECK(assets->tiles.infos[5].first == 216 && assets->tiles.infos[5].length == 3);
    CHECK(assets->font.width == 8 && assets->font.height == 8 && assets->font.glyphs[127].pixels[0] == 127);
}

static void maps_are_column_by_column(const assets_t *assets)
{
    const tile_map_t *map = &assets->islands[9].map;

    CHECK(map->width == 37 && map->height == 27);
    CHECK(map->cells[1 * 27 + 0] == 1 && map->cells[0 * 27 + 26] == 26 && map->cells[36 * 27 + 26] == 62);
    CHECK(assets->islands[1].map.cells[68 * 45 + 44] == 112); /* its lines end in CR LF */
}

static void objects_are_as_the_file_says(const assets_t *assets)
{
    const island_t *island = &assets->islands[2];
    const object_t *object = &island->objects[1];

    CHECK(island->object_count == 6);
    CHECK(object->x == 100 && object->y == 50 && object->owner == OWNER_PLAYER && object->kind == KIND_ARCHER);
    CHECK(object->order == ORDER_TRAIN && object->mode == MODE_INSIDE && !object->building && object->facing == -1);
    CHECK(object->step_x == -1 && object->step_y == 2 && object->dest_x == 300 && object->dest_y == -5);
    CHECK(object->image == 175 && object->frame == 2);
    CHECK(object->full_hp == 41 && object->hp == 39 && object->strength == -2);
    CHECK(island->objects[3].building && island->objects[3].extra.building.real_kind == KIND_HOME);
    CHECK(island->objects[3].extra.unit.turn_dir == (int16_t)0xFF00);
    CHECK(island->objects[4].kind == KIND_FREE && island->objects[4].image == 900); /* a free place can hold anything */
    CHECK(island->objects[6].owner == OWNER_NOBODY);
}

static void the_shared_bytes_have_many_names(const assets_t *assets)
{
    object_extra_t extra = assets->islands[2].objects[1].extra;

    CHECK(extra.unit.resident == 0x0201 && extra.unit.follow == 0x0403 && extra.unit.turn_dir == 0x100F);
    CHECK(extra.building.real_kind == 1 && extra_word(extra.building.next_stage) == 0x0302);
    CHECK(extra_word(extra.building.reach) == 0x0B0A);
    CHECK(extra.training.to_train == 6);
    CHECK(extra.air.height == 0x0403);

    extra_set_word(extra.building.occupants, -2);
    CHECK(extra.bytes[5] == 0xFE && extra.bytes[6] == 0xFF && extra_word(extra.building.occupants) == -2);
}

static void sides_are_as_the_file_says(const assets_t *assets)
{
    const side_t *sides = assets->islands[0].sides;

    CHECK(sides[0].grow_limit == 640 && sides[0].home_x == 30 && sides[0].home_y == 40);
    CHECK(sides[1].grow_limit == 641 && sides[1].home_x == 50 && sides[1].home_y == 60);
    CHECK(sides[0].count[KIND_ARCHER - KIND_PEASANT] == 1 && sides[1].count[KIND_HOME - KIND_PEASANT] == 1);
    CHECK(sides[0].count[SIDE_KINDS - 1] == 0);
}

static void a_good_folder_loads(void)
{
    assets_t *assets = load("valid");

    CHECK(assets != NULL);

    if (assets == NULL) {
        fprintf(stderr, "    %s\n", error);
        return;
    }

    sprites_are_as_the_manifest_says(assets);
    tiles_and_font(assets);
    maps_are_column_by_column(assets);
    objects_are_as_the_file_says(assets);
    the_shared_bytes_have_many_names(assets);
    sides_are_as_the_file_says(assets);
    assets_free(assets);
    assets_free(NULL);
}

static void broken_folders_say_where(void)
{
    static const char *const broken[][3] = {
        {"nowhere", "manifest.jsn", "cannot"},
        {"no_manif", "manifest.jsn", "cannot"},
        {"bad_json", "manifest.jsn", "line 3"},
        {"no_game", "manifest.jsn", "game"},
        {"version", "manifest.jsn", "version"},
        {"few", "manifest.jsn", "sheets[1].sprites"},
        {"outside", "sprites/all.png", "sheets[0].sprites[3]"},
        {"w_zero", "manifest.jsn", "sheets[0].sprites[3].w"},
        {"h_241", "manifest.jsn", "sheets[0].sprites[3].h"},
        {"no_box", "manifest.jsn", "sheets[0].sprites[3].box_w"},
        {"tiles218", "manifest.jsn", "tiles.table"},
        {"class", "manifest.jsn", "tiles.table[5]"},
        {"anim", "manifest.jsn", "tiles.table[5]"},
        {"entry", "manifest.jsn", "tiles.table[5]"},
        {"width", "manifest.jsn", "islands[2].width"},
        {"no_png", "font.png", "cannot open"},
        {"rgb", "tiles.png", "indexed"},
        {"palette", "sprites/scenes.png", "original palette"},
        {"line", "islands/island3.txt", "line 5"},
        {"rows_few", "islands/island3.txt", "57"},
        {"cell", "islands/island3.txt", "line 3"},
        {"no_start", "islands/island3.jsn", "cannot"},
        {"kind_39", "islands/island3.jsn", "objects[4].kind"},
        {"kind_neg", "islands/island3.jsn", "objects[4].kind"},
        {"owner_2", "islands/island3.jsn", "objects[4].owner"},
        {"owner_5", "islands/island3.jsn", "objects[2].owner"},
        {"x", "islands/island3.jsn", "objects[4].x"},
        {"order", "islands/island3.jsn", "objects[4].order"},
        {"mode", "islands/island3.jsn", "objects[4].mode"},
        {"facing", "islands/island3.jsn", "objects[4].facing"},
        {"image", "islands/island3.jsn", "objects[2].image"},
        {"image_u", "islands/island3.jsn", "objects[4].image"},
        {"ship_5", "islands/island3.jsn", "objects[4].owner"},
        {"unit_5", "islands/island3.jsn", "objects[4].owner"},
        {"kind_1", "islands/island3.jsn", "objects[4].kind"},
        {"kind_12", "islands/island3.jsn", "objects[4].kind"},
        {"kind_15", "islands/island3.jsn", "objects[4].kind"},
        {"kind_16", "islands/island3.jsn", "objects[4].kind"},
        {"mode_1", "islands/island3.jsn", "objects[4].mode"},
        {"mode_10", "islands/island3.jsn", "objects[4].mode"},
        {"step", "islands/island3.jsn", "objects[4].step"},
        {"extra_31", "islands/island3.jsn", "objects[4].extra"},
        {"extra_g", "islands/island3.jsn", "objects[4].extra"},
        {"strength", "islands/island3.jsn", "objects[4].strength"},
        {"many", "islands/island3.jsn", "objects"},
        {"count", "islands/island3.jsn", "sides[1].count[0]"},
        {"home", "islands/island3.jsn", "sides[0].home"},
    };

    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; i++) {
        assets_t *assets = load(broken[i][0]);
        CHECK(assets == NULL);
        assets_free(assets);
        CHECK_STR_CONTAINS(error, broken[i][0]);
        CHECK_STR_CONTAINS(error, broken[i][1]);
        CHECK_STR_CONTAINS(error, broken[i][2]);
    }
}

int main(void)
{
    a_good_folder_loads();
    broken_folders_say_where();
    return check_result();
}
