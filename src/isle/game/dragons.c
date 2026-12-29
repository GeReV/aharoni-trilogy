#include "isle/game/dragons.h"

#include <stdlib.h>

#include "isle/game/object_table.h"
#include "isle/game/tables.h"

enum {
    OFF_THE_MAP = 8000,
    FLYING_HEIGHT = 40,
    TOP_SPEED = 8,
    REST_TURNS = 90,
    IMAGE_FIRE = 30,
    VIEW_COLUMNS = SCREEN_W / 8,
    LOUDEST = 100
};

/* The stages of a rider in a fight, and of a dragon that spits. */
enum {
    COUNTER_NONE = 0,
    COUNTER_READY = 4,
    COUNTER_RAISE = 5,
    COUNTER_AIM = 6,
    COUNTER_STRIKE = 7,
    COUNTER_PARRIED = 8,
    COUNTER_PARRIED_END = 9,
    COUNTER_GUARD = 10,
    COUNTER_GUARDING = 11,
    COUNTER_GUARD_END = 12,
    COUNTER_SPIT = 15,
    COUNTER_SPIT_END = 18
};

static int sign_of(int value)
{
    return (value > 0) - (value < 0);
}

static int limited(int value, int low, int high)
{
    if (value < low) {
        return low;
    }

    return value > high ? high : value;
}

void dragon_reset(game_t *g, int side)
{
    dragon_t *d = &g->dragons[side];

    d->x = g->sides[side].home_x;
    d->y = g->sides[side].home_y;
    d->state = DRAGON_RISING;
    d->height = 0;
    d->phase = 0;

    if (side == OWNER_PLAYER) {
        g->pointer_x = d->x;
        g->pointer_y = d->y;
    }
}

void dragons_send_home(game_t *g)
{
    g->target.x = g->sides[OWNER_COMPUTER].home_x;
    g->target.y = g->sides[OWNER_COMPUTER].home_y;
    g->target.fixed = true;
    g->fire_at_target = false;

    if (g->debug_mode || g->island == 1) {
        g->dragons[OWNER_COMPUTER].x = OFF_THE_MAP;
        g->target.x = OFF_THE_MAP;
    }
}

/* ---- a fight ---- */

/* When they are close together: the left one faces right, the other one left. */
static void start_fight(game_t *g)
{
    dragon_t *a = &g->dragons[0], *b = &g->dragons[1];

    if (a->state != DRAGON_FLYING || b->state != DRAGON_FLYING || abs(a->x - b->x) > 16 || abs(a->y - b->y) > 8) {
        return;
    }

    dragon_t *left = a->x < b->x ? a : b, *right = left == a ? b : a;

    a->state = DRAGON_FIGHTING;
    b->state = DRAGON_FIGHTING;
    a->y = (int16_t)((a->y + b->y) / 2);
    b->y = a->y;
    left->x = (int16_t)((a->x + b->x) / 2 - 10);
    right->x = (int16_t)(left->x + 20);
    left->facing = 0;
    right->facing = -1;
    a->counter = COUNTER_NONE;
    b->counter = COUNTER_NONE;
    b->phase = a->phase;
    g->dragons_met = 0;
}

static void fight(game_t *g, int side)
{
    dragon_t *d = &g->dragons[side];

    switch (d->counter) {
    case COUNTER_RAISE:
        d->counter = COUNTER_AIM;
        d->wait = (uint8_t)(g->settings.dragon_wait * side + 2);
        break;
    case COUNTER_AIM:
        if (d->wait > 0) {
            d->wait--;
        } else {
            d->counter = COUNTER_STRIKE;
        }

        break;
    case COUNTER_STRIKE:
    case COUNTER_PARRIED_END:
        d->counter = COUNTER_READY;
        break;
    case COUNTER_GUARD_END:
        if (side == OWNER_PLAYER || game_random(g, 2) == 0) {
            d->counter = COUNTER_READY;
        } else {
            d->counter = COUNTER_RAISE;
        }

        break;
    case COUNTER_READY:
        if (side == OWNER_COMPUTER && game_random(g, 8) == 0) {
            d->counter = COUNTER_RAISE;
        }

        break;
    default:
        d->counter++;
        break;
    }

    d->phase = (uint8_t)((d->phase + 1) % BOB_LENGTH);
    d->trail[d->trail_pos] = 6;
}

static void beat(game_t *g, int winner)
{
    dragon_t *won = &g->dragons[winner], *lost = &g->dragons[1 - winner];

    mouse_center(&g->mouse);
    sound_request(g, EFFECT_DRAGON_BEATEN, LOUDEST);
    dragons_send_home(g);

    if (winner == OWNER_PLAYER) {
        g->settings.fights_won++;
    } else {
        g->settings.fights_lost++;
    }

    won->state = DRAGON_WON;
    lost->state = DRAGON_BEATEN;
    lost->counter = COUNTER_NONE;
    lost->dir_x = 0;
}

