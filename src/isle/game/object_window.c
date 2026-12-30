#include "isle/game/object_window.h"

#include <stdio.h>
#include <string.h>

#include "isle/game/bar.h"
#include "isle/game/buildings.h"
#include "isle/game/choice.h"
#include "isle/game/find.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/orders.h"
#include "isle/game/pick.h"
#include "isle/game/repairs.h"
#include "isle/game/tables.h"
#include "isle/game/window.h"

enum {
    TEXT_X = 64,
    LINE_SIZE = 40,
    GAUGE_W = 100,
    BIGGEST_ARMY = 25,
    MOST_INSIDE = 6,
    KEY_FIRST_INSIDE = SC_DIGIT_1,
    FIRST_ORDER = ORDER_BUILD, /* of those with a button */
    MENU_COLUMNS = 3,
    MENU_ROW_H = 34,

    MESSAGE_NO_ROOM = 2,
    MESSAGE_EXIT = 5,
    MESSAGE_NEXT = 6,
    MESSAGE_RUIN = 9,

    /* the levels from which a building sells a second unit */
    LEVEL_ELEPHANT = 5,
    LEVEL_RAM = 6,
    LEVEL_LONG_BOW = 7,
    LEVEL_NINJA = 7
};

static const char *message(const game_t *g, int number)
{
    return text_message((language_t)g->language, number);
}

static const char *label_of(const game_t *g, label_t label)
{
    return text_label((language_t)g->language, label);
}

/* ---- what the windows have in common ---- */

static const char *name_of(const game_t *g, const object_t *o)
{
    int kind = o->building ? o->extra.building.real_kind : o->kind;

    if (kind == KIND_TOWER && o->image == IMAGE_CASTLE) {
        kind = KIND_CASTLE;
    }

    return text_kind((language_t)g->language, kind);
}

static void draw_head(game_t *g, const object_t *o, int panel_y, int portrait_y)
{
    render_panel(&g->renderer, 102, panel_y, 156, 28);
    window_caption(g, 106, panel_y + 3, o->owner, name_of(g, o));
    window_portrait(g, TEXT_X, portrait_y, o->image, o->owner);
}

static void draw_text(game_t *g, int y, const char *text)
{
    window_text_aligned(g, TEXT_X, y, text, ALIGN_START);
}

/* In Hebrew the value stands before its name. */
static void draw_value(game_t *g, int y, label_t label, const char *value)
{
    char text[LINE_SIZE];
    bool hebrew = g->language == HEBREW;

    snprintf(text, sizeof text, "%s%s", hebrew ? value : label_of(g, label), hebrew ? label_of(g, label) : value);
    draw_text(g, y, text);
}

static void draw_gauge(game_t *g, int y, label_t label, int value, int most)
{
    draw_text(g, y, label_of(g, label));
    window_gauge(g, value, most, g->language == HEBREW ? 96 : 140, y, GAUGE_W);
}

static uint8_t run_stranger(game_t *g, const object_t *o)
{
    window_open(g, 56, 72, 263, 119);
    draw_head(g, o, 81, 80);
    return window_run(g);
}

/* ---- the menu of buildings ---- */

/* Level 10, which only the first race reaches, has no menu in the original: it shows a home that cannot be built
 * (defect 5). */
static int menu_size(const game_t *g)
{
    int level = g->settings.level;

    if (level == MENU_LEVELS && repair_is_on(g, REPAIR_LAST_MENU)) {
        level--;
    }

    return level >= 1 && level <= MENU_LEVELS ? menu_sizes[level - 1] : 0;
}

/* Returns the kind chosen, or KIND_GONE. ChooseBuilding, ISLE 1000:4ba5 */
static object_kind_t choose_building(game_t *g, int owner, bool home_fits)
{
    int count = menu_size(g);
    int half = (count + 2) / MENU_COLUMNS * MENU_ROW_H / 2, top = 96 - half;
    int money = g->players[owner].money / DOLLAR;

    window_open(g, 16, top - 8, 303, 96 + half + 8);
    choice_clear(g);

    for (int i = 0; i < count || i == 0; i++) {
        object_kind_t kind = (object_kind_t)menu_kinds[i];
        bool possible = price_of(kind) <= money && (i > 0 || home_fits);

        window_buy_button(g, i % MENU_COLUMNS * 90 + 36, i / MENU_COLUMNS * MENU_ROW_H + top, kind,
                          (uint8_t)(i + SC_DIGIT_1), possible ? BUTTON_ON : BUTTON_OFF);
    }

    int choice = window_run(g) - SC_DIGIT_1;

    return choice >= 0 && choice < count ? (object_kind_t)menu_kinds[choice] : KIND_GONE;
}

