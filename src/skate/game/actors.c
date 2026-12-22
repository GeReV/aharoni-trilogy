#include "skate/game/actors.h"

#include <stdio.h>
#include <stdlib.h>

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/bosses.h"
#include "skate/game/enemies.h"
#include "skate/game/items.h"
#include "skate/game/player.h"
#include "skate/game/terrain.h"
#include "skate/game/weapon.h"

/* act_Sine, SKATE 20f7:0004 */
static const int16_t sine[16] = {0, 12, 23, 30, 32, 30, 23, 12, 0, -12, -23, -30, -32, -30, -23, -12};

/* What is not written yet stops the program, naming it. */
static void not_written(const char *what, int number)
{
    fprintf(stderr, "skate: %s %d is not written yet\n", what, number);
    abort();
}

static void wrapper(actor_t *a)
{
    a->x = (int16_t)(a->x + a->vx);
    if (a->x < actor_range_min(a)) {
        a->x = actor_range_max(a);
    } else if (a->x > actor_range_max(a)) {
        a->x = actor_range_min(a);
    }
}

static void fall(actor_t *a)
{
    if (a->state == 2) {
        a->vy = (int16_t)(a->vy + 2);
        if (a->vy > 16) {
            a->vy = 16;
        }
    }
}

static void spark(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    if (a->count > 0) {
        a->frame++;
        a->count--;
    } else {
        actor_free(g, slot);
    }
    fall(a);
}

static void patroller(game_t *g, actor_t *a)
{
    if (a->state == 0) {
        a->frame = 0;
        if (random_below(&g->random_seed, 10) == 0) {
            a->state = a->direction < 0 ? 8 : 7;
        }
    } else if (a->state == 7) {
        a->frame = (int16_t)(1 - a->frame);
        a->direction = 1;
        a->x = (int16_t)(a->x + 4);
        if (a->x > actor_range_max(a)) {
            a->state = 8;
        } else if (random_below(&g->random_seed, 10) == 0) {
            a->state = 0;
        }
    } else if (a->state == 8) {
        a->x = (int16_t)(a->x - 4);
        a->frame = (int16_t)(1 - a->frame);
        a->direction = -1;
        if (a->x < actor_range_min(a)) {
            a->state = 7;
        } else if (random_below(&g->random_seed, 10) == 0) {
            a->state = 0;
        }
    }
}

static bool off_screen(const game_t *g, const actor_t *a, int top)
{
    return a->x / 8 > g->scr_x + 40 || a->x / 8 < g->scr_x || a->y < g->scr_y - top || a->y > g->scr_y + 192;
}

/* A trail of sparks behind the shot. */
static void shot_trail(game_t *g, int sprite, const actor_t *a)
{
    int x = random_below(&g->random_seed, 8) + a->x;
    int y = random_below(&g->random_seed, 16) + a->y - 8;
    int vy = 2 - random_below(&g->random_seed, 5);
    actor_model_t m = actor_model(sprite, x, y, 0, vy, KIND_SPARK, 0, 2, 0, 0);

    if (actor_spawn(g, &m)) {
        g->actors[g->last_slot].count = 3;
    }
}

static void player_shot(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    if (off_screen(g, a, 32) || a->hp <= 0) {
        if (a->hp <= 0) {
            for (s->yr = 1; s->yr <= g->detail * 4; s->yr++) {
                int vx = random_below(&g->random_seed, 17) - 8;
                int vy = random_below(&g->random_seed, 16) - 10;
                actor_model_t m = actor_model(0x42, a->x, a->y, vx, vy, KIND_SPARK, 2, 3, 0, 0);
                actor_spawn_low(g, &m, 3, 0);
            }
            if (g->detail > 0) {
                s->yr = g->detail * 4; /* a Pascal for leaves its variable at the last value */
            }
        }
        actor_free(g, slot);
        return;
    }
    if (a->state == 10 && g->detail > 0) {
        s->probe_x = a->sprite >= 0x68 ? 0x68 : 0x62;
        shot_trail(g, s->probe_x, a);
        if (g->detail == 2) {
            shot_trail(g, s->probe_x, a);
        }
    }
    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    a->frame++;
    if (a->frame >= a->count) {
        a->frame = 0;
    }
    weapon_shot_hit_test(g, slot);
}