static void settle_strikes(game_t *g)
{
    if (g->dragons[OWNER_COMPUTER].counter == COUNTER_NONE) {
        return;
    }

    for (int side = 1; side >= 0; side--) {
        dragon_t *d = &g->dragons[side], *other = &g->dragons[1 - side];

        if (d->counter == COUNTER_GUARD_END && other->counter >= COUNTER_RAISE && other->counter <= COUNTER_STRIKE) {
            d->counter = COUNTER_GUARDING;
            other->wait = 0;
        } else if (d->counter == COUNTER_STRIKE) {
            if (other->counter >= COUNTER_GUARD && other->counter <= COUNTER_GUARD_END) {
                d->counter = COUNTER_PARRIED;
                sound_request(g, EFFECT_BLOW, LOUDEST);
                other->counter = COUNTER_GUARDING;
            } else {
                beat(g, side);
            }
        }
    }
}

/* ---- the view ---- */

/* Across, it only starts to move when the dragon is far from the middle, and then until it is there. */
static void chase(game_t *g)
{
    int column = g->dragons[OWNER_PLAYER].x / 8;

    if (!g->view_chasing) {
        g->view_chasing = column > g->view_x + 25 || column < g->view_x + 15;
        return;
    }

    g->view_x = (int16_t)limited(g->view_x, column - VIEW_COLUMNS, column);

    if (column > g->view_x + VIEW_COLUMNS / 2) {
        g->view_x++;
    } else if (column < g->view_x + VIEW_COLUMNS / 2) {
        g->view_x--;
    } else {
        g->view_chasing = false;
    }
}

static void move_view(game_t *g)
{
    const dragon_t *d = &g->dragons[OWNER_PLAYER];

    chase(g);
    g->view_y = (int16_t)limited(d->y - d->height / 2 - VIEW_H / 2, 0, g->map.height * TILE_SIZE - VIEW_H);
    g->view_x = (int16_t)limited(g->view_x, 0, g->map.width * 2 - VIEW_COLUMNS);
}

/* ---- the computer's ---- */

/* It flies to the player's, or to its target until the player's comes near. */
static void steer_enemy(game_t *g)
{
    dragon_t *d = &g->dragons[OWNER_COMPUTER];
    const dragon_t *player = &g->dragons[OWNER_PLAYER];

    if (d->state != DRAGON_FLYING) {
        return;
    }

    if (!g->target.fixed) {
        g->target.x = player->x;
        g->target.y = player->y;

        if (player->state == DRAGON_BEATEN) {
            dragons_send_home(g);
        }
    } else if (abs(player->x - d->x) < 140 && abs(player->y - d->y) < 80 && player->state == DRAGON_FLYING) {
        g->target.fixed = false;
    }

    d->dir_x = (int16_t)sign_of(g->target.x - d->x);
    d->dir_y = (int16_t)sign_of(g->target.y - d->y);

    if (d->dir_x == 0 && d->dir_y == 0 && g->fire_at_target) {
        d->state = DRAGON_SPITTING;
        d->counter = COUNTER_SPIT;
        g->fire_at_target = false;
    }
}

/* ---- a step ---- */

/* The ball of fire falls from the height of its head. SpitFire, ISLE 1000:5cfe */
static void spit(game_t *g, const dragon_t *d)
{
    object_t *ball = effect_new(g, KIND_FIRE_BALL, IMAGE_FIRE, d->x, d->y);

    ball->hp = 10;
    ball->full_hp = 10;
    ball->extra.air.height = (int16_t)(bob_heights[d->phase % BOB_LENGTH] + d->height - 6);
    ball->step_y = 4;
}

/* With the mouse it flies to the pointer. */
static int towards(int from, int to, int direction)
{
    if (direction > 0) {
        return from + TOP_SPEED > to ? to : from + TOP_SPEED;
    }

    if (direction < 0) {
        return from - TOP_SPEED < to ? to : from - TOP_SPEED;
    }

    return from;
}

static int faster(int speed, int direction, int last_direction)
{
    if (direction != last_direction) {
        return 1;
    }

    return speed < TOP_SPEED ? speed + 1 : TOP_SPEED;
}

/* After a fall dir_x still holds its speed until the player steers again; the original then read beyond its table. */
static uint8_t direction_of(const dragon_t *d)
{
    return directions[1 + sign_of(d->dir_x)][1 + sign_of(d->dir_y)];
}

