#include "skate/game/quick.h"

#include <string.h>

#include "host/host.h"
#include "skate/game/motion.h"
#include "skate/game/player.h"

enum {
    STEPS = 4,          /* in an update */
    UPDATE_MS = 110,    /* four steps */
    STEP_PIXELS = 2,
    COLUMN_PIXELS = 8,
    VIEW_UNITS = 4,     /* the view moves by half pixels and more */
    COLUMN_UNITS = COLUMN_PIXELS * VIEW_UNITS,
    LEFT_BANK = 0x11,   /* the tilted poses facing left */
    HEAD = 62           /* pixels from the feet */
};

static const uint8_t move_keys[QUICK_KEYS] = {SC_LEFT, SC_RIGHT, SC_INS, SC_Z};

static bool is_riding(const player_t *p)
{
    return p->state == PS_RIDE_LEFT || p->state == PS_RIDE_RIGHT;
}

static int direction(const player_t *p)
{
    return p->state == PS_RIDE_RIGHT ? 1 : -1;
}

bool quick_is_on(const game_t *g)
{
    return g->quick.playing && !g->original;
}

bool quick_is_running(const game_t *g)
{
    return quick_is_on(g) && is_riding(&g->player);
}

/* ---- the view ---- */

static int32_t limited(int32_t value, int32_t least, int32_t most)
{
    if (value < least) {
        return least;
    }

    return value > most ? most : value;
}

static int32_t nearest(int32_t value, int unit)
{
    return (value + unit / 2) / unit;
}

static bool view_was_moved(const game_t *g)
{
    const quick_t *q = &g->quick;

    return nearest(q->view_x, COLUMN_UNITS) != g->scr_x || nearest(q->view_y, VIEW_UNITS) != g->scr_y;
}

static void take_view(game_t *g)
{
    g->quick.view_x = g->scr_x * COLUMN_UNITS;
    g->quick.view_y = g->scr_y * VIEW_UNITS;
    g->quick.view_way_x = g->quick.view_way_y = 0;
}

static int8_t way(int32_t from, int32_t to, int8_t before)
{
    if (from == to) {
        return before;
    }

    return to > from ? 1 : -1;
}

/* follow_player's limits, for where the board is, in pixels. */
static void follow(game_t *g)
{
    quick_t *q = &g->quick;

    if (g->freeze) {
        return;
    }

    const quick_place_t at = q->to;
    int32_t x = at.x * VIEW_UNITS;
    int32_t foot = (at.y + player_pose_camera_y[g->player.pose]) * VIEW_UNITS;
    int32_t head = foot - HEAD * VIEW_UNITS;
    int32_t view_x = q->view_x;
    int32_t view_y = q->view_y;

    if (x - view_x > 22 * COLUMN_UNITS) {
        view_x += STEP_PIXELS * VIEW_UNITS;
    }

    if (x - view_x < 16 * COLUMN_UNITS) {
        view_x -= STEP_PIXELS * VIEW_UNITS;
    }

    if (foot - view_y > 128 * VIEW_UNITS) {
        view_y += VIEW_UNITS / 2;
    }

    if (head - view_y < 64 * VIEW_UNITS) {
        view_y -= VIEW_UNITS / 2;
    }

    view_x = limited(view_x, x - 30 * COLUMN_UNITS, x - 8 * COLUMN_UNITS);
    view_y = limited(view_y, foot - 160 * VIEW_UNITS, head - 32 * VIEW_UNITS);
    view_x = limited(view_x, 0, (g->map.width * TILE_SIZE - SCREEN_W) * VIEW_UNITS);
    view_y = limited(view_y, 0, (g->map.height * TILE_SIZE - PLAYFIELD_H) * VIEW_UNITS);

    q->view_way_x = way(q->view_x, view_x, q->view_way_x);
    q->view_way_y = way(q->view_y, view_y, q->view_way_y);
    q->view_x = view_x;
    q->view_y = view_y;
    g->scr_x = (int16_t)nearest(view_x, COLUMN_UNITS);
    g->scr_y = (int16_t)nearest(view_y, VIEW_UNITS);
}

