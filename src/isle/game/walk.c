#include "isle/game/walk.h"

#include <stdlib.h>

#include "isle/game/find.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"

typedef struct step {
    int x, y; /* -1, 0 or 1 */
} step_t;

void walk_to(const game_t *g, object_t *o, int x, int y)
{
    if (land_ground_at(g, x, y) < GROUND_WALKABLE) {
        return;
    }

    o->dest_x = (int16_t)x;
    o->dest_y = (int16_t)y;
    o->mode = MODE_DUCH;
}

/* ---- a step ---- */

/* By 90 degrees: to the left if direction is 1, else to the right. TurnStep, ISLE 1000:2d29 */
static step_t turned(step_t step, int direction)
{
    step_t result;

    if (direction == 1) {
        result.x = step.y;
        result.y = -step.x;
    } else {
        result.x = -step.y;
        result.y = step.x;
    }

    return result;
}

/* From one place towards another; 0 when it is less than a step away, and then it is there. */
static int direction_to(int16_t *from, int to, int speed)
{
    if (*from > to + speed - 1) {
        return -1;
    }

    if (*from < to - speed + 1) {
        return 1;
    }

    *from = (int16_t)to;
    return 0;
}

/* Two pictures for each way take turns. */
static int next_frame(int frame, int first)
{
    return frame == first + 1 ? first : first + 1;
}

static void take_step(object_t *o, step_t step, int x, int y)
{
    o->x = (int16_t)x;
    o->y = (int16_t)y;
    o->step_x = (int16_t)step.x;
    o->step_y = (int16_t)step.y;
    o->facing = step.x < 0 ? -1 : 0;

    if (step.x != 0) {
        o->frame = (int16_t)next_frame(o->frame, 5);
    } else if (step.y > 0) {
        o->frame = (int16_t)next_frame(o->frame, 1);
    } else if (step.y < 0) {
        o->frame = (int16_t)next_frame(o->frame, 3);
    }
}

/* Begins to go round, by the left or by the right. */
static void meet_obstacle(game_t *g, object_t *o, step_t step)
{
    o->extra.unit.turn_dir = (int16_t)game_random(g, 2);
    step = turned(step, 1 - o->extra.unit.turn_dir);
    o->step_x = (int16_t)step.x;
    o->step_y = (int16_t)step.y;
    o->mode = MODE_OBSTACLE;
}

static void go_round(const game_t *g, object_t *o, int speed_x, int speed_y)
{
    step_t step;
    int tries = 4;

    step.x = o->step_x;
    step.y = o->step_y;
    step = turned(step, o->extra.unit.turn_dir);

    while (tries > 0 && land_ground_at(g, o->x + step.x * speed_x, o->y + step.y * speed_y) < GROUND_WALKABLE) {
        step = turned(step, 1 - o->extra.unit.turn_dir);
        tries--;
    }

    if (tries == 0) {
        o->step_x = 0;
        o->step_y = 0;
        return;
    }

    int x = o->x + step.x * speed_x, y = o->y + step.y * speed_y;

    if (x == o->dest_x || y == o->dest_y) {
        o->mode = MODE_DUCH;
    }

    take_step(o, step, x, y);
}

void walk_step(game_t *g, int number, int speed_x, int speed_y)
{
    object_t *o = object_at(g, number);
    step_t step;

    if (o->mode == MODE_OBSTACLE) {
        go_round(g, o, speed_x, speed_y);
        return;
    }

    step.x = direction_to(&o->x, o->dest_x, speed_x);
    step.y = direction_to(&o->y, o->dest_y, speed_y);

    if (step.x == 0 && step.y == 0) {
        o->mode = MODE_ORDER_DONE;
        return;
    }

    int x = o->x + step.x * speed_x, y = o->y + step.y * speed_y;

    if (land_ground_at(g, x, y) < GROUND_WALKABLE) {
        if (step.x == 0 || step.y == 0) {
            meet_obstacle(g, o, step);
            return;
        }

        if (land_ground_at(g, o->x, y) >= GROUND_WALKABLE) {
            step.x = 0;
            x = o->x;
        } else if (land_ground_at(g, x, o->y) >= GROUND_WALKABLE) {
            step.y = 0;
            y = o->y;
        } else {
            if (game_random(g, 2) == 0) {
                step.y = 0;
            } else {
                step.x = 0;
            }

            meet_obstacle(g, o, step);
            return;
        }
    }

    take_step(o, step, x, y);
}

/* ---- where to ---- */

void walk_near_post(game_t *g, object_t *o)
{
    if (abs(o->x - o->extra.unit.post_x) > 80 || abs(o->y - o->extra.unit.post_y) > 40) {
        walk_to(g, o, o->extra.unit.post_x, o->extra.unit.post_y);
        return;
    }

    if (o->mode == MODE_ORDER_DONE || o->mode == MODE_READY || game_random(g, 30) == 0) {
        int x = game_random(g, 60) * 2 + o->x - 60;
        int y = game_random(g, 80) + o->y - 40;

        walk_to(g, o, x, y);
    }
}

static void follow_nearest(game_t *g, object_t *o)
{
    o->extra.unit.follow = g->nearest;

    if (g->nearest > 0) {
        const object_t *target = object_at(g, g->nearest);

        walk_to(g, o, target->x, target->y);
    } else {
        o->mode = MODE_READY;
    }
}

void walk_after_unit(game_t *g, object_t *o)
{
    int follow = o->extra.unit.follow;

    if (follow == 0 || !find_is_live_target(g, follow)) {
        follow_nearest(g, o);
        return;
    }

    o->dest_x = object_at(g, follow)->x;
    o->dest_y = object_at(g, follow)->y;

    if (o->mode != MODE_OBSTACLE) {
        o->mode = MODE_DUCH;
    }
}

void walk_after_building(game_t *g, object_t *o)
{
    int follow = o->extra.unit.follow;

    if (follow == 0 || !find_is_target(g, follow)) {
        follow_nearest(g, o);
    } else if (o->mode != MODE_OBSTACLE) {
        walk_to(g, o, object_at(g, follow)->x, object_at(g, follow)->y);
    }
}

void walk_hold_post(game_t *g, int number)
{
    object_t *o = object_at(g, number);

    if (g->in_range > 0) {
        const object_t *enemy = object_at(g, g->in_range);

        walk_to(g, o, enemy->x, enemy->y);
        return;
    }

    if (o->x != o->extra.unit.post_x || o->y != o->extra.unit.post_y) {
        walk_to(g, o, o->extra.unit.post_x, o->extra.unit.post_y);
        return;
    }

    o->frame = 0;

    /* A badly hurt unit of the computer goes to a temple. */
    if (*side_count(g, OWNER_COMPUTER, KIND_TEMPLE) > 0 && o->owner == OWNER_COMPUTER && o->full_hp / 4 > o->hp) {
        o->order = ORDER_GO_TO;
        o->extra.unit.follow = (int16_t)find_nearest_temple(g, o->x, o->y, o->owner);
        o->mode = MODE_DUCH;
    }
}