static void build(game_t *g, int number)
{
    const object_t *o = object_at(g, number);

    if (!land_can_build(g, o->x, o->y, KIND_MONASTERY)) {
        bar_add_numbered_message(g, MESSAGE_NO_ROOM);
        return;
    }

    object_kind_t kind = choose_building(g, o->owner, land_can_build(g, o->x, o->y, KIND_HOME));

    if (kind != KIND_GONE) {
        building_start(g, number, kind);
    }
}

/* ---- units ---- */

static bool is_order_allowed(const object_t *o, int order)
{
    switch (order) {
    case ORDER_BUILD:
    case ORDER_WORK:
        return o->kind == KIND_PEASANT;
    case ORDER_ATTACK:
    case ORDER_DEFEND:
        return o->kind >= KIND_SWORDSMEN && o->kind <= KIND_SPY && o->kind != KIND_RAM;
    case ORDER_FOLLOW:
        return o->kind != KIND_PEASANT;
    default:
        return order == ORDER_GO;
    }
}

static void draw_state(game_t *g, const object_t *o)
{
    char level[LINE_SIZE];

    g->line_width = 190;
    draw_gauge(g, 76, LABEL_DAMAGE, o->full_hp - o->hp, o->full_hp);
    draw_gauge(g, 86, LABEL_ARMOR, o->full_hp, hit_points_of(KIND_ELEPHANT));
    draw_gauge(g, 96, LABEL_STRENGTH, o->strength, least_strength_of(KIND_RAM) + 2);

    if (o->kind >= KIND_MONK) {
        snprintf(level, sizeof level, "%4d", o->strength - least_strength_of(o->kind));
        draw_value(g, 106, LABEL_LEVEL, level);
    }

    if (o->order == ORDER_TRAIN && o->kind == KIND_ARCHER) {
        draw_text(g, 116, label_of(g, LABEL_SHOOTING_POST));
    } else {
        draw_value(g, 116, LABEL_ORDER, text_order((language_t)g->language, o->order));
    }
}

static void draw_orders(game_t *g, const object_t *o)
{
    int x = TEXT_X;

    for (int order = FIRST_ORDER; order <= ORDER_GO; order++) {
        if (!is_order_allowed(o, order)) {
            continue;
        }

        bool follows = order == ORDER_FOLLOW && o->extra.unit.resident == -1;
        const char *name = follows ? label_of(g, LABEL_LET_GO) : text_order((language_t)g->language, order);

        window_text_button(g, x, 127, BUTTON_ON, order_keys[order - FIRST_ORDER], name);
        x += g->language == HEBREW ? 48 : 60;
    }
}

/* A unit on command has -1 for the building that it is in. */
static void change_command(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (o->extra.unit.resident == -1) {
        o->extra.unit.resident = 0;
        return;
    }

    if (o->order == ORDER_TRAIN) {
        unit_leave_building(g, number);
    }

    o->extra.unit.resident = -1;
}

static void give_order(game_t *g, int number, int order)
{
    object_t *o = object_at(g, number);

    switch (order) {
    case ORDER_BUILD:
        build(g, number);
        break;
    case ORDER_WORK:
        order_work(g, o);
        break;
    case ORDER_ATTACK:
        o->order = ORDER_ATTACK;
        o->extra.unit.follow = 0;
        o->extra.unit.post_x = 0;
        break;
    case ORDER_DEFEND:
        order_defend(o);
        break;
    case ORDER_FOLLOW:
        change_command(g, number);
        break;
    case ORDER_GO: /* where the player clicks next */
        unit_mark(g, number);
        o->extra.unit.post_x = 0;
        break;
    default:
        break;
    }
}

static uint8_t run_unit(game_t *g, int number)
{
    object_t *o = object_at(g, number);
    int order_before = o->order;

    window_open(g, 56, 34, 263, 161);
    draw_head(g, o, 39, 38);
    draw_state(g, o);
    draw_orders(g, o);
    window_text_button(g, 224, 142, BUTTON_ON, SC_ESC, message(g, MESSAGE_EXIT));
    window_text_button(g, TEXT_X, 142, BUTTON_ON, SC_SPACE, message(g, MESSAGE_NEXT));

    uint8_t key = window_run(g);

    for (int order = FIRST_ORDER; order <= ORDER_GO; order++) {
        if (key != order_keys[order - FIRST_ORDER] || !is_order_allowed(o, order)) {
            continue;
        }

        give_order(g, number, order);

        if (order != ORDER_FOLLOW && order_before == ORDER_TRAIN && o->order != ORDER_TRAIN) {
            unit_leave_building(g, number);
        }
    }

    return key;
}

/* ---- buildings ---- */

/* A line for each point of strength that a unit has gained, as far as the screen goes: a damaged file can have any number.
 * DrawStrengthMarks, ISLE 1000:11e6 */