static void protector(game_t *g, actor_t *a, actor_scratch_t *s)
{
    const player_t *p = &g->player;

    s->probe_x = (p->facing + 8) / 2 + p->x;
    if (abs(p->pose - 0x23) <= 1) {
        s->probe_x = (0x23 - p->pose + 1) * 4 + p->x;
    }
    s->yl = player_pose_camera_y[p->pose] + p->y + a->aux2;
    if (a->state == 3) {
        a->state = 0;
        a->aux1 = (int16_t)(g->frame_count % 16);
        return;
    }
    s->yr = (g->frame_count + 16 - a->aux1) % 16; /* the phase */
    a->x = (int16_t)(s->probe_x + sine[s->yr]);
    if (s->yr == 4) {
        a->layer = 2;
    } else if (s->yr == 12) {
        a->layer = 3;
    }
    if (s->yr >= 4) {
        s->yr -= 4;
    } else {
        s->yr += 12;
    }
    a->y = (int16_t)((-a->aux2 - 31) * sine[s->yr] / 112 + s->yl);
}

static void one_shot(game_t *g, actor_t *a)
{
    if (g->page != 0) {
        return;
    }
    if (a->frame + 1 < a->count) {
        a->frame++;
    } else {
        a->kind = KIND_STATIC;
        g->exit_open = true;
    }
}

static void timer(game_t *g, actor_t *a)
{
    if (a->count == 0) {
        g->exit_open = true;
    } else {
        a->count--;
    }
}

/* Out, then back down onto (aux1, aux2), where it opens what its key opens. */
static void thrown(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->x == a->aux1 && a->y == a->aux2 && a->layer == 2) {
        items_arrive(g, a->aux1, actor_key(a));
        actor_free(g, slot);
        return;
    }
    if (a->vx == 0) {
        a->layer = 2;
    }
    if (a->x < a->aux1) {
        a->vx = (int16_t)(a->vx + 2);
    } else if (a->x > a->aux1) {
        a->vx = (int16_t)(a->vx - 2);
    }
    if (a->layer != 2) {
        a->x = (int16_t)(a->x + a->vx);
        a->y = (int16_t)(a->y + a->vy);
        return;
    }
    if ((a->x <= a->aux1 && a->vx <= 0) || (a->x >= a->aux1 && a->vx >= 0)) {
        a->vx = 0;
        a->x = a->aux1;
    } else {
        a->x = (int16_t)(a->x + a->vx);
    }
    if ((a->y <= a->aux2 && a->vy <= 0) || (a->y >= a->aux2 && a->vy >= 0)) {
        a->vy = 0;
        a->y = a->aux2;
    } else {
        a->y = (int16_t)(a->y + a->vy);
    }
}

static void projectile(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    if (a->count - 1 == a->frame) {
        a->frame = 0;
    } else {
        a->frame++;
    }
    fall(a);
    if (off_screen(g, a, 0)) {
        actor_free(g, slot);
    }
}

static void dying(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->count == 0) {
        actor_free(g, slot);
    } else {
        a->count--;
        a->frame++;
    }
}

static void falling(actor_t *a)
{
    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    fall(a);
}

static void bouncer(game_t *g, actor_t *a, actor_scratch_t *s)
{
    s->probe_x = a->x;

    if (a->state != 12 && a->state != 2 && a->count > 1) {
        if (a->count - 1 == a->frame) {
            a->aux1 = 0;
            a->frame--;
        } else if (a->frame == 0) {
            a->aux1 = 1;
            a->frame++;
        } else if (a->aux1 == 0) {
            a->frame--;
        } else {
            a->frame++;
        }
    }
    a->x = (int16_t)(a->x + a->vx);
    if (a->state != 11 && a->state != 12 && a->state != 2) {
        return;
    }
    if (a->vx > 0) {
        a->vx--;
    } else if (a->vx < 0) {
        a->vx++;
    }
    a->vy = (int16_t)(a->vy + 2);
    if (a->vy > 16) {
        a->vy = 16;
    }
    g->landed = false;
    a->y = (int16_t)(collision_fall_distance(g, TER_GROUND, a->vy, s->probe_x, a->y) + a->y);
    if (!g->landed) {
        return;
    }
    if (a->state == 11) {
        a->vy = (int16_t)(-(7 * a->vy) / 8);
    } else {
        a->vy = 0;
        a->vx = 0;
        if (a->state == 12) {
            a->frame = 1;
        }
        a->state = 0;
    }
}

