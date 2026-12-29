#include "isle/game/input.h"

#include "isle/game/bar.h"
#include "isle/game/find.h"
#include "isle/game/object_table.h"
#include "isle/game/object_window.h"
#include "isle/game/options.h"
#include "isle/game/orders.h"
#include "isle/game/reports.h"

enum {
    POINTER_REACH_X = 100, /* how far the pointer can be from the dragon */
    POINTER_REACH_Y = 64,
    FIRE_PRICE = 320 * DOLLAR,

    /* the stages of a dragon's rider in a fight */
    COUNTER_READY = 4,
    COUNTER_BLOW = 5,
    COUNTER_GUARD = 10,
    COUNTER_SPIT = 16
};

static int direction_by_keys(const keys_t *keys, const scan_code_t back[3], const scan_code_t forth[3])
{
    for (int i = 0; i < 3; i++) {
        if (keys->down[back[i]]) {
            return -1;
        }
    }

    for (int i = 0; i < 3; i++) {
        if (keys->down[forth[i]]) {
            return 1;
        }
    }

    return 0;
}

static void steer_by_keys(game_t *g, dragon_t *d)
{
    static const scan_code_t left[3] = {SC_LEFT, SC_HOME, SC_END}, right[3] = {SC_RIGHT, SC_PGUP, SC_PGDN};
    static const scan_code_t up[3] = {SC_UP, SC_HOME, SC_PGUP}, down[3] = {SC_DOWN, SC_END, SC_PGDN};

    d->dir_x = (int16_t)direction_by_keys(&g->keys, left, right);
    d->dir_y = (int16_t)direction_by_keys(&g->keys, up, down);
}

/* Moves the pointer, near the dragon, and returns the direction to it. */
static int16_t move_pointer(int16_t *pointer, int motion, int dragon, int reach)
{
    int place = (int16_t)(*pointer + motion);

    if (place > dragon + reach) {
        place = dragon + reach;
    } else if (place < dragon - reach) {
        place = dragon - reach;
    }

    *pointer = (int16_t)place;
    return (int16_t)((place > dragon) - (place < dragon));
}

void input_steer(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];
    int16_t motion_x, motion_y;

    if (d->state != DRAGON_FLYING) {
        return;
    }

    if (g->mouse.key_control) {
        steer_by_keys(g, d);
        return;
    }

    mouse_take_motion(&g->mouse, &motion_x, &motion_y);
    d->dir_x = move_pointer(&g->pointer_x, motion_x, d->x, POINTER_REACH_X);
    d->dir_y = move_pointer(&g->pointer_y, motion_y, d->y, POINTER_REACH_Y);
}

/* ---- the dragon's fight ---- */

/* The enemy may parry it. */
static void strike(game_t *g)
{
    dragon_t *enemy = &g->dragons[OWNER_COMPUTER];

    g->dragons[OWNER_PLAYER].counter = COUNTER_BLOW;

    if (enemy->counter == COUNTER_READY && game_random(g, g->settings.dragon_parry) > 0) {
        enemy->counter = COUNTER_GUARD;
    }
}

static void spit_fire(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];

    if (d->state != DRAGON_FLYING || g->players[OWNER_PLAYER].money < FIRE_PRICE) {
        return;
    }

    d->state = DRAGON_SPITTING;
    d->counter = COUNTER_SPIT;
    d->trail[d->trail_pos] = 4;
    d->facing = 0;
    g->players[OWNER_PLAYER].money -= FIRE_PRICE;
    bar_show_money(g, OWNER_PLAYER);
}

/* ---- the open cheat keys ---- */

/* Once the letters G, E, M and then U, D, I had to be held to open them, but the game starts with them open. */
static void open_cheats(game_t *g)
{
    const bool *down = g->keys.down;

    if (g->cheat_level == 1 && down[SC_U] && down[SC_D] && down[SC_I] && !down[SC_O] && !down[SC_Y]) {
        g->cheat_level = 2;
    } else if (g->cheat_level == 0 && down[SC_G] && down[SC_E] && down[SC_M] && !down[SC_N] && !down[SC_H]) {
        g->cheat_level = 1;
    }
}