static int32_t next_whole(int32_t value, int unit, int way)
{
    if (way == 0) {
        return nearest(value, unit);
    }

    return way > 0 ? (value + unit - 1) / unit : value / unit;
}

void quick_hand_over(game_t *g)
{
    quick_t *q = &g->quick;

    memset(q->tapped, 0, sizeof q->tapped);

    if (!q->moving) {
        return;
    }

    q->moving = false;

    if (!view_was_moved(g)) {
        g->scr_x = (int16_t)next_whole(q->view_x, COLUMN_UNITS, q->view_way_x);
        g->scr_y = (int16_t)next_whole(q->view_y, VIEW_UNITS, q->view_way_y);
    }
}

/* ---- the steps ---- */

/* On the way of a cell, from its first height to its last. */
static int on_the_way(const quick_t *q, int from, int to)
{
    return to + (from - to) * q->cell / STEPS;
}

static void note_place(game_t *g)
{
    const player_t *p = &g->player;
    quick_t *q = &g->quick;

    q->to.x = p->x + q->behind;
    q->to.y = on_the_way(q, q->from_y, p->y);
}

static void note_view(quick_t *q)
{
    q->to.view_x = q->view_x;
    q->to.view_y = q->view_y;
}

/* From where the player is, as nothing is on its way. */
static void start_afresh(game_t *g)
{
    quick_t *q = &g->quick;

    q->moving = true;
    q->cell = 0;
    q->behind = 0;
    take_view(g);
    note_place(g);
    note_view(q);
}

/* What the original does in one update of riding: the whole next column at once. The board then needs four steps. */
static void begin_cell(game_t *g)
{
    player_t *p = &g->player;
    quick_t *q = &g->quick;
    int dir = direction(p);
    int x = p->x;

    q->from_y = p->y;
    q->from_y2 = p->y2;
    p->y_prev_frame = p->y_at_frame;
    p->y_at_frame = p->y;

    bool on_ground = player_roll(g, dir);

    q->behind = (int8_t)(x - p->x);
    q->cell = STEPS;

    if (on_ground) {
        player_ride_keys(g, dir);
    }

    player_grab(g);
}

/* Lets the rules see the keys that were tapped since they last looked. */
static void press_tapped(game_t *g, bool was_down[QUICK_KEYS])
{
    for (int i = 0; i < QUICK_KEYS; i++) {
        bool *key = &g->keys.down[move_keys[i]];
        was_down[i] = *key;
        *key = *key || g->quick.tapped[i];
    }
}

static void release_tapped(game_t *g, const bool was_down[QUICK_KEYS])
{
    for (int i = 0; i < QUICK_KEYS; i++) {
        g->keys.down[move_keys[i]] = was_down[i];
        g->quick.tapped[i] = false;
    }
}

static void take_step(game_t *g, uint32_t time)
{
    const player_t *p = &g->player;
    quick_t *q = &g->quick;

    if (!q->moving || q->last_x != p->x || q->last_y != p->y) { /* the updates have moved the skater */
        start_afresh(g);
    } else if (view_was_moved(g)) {
        take_view(g);
    }

    if (q->cell == 0 && q->behind == 0) {
        bool was_down[QUICK_KEYS];

        press_tapped(g, was_down);
        begin_cell(g);
        release_tapped(g, was_down);
    }

    if (q->cell > 0) {
        q->cell--;
    }

    if (q->behind != 0) {
        q->behind = (int8_t)(q->behind + (q->behind > 0 ? -STEP_PIXELS : STEP_PIXELS));
    }

    q->from = q->to;
    note_place(g);
    follow(g);
    note_view(q);
    q->step_ms = time;
    q->last_x = p->x;
    q->last_y = p->y;

    if (!quick_is_running(g)) {
        quick_hand_over(g);
    }
}

bool quick_take_steps(game_t *g)
{
    quick_t *q = &g->quick;
    bool any = false;

    if (!g->in_level || !quick_is_on(g)) {
        return false;
    }

    if ((int32_t)(host_time_ms() - q->clock_ms) > UPDATE_MS) {
        q->clock_ms = host_time_ms(); /* after a pause */
        q->step = 0;
    }

    for (;;) {
        uint32_t due = q->clock_ms + (uint32_t)q->step * UPDATE_MS / STEPS;

        if ((int32_t)(host_time_ms() - due) < 0) {
            return any;
        }

        if (quick_is_running(g)) {
            take_step(g, due);
            any = true;
        }

        if (++q->step == STEPS) {
            q->step = 0;
            q->clock_ms += UPDATE_MS;
        }
    }
}

