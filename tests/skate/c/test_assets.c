/* Loads the folders that tests/skate/tools/make_fixture.py wrote into fixtures/. */
#include <stdio.h>
#include <string.h>

#include "skate/render/assets.h"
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
    const sprite_t *sprite = &assets->sheets[SHEET_COMMON][3];

    CHECK(sprite->view.width == 7 && sprite->view.height == 5 && sprite->view.stride == 16);
    CHECK(sprite->view.pixels[0] == 25);
    CHECK(sprite->dx == -128 && sprite->dy == 127);
    CHECK(sprite->box_w == 40 && sprite->box_h == 30);
    CHECK(assets->sheets[SHEET_LEVEL7][11].view.width == 8);
    CHECK(assets->sheets[SHEET_LEVEL7][11].view.pixels[17] == 17);
}

static void maps_are_column_by_column(const assets_t *assets)
{
    const tile_set_t *set = &assets->tile_sets[MAP_INTRO];
    const tile_map_t *map = &assets->maps[MAP_INTRO];

    CHECK(set->count == 18);
    CHECK(set->tiles[17].width == TILE_SIZE && set->tiles[17].height == TILE_SIZE);
    CHECK(set->tiles[17].pixels[0] == 17 && set->tiles[17].pixels[1] == 117);
    CHECK(set->attributes[7].half[0] == 7 && set->attributes[7].half[1] == 248);
    CHECK(set->attributes[7].anim_count == 0);
    CHECK(set->attributes[5].anim_base == 16 && set->attributes[5].anim_count == 2);
    CHECK(map->width == 21 && map->height == 12);
    CHECK(map->cells[12 * 20 + 11] == 31 % 18);
    CHECK(map->cells[12 * 1 + 0] == 1 && map->cells[12 * 0 + 11] == 11);
    CHECK(memcmp(assets->maps[1].cells, map->cells, (size_t)21 * 12) == 0); /* its lines end in CR LF */
}

static void font_2_is_font_1_in_other_colors(const assets_t *assets)
{
    const font_t *fonts = assets->fonts;

    CHECK(fonts[0].width == 8 && fonts[0].height == 8 && fonts[0].glyphs[122].pixels[0] == 122);
    CHECK(fonts[2].width == 12 && fonts[2].height == 12);

    for (int i = 0; i < GLYPH_COUNT; i += GLYPH_COUNT - 1) {
        const uint8_t *before = fonts[1].glyphs[i].pixels, *after = fonts[2].glyphs[i].pixels;
        CHECK(before[0] == 0 && before[1] == 5 && before[2] == 254);
        CHECK(after[0] == 0 && after[1] == 9 && after[2] == 2);
    }
}

static void a_good_folder_loads(void)
{
    assets_t *assets = load("valid");

    CHECK(assets != NULL);

    if (assets == NULL) {
        fprintf(stderr, "    %s\n", error);
        return;
    }

    CHECK(assets->panel.width == 320 && assets->panel.height == 48 && assets->panel.pixels[321] == 2);
    sprites_are_as_the_manifest_says(assets);
    maps_are_column_by_column(assets);
    font_2_is_font_1_in_other_colors(assets);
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
        {"h_150", "manifest.jsn", "sheets[0].sprites[3].h"},
        {"no_box", "manifest.jsn", "sheets[0].sprites[3].box_w"},
        {"dx_128", "manifest.jsn", "sheets[0].sprites[3].dx"},
        {"half", "manifest.jsn", "sheets[0].sprites[3].y"},
        {"map_big", "manifest.jsn", "maps[2]"},
        {"map_low", "manifest.jsn", "maps[2].height"},
        {"anim", "manifest.jsn", "maps[4].attributes[7]"},
        {"cell", "levels/bad.txt", "line 3"},
        {"cell_bad", "levels/bad.txt", "line 3"},
        {"line", "levels/bad.txt", "line 5"},
        {"line_long", "levels/bad.txt", "line 5"},
        {"rows_few", "levels/bad.txt", "12"},
        {"rows_many", "levels/bad.txt", "12"},
        {"tiles_few", "tiles/all.png", "tile 16"},
        {"rgb", "panel.png", "indexed"},
        {"panel", "panel.png", "320x48"},
        {"no_png", "fonts/font1.png", "cannot open"},
        {"no_map", "levels/crlf.txt", "cannot"},
        {"font_big", "manifest.jsn", "fonts[0].h"},
        {"glyphs", "fonts/font1.png", "glyph"},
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
