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
    HEAD = 62 /* pixels from the feet */
};

static const uint8_t move_keys[QUICK_KEYS] = {SC_LEFT, SC_RIGHT, SC_INS, SC_Z};

static bool is_riding(const player_t *p)
{
    return p->state == PS_RIDE_LEFT || p->state == PS_RIDE_RIGHT;
}

static bool is_in_the_air(const player_t *p)
{
    return p->state == PS_AIR_LEFT || p->state == PS_AIR_RIGHT;
}

static int direction(const player_t *p)
{
    return p->state == PS_RIDE_RIGHT || p->state == PS_AIR_RIGHT ? 1 : -1;
}

bool quick_is_on(const game_t *g)
{
    return g->quick.playing && !g->original;
}

bool quick_is_running(const game_t *g)
{
    return quick_is_on(g) && (is_riding(&g->player) || is_in_the_air(&g->player));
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

/* On the way from where the cell began. A jump does not cut that short: it starts at the player's height, as in the
 * original, and the board makes up for the rest in the air. */
static int on_the_way(const quick_t *q, int y, int below)
{
    return y + below * q->rise / STEPS;
}

static void note_place(game_t *g)
{
    const player_t *p = &g->player;
    quick_t *q = &g->quick;

    q->to.x = p->x + q->behind;
    q->to.y = on_the_way(q, p->y, q->below);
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
    q->cell = q->rise = q->fall_step = q->turn_wait = 0;
    q->steering = false;
    q->behind = 0;
    take_view(g);
    note_place(g);
    note_view(q);
}

/* What the original does in one update of riding: the whole next column at once. The board then needs four steps.
 * Returns true if a jump has to wait for the next step: a board that sets off rolls for a step first, and so lands on
 * the original's column. */
static bool begin_cell(game_t *g)
{
    player_t *p = &g->player;
    quick_t *q = &g->quick;
    int dir = direction(p);
    int x = p->x;
    int y = on_the_way(q, p->y, q->below);
    int y2 = on_the_way(q, p->y2, q->below2);

    p->y_prev_frame = p->y_at_frame;
    p->y_at_frame = p->y;

    bool on_ground = player_roll(g, dir);

    q->fall_step = 0; /* it may be a jump, or the way off an edge */
    q->steering = false;
    q->behind = (int8_t)(x - p->x);
    q->below = (int16_t)(y - p->y);
    q->below2 = (int16_t)(y2 - p->y2);
    q->cell = q->rise = STEPS;

    if (on_ground && q->behind != 0 && player_jump_held(g)) {
        return true;
    }

    if (on_ground) {
        player_ride_keys(g, dir);
        q->cell = is_in_the_air(p) ? 0 : STEPS;
    }

    player_grab(g);
    return false;
}

/* A jump from the middle of a cell. */
static void jump_off(game_t *g)
{
    quick_t *q = &g->quick;

    q->cell = q->fall_step = 0;
    q->steering = true;
    q->column_step = 0;
    player_ride_keys(g, direction(&g->player));
}

/* The picture turns where it is, and then goes back the 6 pixels that it does in the original. */
static void turn_in_air(game_t *g, int dir)
{
    quick_t *q = &g->quick;
    int board = g->player.x + q->behind;

    player_turn_in_air(g, dir);
    q->behind = (int8_t)(board + AIR_TURN_ORIGIN * dir - g->player.x);
    q->from.x += AIR_TURN_ORIGIN * dir; /* seen from the new origin */
    q->below2 = q->below; /* it stands on its end at once */
    q->turn_wait = STEPS;
    q->steering = false;
}

/* May the next column be looked at now? Once in an update, as in the original, or else the board would find gaps that
 * the original's never sees: together with the speed, or if a riding key goes down later, at once and from then on in
 * the same step. After a jump from the middle of a cell the board so stays behind until the key is let go. */
static bool column_is_due(game_t *g)
{
    quick_t *q = &g->quick;

    if (g->player.vx == 0) {
        q->steering = false;
        return false;
    }

    if (!q->steering && q->behind == 0) {
        q->steering = true;
        q->column_step = q->fall_step;
    }

    return q->steering && q->fall_step == q->column_step;
}

/* The original's fall of a whole update at once. The board then needs four steps. */
static void begin_fall(game_t *g, int dir)
{
    player_t *p = &g->player;
    quick_t *q = &g->quick;
    int y = on_the_way(q, p->y, q->below);
    int y2 = on_the_way(q, p->y2, q->below2);

    p->y_prev_frame = p->y_at_frame;
    p->y_at_frame = p->y;
    player_fall(g, dir);
    q->below = (int16_t)(y - p->y);
    q->below2 = (int16_t)(y2 - p->y2);
    q->rise = STEPS;
}

/* A step in the air. */
static void fly(game_t *g)
{
    player_t *p = &g->player;
    quick_t *q = &g->quick;
    int dir = direction(p);
    bool landed = false;

    player_steer_in_air(g, dir);

    if (column_is_due(g) && player_can_fly_on(g, dir)) {
        p->x = (int16_t)(p->x + COLUMN_PIXELS * dir);
        q->behind = (int8_t)(q->behind - COLUMN_PIXELS * dir);
    }

    if (q->fall_step == 0) {
        begin_fall(g, dir);
        landed = g->landed;
    }

    q->fall_step = (uint8_t)((q->fall_step + 1) % STEPS);

    if (q->turn_wait > 0) {
        q->turn_wait--;
    }

    if (landed) {
        player_land(g, dir);
    } else if (q->turn_wait == 0 && g->keys.down[dir > 0 ? SC_LEFT : SC_RIGHT]) {
        turn_in_air(g, dir);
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

/* What the rules have seen is no tap any longer, but for a jump that has to wait. */
static void release_tapped(game_t *g, const bool was_down[QUICK_KEYS], bool jump_waits)
{
    for (int i = 0; i < QUICK_KEYS; i++) {
        bool *key = &g->keys.down[move_keys[i]];
        bool is_jump = move_keys[i] == SC_INS || move_keys[i] == SC_Z;

        g->quick.tapped[i] = jump_waits && is_jump && *key;
        *key = was_down[i];
    }
}

/* The rules' part of a step. */
static void move(game_t *g)
{
    const player_t *p = &g->player;
    quick_t *q = &g->quick;
    bool was_down[QUICK_KEYS];
    bool jump_waits = false;
    bool rolling = is_riding(p) && (q->cell != 0 || q->behind != 0 || q->rise != 0);

    press_tapped(g, was_down);

    if (rolling && q->cell > 0 && !p->back_in_air && player_jump_held(g)) {
        jump_off(g);
    } else if (rolling || q->cell > 0) { /* on the way to the next column, perhaps already off the edge */
        for (int i = 0; i < QUICK_KEYS; i++) {
            g->keys.down[move_keys[i]] = was_down[i];
        }

        return;
    } else if (is_riding(p)) {
        jump_waits = begin_cell(g);
    }

    if (is_in_the_air(p) && q->cell == 0) {
        fly(g);
    }

    release_tapped(g, was_down, jump_waits);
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

    q->from = q->to;
    move(g);

    if (q->cell > 0) {
        q->cell--;
    }

    if (q->rise > 0) {
        q->rise--;
    }

    if (q->behind != 0) {
        q->behind = (int8_t)(q->behind + (q->behind > 0 ? -STEP_PIXELS : STEP_PIXELS));
    }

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

    uint32_t next = q->clock_ms + (uint32_t)q->step * UPDATE_MS / STEPS;

    if ((int32_t)(host_time_ms() - next) > UPDATE_MS) { /* after a pause; a slow display catches up instead */
        q->clock_ms = host_time_ms();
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

    if (is_riding(&g->player) && g->player.vx == 0 && q->behind == 0 && (q->rise == 0 || q->below == 0)) {
        q->cell = q->rise = 0;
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

    if (q->rise == 0) {
        return p->pose;
    }

    int tilt = on_the_way(q, p->y, q->below) - on_the_way(q, p->y2, q->below2);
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