static void draw_strength_marks(game_t *g, int x, int y, const object_t *o)
{
    uint8_t color = o->strength == best_strength_of(o->kind) ? 5 : 3;

    for (int i = o->strength - least_strength_of(o->kind); i > 0 && y < SCREEN_H; i--) {
        render_fill(&g->renderer, x - 2, y, x + 2, y, color);
        y += 2;
    }
}

/* A button for each place, with the unit that is there. */
static void draw_inside(game_t *g, int number, int inside[MOST_INSIDE])
{
    int capacity = extra_word(object_at(g, number)->extra.building.capacity);
    int unit = 1;

    if (capacity > MOST_INSIDE) {
        capacity = MOST_INSIDE;
    }

    for (int i = 0; i < capacity; i++) {
        int x = 140 - capacity * 8 + i * 16;

        while (unit <= g->object_count &&
               (g->objects[unit].order != ORDER_TRAIN || g->objects[unit].extra.unit.resident != number)) {
            unit++;
        }

        bool taken = unit <= g->object_count;

        window_button(g, x, 122, x + 14, 149, taken ? BUTTON_ON : BUTTON_OFF, (uint8_t)(KEY_FIRST_INSIDE + i));

        if (!taken) {
            continue;
        }

        window_picture(g, x + 7, 136, g->objects[unit].image);

        if (g->objects[unit].kind != KIND_ARCHER) {
            draw_strength_marks(g, x + 7, 152, &g->objects[unit]);
        }

        inside[i] = unit;
        unit++;
    }
}

/* The units that a building trains; the second one comes with the later islands. */
typedef struct offer {
    object_kind_t first, second; /* KIND_FREE: none */
} offer_t;

static offer_t offer_of(const game_t *g, int building)
{
    static const struct {
        int8_t building, first, second, level;
    } offers[] = {{KIND_MONASTERY, KIND_MONK, KIND_FREE, 0},
                  {KIND_KNIGHTS, KIND_SWORDSMEN, KIND_RAM, LEVEL_RAM},
                  {KIND_ARCHERS, KIND_ARCHER, KIND_LONG_BOW, LEVEL_LONG_BOW},
                  {KIND_STABLES, KIND_CAVALRY, KIND_ELEPHANT, LEVEL_ELEPHANT},
                  {KIND_SECRET, KIND_SPY, KIND_NINJA, LEVEL_NINJA}};

    offer_t offer = {KIND_FREE, KIND_FREE};

    for (size_t i = 0; i < sizeof offers / sizeof offers[0]; i++) {
        if (offers[i].building != building) {
            continue;
        }

        offer.first = (object_kind_t)offers[i].first;

        if (g->settings.level >= offers[i].level) {
            offer.second = (object_kind_t)offers[i].second;
        }
    }

    return offer;
}

/* What cannot be bought is shown, and then taken off the offer. */
static void draw_offer(game_t *g, const object_t *o, offer_t *offer)
{
    int32_t money = player_of(g, o)->money;
    bool full = side_army(g, OWNER_PLAYER) >= BIGGEST_ARMY;
    bool first_possible = !full && price_of(offer->first) * DOLLAR <= money;
    bool second_possible = !full && price_of(offer->second) * DOLLAR <= money;

    window_buy_button(g, TEXT_X, 120, offer->first, SC_DIGIT_1, first_possible ? BUTTON_ON : BUTTON_OFF);

    if (offer->second != KIND_FREE) {
        window_buy_button(g, 144, 120, offer->second, SC_DIGIT_2, second_possible ? BUTTON_ON : BUTTON_OFF);
    }

    if (!first_possible) {
        offer->first = KIND_FREE;
    }

    if (!second_possible) {
        offer->second = KIND_FREE;
    }
}

static void buy(game_t *g, object_t *o, object_kind_t kind)
{
    if (kind == KIND_FREE) {
        return;
    }

    o->extra.training.to_train = (int8_t)kind;
    player_of(g, o)->money -= price_of(kind) * DOLLAR;
    bar_show_money(g, OWNER_PLAYER);
}

static void draw_building(game_t *g, const object_t *o)
{
    char upkeep[LINE_SIZE];
    bool hebrew = g->language == HEBREW;

    snprintf(upkeep, sizeof upkeep, hebrew ? "%d" : "%d$", upkeep_of(o->kind));
    g->line_width = 190;
    draw_gauge(g, 83, LABEL_DAMAGE, o->full_hp - o->hp, o->full_hp);
    draw_gauge(g, 93, LABEL_DEFENSE, o->full_hp, hit_points_of(KIND_CASTLE));
    draw_value(g, 103, LABEL_UPKEEP, upkeep);
}