static void update(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    switch (a->kind) {
    case KIND_FREE: /* freed just above, below the map */
    case KIND_STATIC:
        break;
    case KIND_WRAPPER:
        wrapper(a);
        break;
    case KIND_SPARK:
        spark(g, slot);
        break;
    case KIND_PATROLLER:
        patroller(g, a);
        break;
    case KIND_PLAYER_SHOT:
        player_shot(g, slot, s);
        break;
    case KIND_PROTECTOR:
        protector(g, a, s);
        break;
    case KIND_ONE_SHOT:
        one_shot(g, a);
        break;
    case KIND_TIMER:
        timer(g, a);
        break;
    case KIND_THROWN:
        thrown(g, slot);
        break;
    case KIND_PROJECTILE:
        projectile(g, slot);
        break;
    case KIND_DYING:
        dying(g, slot);
        break;
    case KIND_FALLING:
        falling(a);
        break;
    case KIND_BOUNCER:
        bouncer(g, a, s);
        break;
    default:
        if (!enemies_update(g, slot, s) && !bosses_update(g, slot, s)) {
            not_written("the actor kind", a->kind);
        }
        break;
    }
}

void actors_update(game_t *g)
{
    int top = g->actor_top; /* a Pascal for: what is spawned on the way waits for the next step */
    actor_scratch_t s = {0, 0, 0}; /* the original's are left from its last call: never read before set there */

    for (int slot = 1; slot <= top; slot++) {
        actor_t *a = &g->actors[slot];
        if (a->kind == KIND_FREE) {
            continue;
        }
        s.probe_x = sprite_box(g, a->sprite).w / 2 + a->x;
        if (g->level == 4 && a->y > g->map.height * 16 - 32 && (a->kind == KIND_TURRET || a->kind == KIND_WALKER)) {
            player_splash(g, s.probe_x);
            a->kind = KIND_FALLING;
            a->vx = 0;
            a->vy = 16;
            a->count = 1;
            a->state = 0;
        } else if (a->y > g->map.height * 16 + 64 && slot > 30) {
            actor_free(g, slot);
        }
        update(g, slot, &s);
    }
}

void actors_step_x(game_t *g, int slot, int step, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    terrain_t t = terrain_at(g, s->probe_x + step, a->y - 8);

    if ((t.kind & TER_WALL) != 0 && 15 - (a->y - 8) % 16 < t.height) {
        return;
    }
    a->x = (int16_t)(a->x + step);
    s->probe_x += step;
}

void actors_move_and_fall(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    if (a->vx != 0 && terrain_can_step(g, s->probe_x, s->probe_x + a->vx, a->y)) {
        a->x = (int16_t)(a->x + a->vx);
        s->probe_x += a->vx;
    }
    a->vy = (int16_t)(a->vy + 2);
    if (a->vy > 16) {
        a->vy = 16;
    }
    g->landed = false;
    a->y = (int16_t)(collision_fall_distance(g, TER_GROUND, a->vy, s->probe_x, a->y) + a->y);
}

void actors_roller_step(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    if (a->state != 2) {
        actors_step_x(g, slot, a->vx, s);
        if (collision_snap_to_ground(g, s->probe_x, &a->y, 0)) {
            a->state = 2;
            a->vy = 0;
        }
        return;
    }
    actors_move_and_fall(g, slot, s);
    if (!g->landed) {
        return;
    }
    a->state = 1;
    int16_t yl = a->y;
    int16_t yr = a->y;
    s->yl = collision_snap_to_ground(g, s->probe_x - 8, &yl, 0) ? INT16_MAX : yl;
    s->yr = collision_snap_to_ground(g, s->probe_x + 8, &yr, 0) ? INT16_MAX : yr;
    if (s->yr > s->yl) {
        a->vx = 8;
    } else if (s->yr < s->yl) {
        a->vx = -8;
    }
}
