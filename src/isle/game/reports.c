#include "isle/game/reports.h"

#include <stdio.h>

#include "isle/game/choice.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/options.h"
#include "isle/game/picture.h"
#include "isle/game/repairs.h"
#include "isle/game/wait.h"
#include "isle/game/window.h"

enum {
    LINE_SIZE = 32,
    LABEL_X = 178,
    SHARE_X = 186,
    FLAG_X = 224,
    IMAGE_NO_HOME = 14, /* the next one: no building at all */
    LAND_CELLS = 21, /* across and down */
    OIL_INCOME = 4, /* dollars a year; also what a home is said to be able to bring */
    MESSAGE_REPORT = 4,
    MESSAGE_EXIT = 5,
    MESSAGE_LAND = 22,
    MESSAGE_OPTIONS = 23,
    MESSAGE_MAP = 24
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

/* ---- the use of the land ---- */

/* 0: free for all, 1: not for homes, 2: for nothing */
static int closed_for(const game_t *g, int cell)
{
    int terrain = g->assets->tiles.infos[g->map.cells[cell]].terrain;

    if (g->block_count[cell] > 0 || terrain < GROUND_WALKABLE) {
        return 2;
    }

    return g->build_count[cell] > 0 || terrain < GROUND_FERTILE ? 1 : 0;
}

void report_land_use(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.shown_page));
    picture_draw_map(g);

    for (int column = g->view_x / 2; column < g->view_x / 2 + LAND_CELLS; column++) {
        for (int row = g->view_y / TILE_SIZE; row < g->view_y / TILE_SIZE + LAND_CELLS; row++) {
            int cell = column * g->map.height + row;

            if (cell < 0 || cell >= g->map.width * g->map.height) {
                continue;
            }

            int closed = closed_for(g, cell);

            if (closed > 0) {
                render_on_map(&g->renderer, &g->images.map[IMAGE_NO_HOME + closed - 1], column * TILE_SIZE,
                              row * TILE_SIZE, 0, game_camera(g));
            }
        }
    }

    picture_draw(g);
    render_show_page(&g->renderer, g->renderer.draw_page);
    wait_key_or_click(g);
}

/* ---- the report ---- */

/* In Hebrew the number stands before its label, and x is the line's right end if the line has no width. */
static void draw_figure(game_t *g, int x, int y, label_t label, int width, int value)
{
    const char *name = text_label((language_t)g->language, label);
    char text[LINE_SIZE];

    if (g->language == HEBREW) {
        snprintf(text, sizeof text, "%*d%s", width, value, name);
    } else {
        snprintf(text, sizeof text, "%s%*d%s", name, width, value, label >= LABEL_POTENTIAL ? "$" : "");
    }

    window_text_aligned(g, x, y, text, ALIGN_START);
}

static int oil_income(const game_t *g, int player)
{
    int income = 0;

    for (int i = 1; i <= g->object_count; i++) {
        if (g->objects[i].owner == player && g->objects[i].kind == KIND_OIL) {
            income += OIL_INCOME;
        }
    }

    return income;
}

/* The income never includes the oil, but the original takes it off the crops, and leaves it out of the totals (defect 7).
 * DrawReport, ISLE 1000:194f */
static void draw_report(game_t *g, int player)
{
    const player_t *p = &g->players[player];
    language_t language = (language_t)g->language;
    int oil = oil_income(g, player);
    int crops = p->income - p->mill_bonus - oil, total = p->income;
    int left = 44, right = 144;

    if (repair_is_on(g, REPAIR_OIL_REPORT)) {
        crops += oil;
        total += oil;
    }

    render_panel(&g->renderer, 122, 31, 148, 28);
    window_caption(g, 130, 34, player, text_message(language, MESSAGE_REPORT));
    g->line_width = 134;
    draw_figure(g, 130, 60, LABEL_ARMY, 3, side_army(g, player));
    draw_figure(g, 130, 70, LABEL_PEASANTS, 3, *side_count(g, player, KIND_PEASANT));
    draw_figure(g, 130, 80, LABEL_MONKS, 3, *side_count(g, player, KIND_MONK));
    draw_figure(g, 130, 90, LABEL_POTENTIAL, 3, *side_count(g, player, KIND_HOME) * OIL_INCOME);

    if (language == HEBREW) {
        left = 290;
        right = 190;
    }

    g->line_width = 0;
    window_text_aligned(g, language == HEBREW ? 290 : 30, 108, text_label(language, LABEL_YEARLY), ALIGN_START);
    draw_figure(g, left, 118, LABEL_CROPS, 4, crops);
    draw_figure(g, left, 128, LABEL_MILLS, 4, p->mill_bonus);
    draw_figure(g, left, 138, LABEL_OIL, 4, oil);
    draw_figure(g, right, 118, LABEL_TOTAL_INCOME, 4, total);
    draw_figure(g, right, 128, LABEL_EXPENSES, 4, p->spending);
    draw_figure(g, right, 138, LABEL_PROFITS, 4, (int16_t)(total - p->spending));
}

void report_run(game_t *g, int player)
{
    language_t language = (language_t)g->language;

    window_open(g, 24, 24, 295, 167);
    picture_small_map(g, 68, 63, 1, true);
    draw_report(g, player);
    choice_clear(g);
    window_text_button(g, 24, 150, BUTTON_ON, SC_L, text_message(language, MESSAGE_LAND));
    window_text_button(g, 102, 150, BUTTON_ON, SC_O, text_message(language, MESSAGE_OPTIONS));
    window_text_button(g, 180, 150, BUTTON_ON, SC_M, text_message(language, MESSAGE_MAP));
    window_text_button(g, 258, 150, BUTTON_ON, SC_ESC, text_message(language, MESSAGE_EXIT));

    switch (window_run(g)) {
    case SC_M:
        report_island(g);
        break;
    case SC_L:
        report_land_use(g);
        break;
    case SC_O:
        options_run(g);
        break;
    default:
        break;
    }
}