/* When the player chooses a unit in a tower, "next" becomes its number, and Space is returned. */
static uint8_t run_building(game_t *g, int number, int *next)
{
    object_t *o = object_at(g, number);
    int inside[MOST_INSIDE] = {0};
    offer_t offer = {KIND_FREE, KIND_FREE};

    window_open(g, 56, 34, 263, 161);
    draw_head(g, o, 39, 38);
    draw_building(g, o);

    if (o->kind == KIND_TOWER) {
        draw_inside(g, number, inside);
    } else if (o->kind >= KIND_MONASTERY && o->kind <= KIND_STABLES) {
        offer = offer_of(g, o->kind);
        draw_offer(g, o, &offer);
    }

    window_text_button(g, 224, 117, o->kind >= KIND_OIL ? BUTTON_OFF : BUTTON_ON, SC_R, message(g, MESSAGE_RUIN));
    window_text_button(g, 224, 131, BUTTON_ON, SC_SPACE, message(g, MESSAGE_NEXT));
    window_text_button(g, 224, 145, BUTTON_ON, SC_ESC, message(g, MESSAGE_EXIT));

    uint8_t key = window_run(g);

    if (key >= KEY_FIRST_INSIDE && key < KEY_FIRST_INSIDE + MOST_INSIDE && inside[key - KEY_FIRST_INSIDE] > 0) {
        *next = inside[key - KEY_FIRST_INSIDE];
        return SC_SPACE;
    }

    if (key == SC_R && o->kind < KIND_OIL) {
        building_ruin(g, number);
    } else if (key == SC_DIGIT_1) {
        buy(g, o, offer.first);
    } else if (key == SC_DIGIT_2) {
        buy(g, o, offer.second);
    }

    return key;
}

void object_window_run(game_t *g, const pick_t *pick)
{
    int nth = 1, next = 0;
    uint8_t key;

    bar_show_money(g, OWNER_PLAYER);

    do {
        int number = next;

        choice_clear(g);

        if (next == 0) {
            number = pick_nth(g, pick, nth);
            nth++;
        } else {
            nth = 100; /* after a unit in a tower comes nothing */
            next = 0;
        }

        const object_t *o = object_at(g, number);

        if (number == 0 || o->kind < KIND_PEASANT) {
            return;
        }

        if (o->owner != OWNER_PLAYER && !g->debug_mode) {
            key = run_stranger(g, o);
        } else if (o->building) {
            key = run_building(g, number, &next);
        } else {
            key = run_unit(g, number);
        }
    } while (key == SC_SPACE);
}

/* ---- for debugging ---- */

static const char *mode_name(int mode)
{
    switch (mode) {
    case MODE_OBSTACLE:
        return "Obstacle";
    case MODE_DUCH:
        return "Duch";
    case MODE_BUZZER:
        return "Buzzer";
    case MODE_ORDER_DONE:
        return "Order done";
    case MODE_READY:
        return "Ready";
    default:
        return "other";
    }
}

static void draw_number(game_t *g, int x, int y, const char *name, long value)
{
    char text[LINE_SIZE];

    snprintf(text, sizeof text, "%s%ld", name, value);
    window_text(g, x, y, text);
}

static void draw_debug(game_t *g, int number)
{
    const object_t *o = object_at(g, number);
    char text[LINE_SIZE];

    draw_number(g, 69, 20, "money:", player_of(g, o)->money / DOLLAR);
    draw_number(g, 69, 30, "totpeasant:", *side_count(g, o->owner, KIND_PEASANT));
    snprintf(text, sizeof text, "%s:%s", text_kind(ENGLISH, o->kind), text_order(ENGLISH, o->order));
    window_text(g, 68, 40, text);
    snprintf(text, sizeof text, "Mode:%s", mode_name(o->mode));
    window_text(g, 68, 50, text);
    draw_number(g, 68, 60, "dx:", o->dest_x);
    draw_number(g, 128, 60, "dy:", o->dest_y);
    draw_number(g, 68, 70, "x:", o->x);
    draw_number(g, 128, 70, "y:", o->y);
    draw_number(g, 68, 80, "i:", number);
    draw_number(g, 128, 80, "init damage:", o->full_hp);
    draw_number(g, 68, 90, "follow:", o->extra.unit.follow);
    draw_number(g, 68, 100, "nextstage:", extra_word(o->extra.building.next_stage));
    draw_number(g, 128, 110, "resident:", o->extra.unit.resident);
    draw_number(g, 69, 120, "Memory:", 0); /* the free memory of DOS */
    draw_number(g, 69, 130, "tot:", *side_count(g, o->owner, o->kind));
}

void object_window_debug(game_t *g, int x, int y)
{
    int nth = 1;
    uint8_t key;

    do {
        int number = find_at_point(g, x, y, nth);

        nth++;

        if (number == 0) {
            return;
        }

        window_open(g, 32, 18, 288, 169);
        draw_debug(g, number);
        choice_clear(g);
        key = window_run(g);
    } while (key == SC_SPACE);
}