/* ---- keys ---- */

static int move_key(uint8_t scan_code)
{
    for (int i = 0; i < QUICK_KEYS; i++) {
        if (move_keys[i] == scan_code) {
            return i;
        }
    }

    return -1;
}

void quick_key_down(game_t *g, uint8_t scan_code)
{
    quick_t *q = &g->quick;
    int key = move_key(scan_code);

    if (key < 0 || !g->in_level || !quick_is_running(g) || g->keys.down[scan_code]) {
        return;
    }

    q->tapped[key] = true;

    if (is_riding(&g->player) && g->player.vx == 0 && q->behind == 0) {
        q->cell = 0;
        q->clock_ms = host_time_ms(); /* the first step comes at once */
        q->step = 0;
    }
}

bool quick_key_up(const game_t *g, uint8_t scan_code)
{
    return move_key(scan_code) >= 0 && g->in_level && quick_is_running(g);
}

/* ---- pictures ---- */

/* Rounded towards "to", so that a step shows at once. */
static int32_t part_of_step(int32_t from, int32_t to, int32_t left)
{
    return to + (from - to) * left / UPDATE_MS;
}

/* The pose of the board on its way: it tilts with it. */
static int pose_now(const game_t *g)
{
    const player_t *p = &g->player;
    const quick_t *q = &g->quick;

    if (q->cell == 0) {
        return p->pose;
    }

    int tilt = on_the_way(q, q->from_y, p->y) - on_the_way(q, q->from_y2, p->y2);
    return (int)limited(tilt, -16, 16) / 2 + 8 + (p->facing > 0 ? 0 : LEFT_BANK);
}

void quick_place_in(const game_t *g, picture_t *picture, uint32_t time)
{
    const quick_t *q = &g->quick;

    if (!g->in_level || !quick_is_running(g) || !q->moving) {
        return;
    }

    /* without smooth motion the steps show as they are */
    int32_t passed = motion_is_smooth(g) ? (int32_t)(time - q->step_ms) * STEPS : UPDATE_MS;
    int32_t left = UPDATE_MS - limited(passed, 0, UPDATE_MS);
    int pose = pose_now(g);
    int32_t x = part_of_step(q->from.x, q->to.x, left);
    int32_t y = part_of_step(q->from.y, q->to.y, left);
    int player_origin_x = 0;

    picture->camera.x = (int)(part_of_step(q->from.view_x, q->to.view_x, left) / VIEW_UNITS);
    picture->camera.y = (int)(part_of_step(q->from.view_y, q->to.view_y, left) / VIEW_UNITS);

    for (int i = 0; i < picture->count; i++) {
        picture_item_t *item = &picture->items[i];
        int dx = 0;
        int dy = 0;

        if (item->id == ID_PLAYER) {
            player_origin_x = item->origin_x;
            item->sprite = game_sprite(g, pose);
        } else if (item->id == ID_ARM) { /* comes after the player */
            dx = item->origin_x - player_origin_x;
            dy = player_pose_y[pose];
        } else {
            continue;
        }

        item->origin_x = (int16_t)(g->origin_x + dx);
        item->origin_y = (int16_t)(g->origin_y + dy);
        item->x = (int16_t)(x + dx);
        item->y = (int16_t)(y + dy);
    }
}

void quick_place_in_slide(const game_t *g, slide_t *slide, uint32_t time)
{
    if (!g->in_level || !quick_is_running(g) || !g->quick.moving) {
        return;
    }

    quick_place_in(g, &slide->to, time);
    slide->from_camera = slide->to.camera;

    for (int i = 0; i < slide->to.count; i++) {
        const picture_item_t *item = &slide->to.items[i];

        if (item->id == ID_PLAYER || item->id == ID_ARM) {
            slide->from_x[i] = item->x;
            slide->from_y[i] = item->y;
        }
    }
}