static void fly(game_t *g, int side, uint8_t old_direction)
{
    dragon_t *d = &g->dragons[side];

    d->counter = COUNTER_NONE;
    d->phase = (uint8_t)((d->phase + 1) % BOB_LENGTH);

    if (d->dir_x != 0 || d->dir_y != 0) {
        d->trail[d->trail_pos] = direction_of(d);
        d->speed_x = (int16_t)faster(d->speed_x, d->dir_x, d->last_dir_x);
        d->speed_y = (int16_t)faster(d->speed_y, d->dir_y, d->last_dir_y);
    } else {
        d->trail[d->trail_pos] = old_direction;
        d->speed_x = 0;
        d->speed_y = 0;
    }

    d->last_dir_x = d->dir_x;
    d->last_dir_y = d->dir_y;

    if (side == OWNER_PLAYER && !g->mouse.key_control) {
        d->x = (int16_t)towards(d->x, g->pointer_x, d->dir_x);
        d->y = (int16_t)towards(d->y, g->pointer_y, d->dir_y);
    } else {
        d->x = (int16_t)(d->x + d->dir_x * d->speed_x);
        d->y = (int16_t)(d->y + d->dir_y * d->speed_y);
    }

    if (side == OWNER_PLAYER) {
        d->x = (int16_t)limited(d->x, 0, g->map.width * TILE_SIZE - 1);
        d->y = (int16_t)limited(d->y, 0, g->map.height * TILE_SIZE - 1);
    }
}

/* By an explosion: it spins and slows down. */
static void be_thrown(dragon_t *d)
{
    d->counter = COUNTER_NONE;

    if (d->speed_x > 0) {
        d->speed_x--;
    }

    if (d->speed_y > 0) {
        d->speed_y--;
    }

    d->x = (int16_t)(d->x + d->dir_x * d->speed_x);
    d->y = (int16_t)(d->y + d->dir_y * d->speed_y);

    if (d->speed_x == 0) {
        d->state = DRAGON_FLYING;
    }
}

/* It spins and falls, faster and faster, with dir_x for its speed, and goes home. */
static void fall(game_t *g, int side)
{
    dragon_t *d = &g->dragons[side];

    d->height = (int16_t)(d->height - d->dir_x);
    d->dir_x++;

    if (d->height > 0) {
        return;
    }

    d->y = g->sides[side].home_y;
    d->x = g->sides[side].home_x;
    d->height = 0;
    d->wait = 0;
    d->phase = 0;

    if (side == OWNER_PLAYER) {
        d->state = DRAGON_RISING;
    } else {
        d->state = DRAGON_RESTING;
        dragons_send_home(g);
    }
}

static void rise(dragon_t *d)
{
    d->height = rise_heights[d->phase % RISE_LENGTH];
    d->phase++;

    if (d->phase == RISE_LENGTH) {
        d->height = FLYING_HEIGHT;
        d->phase = 0;
        d->state = DRAGON_FLYING;
    }
}

static void move_dragon(game_t *g, int side)
{
    dragon_t *d = &g->dragons[side];
    uint8_t old_direction = d->trail[d->trail_pos % TRAIL_LENGTH];

    d->trail_pos = (uint8_t)((d->trail_pos + 1) % TRAIL_LENGTH);

    switch ((dragon_state_t)d->state) {
    case DRAGON_SPITTING:
        d->trail[d->trail_pos] = 4;

        if (d->counter < COUNTER_SPIT_END) {
            d->counter++;
        } else {
            spit(g, d);
            d->counter = COUNTER_NONE;
            d->state = DRAGON_FLYING;
        }

        break;
    case DRAGON_FIGHTING:
        fight(g, side);
        break;
    case DRAGON_THROWN:
        d->trail[d->trail_pos] = (uint8_t)((old_direction + 1) % TRAIL_LENGTH);
        be_thrown(d);
        break;
    case DRAGON_FLYING:
        fly(g, side, old_direction);
        break;
    case DRAGON_RESTING:
        d->wait++;

        if (d->wait == REST_TURNS) {
            d->state = DRAGON_RISING;
            d->phase = 0;
        }

        d->trail[d->trail_pos] = old_direction;
        break;
    case DRAGON_WON: /* the trail keeps what it had */
        d->counter = COUNTER_NONE;
        d->phase = (uint8_t)((d->phase + 1) % BOB_LENGTH);

        if (g->dragons[1 - side].state != DRAGON_BEATEN) {
            d->state = DRAGON_FLYING;
        }

        break;
    case DRAGON_RISING:
        d->trail[d->trail_pos] = old_direction;
        rise(d);
        break;
    case DRAGON_BEATEN:
    default:
        d->trail[d->trail_pos] = (uint8_t)((old_direction + 1) % TRAIL_LENGTH);
        fall(g, side);
        break;
    }
}

void dragons_move(game_t *g)
{
    start_fight(g);

    if (g->mouse.key_control) {
        g->pointer_x = g->dragons[OWNER_PLAYER].x;
        g->pointer_y = g->dragons[OWNER_PLAYER].y;
    }

    move_view(g);
    steer_enemy(g);
    move_dragon(g, OWNER_PLAYER);
    move_dragon(g, OWNER_COMPUTER);
    settle_strikes(g);
}
