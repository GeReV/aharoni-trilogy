#include "isle/game/reports.h"

#include <stdio.h>

#include "isle/game/choice.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/picture.h"
#include "isle/game/window.h"

enum {
    LINE_SIZE = 32,
    LABEL_X = 178,
    SHARE_X = 186,
    FLAG_X = 224
};

typedef struct land_size {
    int land, fertile, free;
} land_size_t;

static land_size_t measure(const game_t *g)
{
    land_size_t size = {0, 0, 0};

    for (int cell = 0; cell < g->map.width * g->map.height; cell++) {
        int terrain = g->assets->tiles.infos[g->map.cells[cell]].terrain;

        if (terrain >= 1) {
            size.land++;
        }

        if (terrain >= GROUND_FERTILE) {
            size.fertile++;
            size.free += g->build_count[cell] == 0 ? 1 : 0;
        }
    }

    return size;
}

/* Of the homes on the island. The original divided by zero when there are none. */
static void draw_share(game_t *g, int y, int side)
{
    int homes = *side_count(g, side, KIND_HOME), all = homes + *side_count(g, 1 - side, KIND_HOME);
    char text[LINE_SIZE];

    snprintf(text, sizeof text, "%3d%%", all != 0 ? (int16_t)(100 * homes) / all : 0);
    window_text(g, SHARE_X, y, text);
    render_put(&g->renderer, &g->images.map[IMAGE_FLAG + g->players[side].color].view, FLAG_X, y - 4);
}

static void draw_fountains(game_t *g)
{
    int x = SHARE_X;

    for (int i = 1; i <= g->object_count; i++) {
        const object_t *o = &g->objects[i];

        if ((o->kind == KIND_UNCLAIMED || o->kind == KIND_OIL || o->kind == KIND_HEALING) && o->image >= 0 &&
            o->image + 2 < IMAGE_COUNT) {
            render_put(&g->renderer, &g->images.map[o->image + 2].view, x, 142);
            x += 16;
        }
    }
}

static void draw_line(game_t *g, int y, label_t label, int value)
{
    language_t language = (language_t)g->language;
    const char *name = text_label(language, label);
    char text[LINE_SIZE];

    if (language == HEBREW) {
        snprintf(text, sizeof text, "%d%s", value, name);
    } else {
        snprintf(text, sizeof text, "%s%d", name, value);
    }

    window_text_aligned(g, LABEL_X, y, text, ALIGN_START);
}

static void draw_labels(game_t *g)
{
    language_t language = (language_t)g->language;
    bool hebrew = language == HEBREW;
    land_size_t size = measure(g);

    g->line_width = 116;
    window_text_aligned(g, hebrew ? 174 : LABEL_X, 36, text_island(language, g->island), ALIGN_START);
    draw_line(g, 50, LABEL_SIZE, size.land);
    draw_line(g, 60, LABEL_FERTILE, size.fertile);
    draw_line(g, 70, LABEL_FREE, size.free);
    window_text_aligned(g, hebrew ? 162 : LABEL_X, 84, text_label(language, LABEL_POPULATION), ALIGN_START);
    window_text_aligned(g, hebrew ? 166 : LABEL_X, 132, text_label(language, LABEL_RESOURCES), ALIGN_START);
}

void report_island(game_t *g)
{
    window_open(g, 16, 21, 295, 165);
    picture_small_map(g, 94, 96, 2, true);
    draw_share(g, 98, OWNER_COMPUTER);

    if (*side_count(g, OWNER_PLAYER, KIND_HOME) > 0) {
        draw_share(g, 114, OWNER_PLAYER);
    }

    draw_fountains(g);
    render_panel(&g->renderer, 170, 32, 124, 16);
    draw_labels(g);
    choice_clear(g);
    window_run(g);
}