/* Returns whether the turn's input is over. */
static bool take_cheats(game_t *g)
{
    if (keys_take(&g->keys, SC_TAB)) {
        g->language = g->language == HEBREW ? ENGLISH : HEBREW;
    }

    if (keys_take(&g->keys, SC_W)) {
        g->debug_mode = true;
    }

    if (keys_take(&g->keys, SC_DIGIT_7)) {
        g->island_result = RESULT_SKIPPED;
    }

    if (keys_take(&g->keys, SC_DIGIT_8)) {
        g->island_result = RESULT_WON;
    }

    keys_take(&g->keys, SC_F2); /* with Ctrl it wrote the island into a file for its makers */

    if (keys_take(&g->keys, SC_P)) {
        object_window_debug(g, g->dragons[OWNER_PLAYER].x, g->dragons[OWNER_PLAYER].y);
        return true;
    }

    if (keys_take(&g->keys, SC_DIGIT_1)) {
        report_run(g, OWNER_COMPUTER);
    }

    if (keys_take(&g->keys, SC_GREY_PLUS)) {
        if (g->keys.down[SC_LSHIFT]) {
            g->settings.level = 9;
        } else {
            g->players[OWNER_PLAYER].money = 5000 * DOLLAR;
        }
    }

    return false;
}

/* ---- a turn ---- */

/* The first unit of the player at the pointer. MarkUnitAt, ISLE 1000:5d83 */
static void mark_unit_at_pointer(game_t *g)
{
    int nth = 1, number;

    do {
        number = find_at_point(g, g->pointer_x, g->pointer_y, nth);
        nth++;

        if (number == 0) {
            return;
        }
    } while (object_at(g, number)->building || object_at(g, number)->owner != OWNER_PLAYER);

    unit_mark(g, number);
}

/* In a fight a blow; otherwise the window of what is under the pointer, or the way for the marked unit. Returns whether
 * the turn's input is over. */
static bool take_first_button(game_t *g)
{
    const dragon_t *d = &g->dragons[OWNER_PLAYER];

    if (!keys_take(&g->keys, SC_SPACE) && !mouse_pressed(&g->mouse, MOUSE_LEFT)) {
        return false;
    }

    if (d->counter == COUNTER_READY) {
        strike(g);
        return false;
    }

    if (d->state != DRAGON_FLYING) {
        return false;
    }

    if (g->mark_kind == 0) {
        object_window_run(g, g->pointer_x, g->pointer_y);
    } else {
        g->mark_kind = 0;
        order_to_point(g, g->marked_unit, g->pointer_x, g->pointer_y, false);
    }

    return true;
}

/* In a fight a guard; otherwise the report. */
static bool take_second_button(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_PLAYER];

    if (!keys_take(&g->keys, SC_ENTER) && !mouse_pressed(&g->mouse, MOUSE_RIGHT)) {
        return false;
    }

    if (d->counter == COUNTER_READY) {
        d->counter = COUNTER_GUARD;
        return false;
    }

    if (d->state != DRAGON_FLYING) {
        return false;
    }

    report_run(g, OWNER_PLAYER);
    return true;
}

static bool take_window_keys(game_t *g)
{
    if (keys_take(&g->keys, SC_L)) {
        report_land_use(g);
    }

    if (keys_take(&g->keys, SC_O)) {
        options_run(g);
    }

    if (keys_take(&g->keys, SC_T) && g->keys.down[SC_CTRL]) {
        options_change_speed(g);
    }

    if (keys_take(&g->keys, SC_Y) && g->keys.down[SC_CTRL]) {
        options_change_scrolls(g);
    }

    if (keys_take(&g->keys, SC_M)) {
        report_island(g);
        return true;
    }

    return false;
}

/* To the units on command: come to the dragon, hold the place, go free, attack. D with Ctrl changes the detail. */
static void take_command(game_t *g)
{
    if (keys_take(&g->keys, SC_F)) {
        g->group_command = ORDER_GO;
    } else if (keys_take(&g->keys, SC_D)) {
        if (g->keys.down[SC_CTRL]) {
            g->detail_level = (uint8_t)(g->detail_level % 3 + 1);
        } else {
            g->group_command = ORDER_DEFEND;
        }
    } else if (keys_take(&g->keys, SC_S)) {
        g->group_command = COMMAND_RELEASE;
    } else if (keys_take(&g->keys, SC_A)) {
        g->group_command = ORDER_ATTACK;
    }
}

void input_player(game_t *g)
{
    if (g->cheat_level != 2) {
        open_cheats(g);
    } else if (take_cheats(g)) {
        return;
    }

    g->group_command = 0;

    if (keys_take(&g->keys, SC_ESC)) {
        g->mark_kind = 0;
    }

    if (take_first_button(g)) {
        return;
    }

    if (keys_take(&g->keys, SC_G)) {
        mark_unit_at_pointer(g);
    }

    if (keys_take(&g->keys, SC_B)) {
        spit_fire(g);
    }

    if (g->keys.down[SC_CTRL] && keys_take(&g->keys, SC_K) && !g->mouse.missing) {
        g->mouse.key_control = !g->mouse.key_control;
    }

    if (take_second_button(g) || take_window_keys(g)) {
        return;
    }

    take_command(g);
    input_steer(g);
}
