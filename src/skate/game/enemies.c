/* enemies.c: the enemies of act_UpdateAll, SKATE 1000:2af5, from KIND_TURRET on: each branch of its case is one static
 * function, named after the kind. */
#include "skate/game/enemies.h"

#include <stdlib.h>

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/debris.h"
#include "skate/game/terrain.h"

/* A projectile from the enemy that lasts one frame of contact. */
static void spawn_projectile(game_t *g, int sprite, int x, int y, int vx, int vy, uint8_t state)
{
    const actor_model_t m = actor_model(sprite, x, y, vx, vy, KIND_PROJECTILE, state, 3, 0, CT_HURT_ONCE);

    if (actor_spawn(g, &m)) {
        g->actors[g->last_slot].count = 1;
    }
}

static void turret(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->hp <= 0) {
        a->frame = 6;
        a->kind = KIND_WALKER;
        a->state = 4;
        a->vulnerability = 0;
        a->vx = 8;
        a->vy = 0;
        spawn_debris(g, slot, g->level);
    } else if (a->frame == 4) {
        a->count--;
        if (a->count == 0) {
            a->frame = 0;
        }
    } else if (a->frame == 3) {
        a->count = (uint8_t)(random_below(&g->random_seed, 5) + 5);
        a->frame = 4;

        const actor_model_t m = actor_model(0x9C, a->x - 2, a->y + 22, -16, 0, KIND_PROJECTILE, 0, 3, 0, CT_HURT_ONCE);

        if (actor_spawn(g, &m)) {
            g->actors[g->last_slot].direction = -1;
            g->actors[g->last_slot].count = 1;
        }
    } else {
        a->frame++;
    }
}

/* Drops a shot when the player passes below. Uses probe_x and yl as the shot's place. */
static void ambusher(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->frame = 0;
        a->kind = KIND_PROJECTILE;
        a->state = 2;
        a->vy = 0;
        a->vx = 0;
        a->vulnerability = 0;
        a->count = 1;
        spawn_debris(g, slot, g->level);
        return;
    }
    if (a->frame != 0) {
        if (a->direction == -1) {
            a->x = (int16_t)(a->x + 19);
            a->direction = 0;
        }
        a->frame = 0;
        return;
    }
    s->probe_x = 0;
    if (a->y + 40 < p->y && a->y + 160 > p->y && random_below(&g->random_seed, 3) == 0 && a->x - 150 <= p->x) {
        if (a->x - 30 > p->x) {
            a->frame = 2;
            a->direction = -1;
            a->x = (int16_t)(a->x - 19);
            s->probe_x = a->x + 4;
            s->yl = a->y + 16;
            a->vx = -8;
            a->vy = 8;
        } else if (a->x + 30 > p->x) {
            a->frame = 1;
            s->probe_x = a->x;
            s->yl = a->y + 18;
            a->vx = 0;
            a->vy = 10;
        } else if (a->x + 170 > p->x) {
            a->frame = 2;
            s->probe_x = a->x + 16;
            s->yl = a->y + 16;
            a->vx = 8;
            a->vy = 8;
        }
    }
    if (s->probe_x > 0) {
        spawn_projectile(g, 0x8B, s->probe_x, s->yl, a->vx, a->vy, 0);
    }
}

static void turret_up(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->hp <= 0) {
        a->frame = 0;
        a->kind = KIND_WALKER;
        a->state = 4;
        a->vulnerability = 0;
        a->vx = 8;
        a->vy = -8;
        spawn_debris(g, slot, g->level);
    } else if (a->frame == 1 && random_below(&g->random_seed, 10) == 0) {
        a->frame = 2;
    } else if (a->frame == 2) {
        a->frame = 3;
        spawn_projectile(g, 0x81, a->x + 5, a->y - 1, -8, -8, 2);
    } else if (a->frame == 3) {
        a->frame = 0;
    } else if (random_below(&g->random_seed, 2) == 0) {
        a->frame = (int16_t)(1 - a->frame);
    }
}

static void homer_2(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->kind = KIND_DYING;
        a->frame = 1;
        a->vulnerability = 0;
        spawn_debris(g, slot, g->level);
        return;
    }
    a->frame++;
    if (a->frame == a->count) {
        a->frame = 0;
    }

    if (a->x < p->x) {
        a->x = (int16_t)(a->x + 6);
        a->direction = 1;
    } else if (a->x > p->x + 8) {
        a->x = (int16_t)(a->x - 6);
        a->direction = -1;
    }

    if (a->y < p->y - 50) {
        a->y = (int16_t)(a->y + 2);
    } else if (a->y > p->y) {
        a->y = (int16_t)(a->y - 2);
    }
}

/* Follows the player from above, flapping, and drops a bomb when over him. */
static void bomber_fly(const game_t *g, actor_t *a)
{
    const player_t *p = &g->player;

    if (a->frame == 0) {
        a->frame = 1;
    } else {
        a->frame = 0;
    }

    if (a->direction == -1) {
        if (a->x + 29 < p->x) {
            a->direction = 1;
        } else if (a->x + 8 < p->x) {
            a->x = (int16_t)(a->x + 8);
        } else if (a->x > p->x + 20) {
            a->x = (int16_t)(a->x - 8);
        } else {
            a->frame = 2;
        }
    } else {
        if (p->x + 24 < a->x + 8) {
            a->direction = -1;
        } else if (p->x + 24 < a->x + 29) {
            a->x = (int16_t)(a->x - 8);
        } else if (a->x + 36 < p->x) {
            a->x = (int16_t)(a->x + 8);
        } else {
            a->frame = 2;
        }
    }

    if (a->y < p->y - 120) {
        a->y = (int16_t)(a->y + 8);
    } else if (a->y > p->y - 90) {
        a->y = (int16_t)(a->y - 8);
    }
}

/* Uses probe_x as the bomb's x. */
static void bomber(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    if (a->hp <= 0) {
        a->vulnerability = 0;
        if (a->frame == 8) {
            actor_free(g, slot);
        } else if (a->frame >= 6) {
            a->frame++;
        } else {
            a->frame = 6;
        }

        if (a->frame == 6) {
            spawn_debris(g, slot, g->level);
        }
    } else if (a->frame == 3) {
        a->frame = 4;
    } else if (a->frame == 4) {
        if (random_below(&g->random_seed, 5) == 0) {
            a->frame = 0;
        }
    } else if (a->frame == 2) {
        a->frame = 3;
        if (a->direction == -1) {
            s->probe_x = a->x + 1;
        } else {
            s->probe_x = a->x + 29;
        }
        spawn_projectile(g, 0x84, s->probe_x, a->y + 8, 0, 16, 2);
    } else {
        bomber_fly(g, a);
    }
}

static void diver(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->kind = KIND_WALKER;
        a->state = 4;
        a->vx = (int16_t)(random_below(&g->random_seed, 16) - 8);
        a->vy = -4;
        a->frame = 4;
        spawn_debris(g, slot, g->level);
    } else if (a->state == 2) {
        if (a->frame > 1) {
            a->frame = 0;
        } else {
            a->frame++;
        }

        if (a->x + 16 < p->x) {
            a->direction = 1;
        } else if (a->x > p->x + 16) {
            a->direction = -1;
        } else {
            a->direction = 0;
        }
        a->x = (int16_t)(a->direction * 8 + a->x);

        if (a->y < p->y - 120) {
            a->y = (int16_t)(a->y + 8);
        } else if (a->y > p->y - 110) {
            a->y = (int16_t)(a->y - 8);
        } else if (a->direction == 0) {
            a->state = 7;
        }
    } else if (a->state == 7) {
        a->frame = 3;
        if (a->y > p->y) {
            a->state = 2;
        } else {
            a->y = (int16_t)(a->y + 10);
        }
    }
}

/* The flight of a dead enemy, which every killed kind but a few turns into. */
static void walker_flying_dead(const game_t *g, actor_t *a)
{
    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    a->vy = (int16_t)(a->vy + 2);
    if (g->frame_count % 2 == 0 && a->vx != 0) {
        a->vx = (int16_t)(a->direction + a->vx);
    }

    if (a->vy > 16) {
        a->vy = 16;
    }
}

static void walker(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->state == 4) {
        walker_flying_dead(g, a);
        return;
    }
    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->frame = 2;
        a->vx = (int16_t)(-a->direction * 8);
        a->vy = -4;
        a->state = 4;
        spawn_debris(g, slot, g->level);
        return;
    }
    if (a->state == 2) {
        actors_move_and_fall(g, slot, s);
        if (g->landed) {
            a->state = 1;
        }
        return;
    }
    a->frame = (int16_t)(1 - a->frame);
    if (a->x > p->x + 16) {
        a->direction = -1;
    } else if (a->x + 16 < p->x || a->direction == 0) {
        a->direction = 1;
    }
    a->vx = (int16_t)(a->direction * a->aux1);
    actors_step_x(g, slot, a->vx, s);
    if (collision_snap_to_ground(g, s->probe_x, &a->y, 0)) {
        a->state = 2;
        a->vy = 0;
    }
}

/* Turns toward the player and steps 4 pixels: the jumper's and the lunger's first move. */
static void face_and_step(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->x > p->x + 16) {
        a->direction = -1;
    } else if (a->x + 16 < p->x) {
        a->direction = 1;
    }
    a->vx = (int16_t)(a->direction * 4);
    actors_step_x(g, slot, a->vx, s);
}

/* In the air (state 2) in the given frame, until it lands. */
static void leap(game_t *g, int slot, int16_t frame, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    a->frame = frame;
    actors_move_and_fall(g, slot, s);
    if (g->landed) {
        a->state = 1;
        a->frame = 0;
    }
}

static void jumper(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->kind = KIND_WALKER;
        a->state = 4;
        a->frame = 3;
        a->vx = (int16_t)(-a->direction * 8);
        a->vy = -4;
        spawn_debris(g, slot, g->level);
        return;
    }
    face_and_step(g, slot, s);
    if (a->state == 2) {
        leap(g, slot, 2, s);
        return;
    }
    a->frame = (int16_t)(1 - a->frame);
    if (collision_snap_to_ground(g, s->probe_x, &a->y, 0)) {
        a->state = 2;
        a->vy = 0;
    } else if (p->y < a->y || (p->y == a->y && abs(p->x - a->x) < 64)) {
        a->state = 2;
        a->vy = -16;
    }
}

static void lunger(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->kind = KIND_DYING;
        a->count = 3;
        a->frame = 5;
        spawn_debris(g, slot, g->level);
        return;
    }
    face_and_step(g, slot, s);
    if (a->state == 2) {
        leap(g, slot, 4, s);
    } else if (a->frame == 2) {
        a->frame = 3;
        if (a->direction == -1) {
            a->x = (int16_t)(a->x - 25);
        }
    } else if (a->frame == 3) {
        a->frame = 0;
        if (a->direction == -1) {
            a->x = (int16_t)(a->x + 25);
        }
    } else {
        a->frame = (int16_t)(1 - a->frame);
        if (collision_snap_to_ground(g, s->probe_x, &a->y, 0)) {
            a->state = 2;
            a->vy = 0;
        } else if (p->y < a->y) {
            a->state = 2;
            a->vy = -16;
        } else if (abs(p->x - a->x) < 48 && abs(p->y - a->y) < 32) {
            a->frame = 2;
        }
    }
}

static void roller_2(game_t *g, int slot, actor_scratch_t *s)
{
    const actor_t *a = &g->actors[slot];

    actors_roller_step(g, slot, s);
    if (a->x >= 1430 && g->object_flags[13]) {
        g->actors[32].state = 2;
    } else if (a->x + 16 >= g->map.width * 16) {
        actor_free(g, slot);
    }
}

/* The stamper leaves tile A2h in row 18 of the column it is on. */
static void stamp(game_t *g, int x)
{
    g->map.cells[x / 16 * g->map.height + 18] = 0xA2;
}

/* Uses probe_x as the x of its leading edge. */
static void stamper(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->count = 4;
        a->kind = KIND_DYING;
        a->frame = 2;
        if (a->x + 15 > 0 && (a->x + 15) / 16 < g->map.width) {
            stamp(g, a->x + 15);
        }
        spawn_debris(g, slot, g->level);
        return;
    }
    if (a->x + 16 < p->x) {
        a->direction = 1;
    } else if (a->x > p->x + 16) {
        a->direction = -1;
    }
    a->x = (int16_t)(a->direction * 4 + a->x);
    a->frame = (int16_t)(1 - a->frame);
    s->probe_x = a->x;
    if (a->direction < 0) {
        s->probe_x += 16;
    }

    if (s->probe_x % 16 == 0 && s->probe_x > 0 && s->probe_x / 16 < g->map.width) {
        stamp(g, s->probe_x);
    }
}

static void homer(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    const player_t *p = &g->player;

    if (a->hp <= 0) {
        a->vulnerability = 0;
        a->kind = KIND_DYING;
        a->frame = 1;
        a->count = 2;
        spawn_debris(g, slot, g->level);
        return;
    }
    if (a->x < p->x && a->vx < a->aux1) {
        a->vx++;
    } else if (a->x > p->x + 16 && a->vx > -a->aux1) {
        a->vx--;
    }

    if (a->y < p->y - 60 && a->vy < a->aux2) {
        a->vy++;
    } else if (a->y > p->y && a->vy > -a->aux2) {
        a->vy--;
    }
    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    if (a->x < p->x + 8) {
        a->direction = 1;
    } else {
        a->direction = -1;
    }
}

bool enemies_update(game_t *g, int slot, actor_scratch_t *s)
{
    switch (g->actors[slot].kind) {
    case KIND_TURRET:
        turret(g, slot);
        return true;
    case KIND_AMBUSHER:
        ambusher(g, slot, s);
        return true;
    case KIND_TURRET_UP:
        turret_up(g, slot);
        return true;
    case KIND_HOMER_2:
        homer_2(g, slot);
        return true;
    case KIND_BOMBER:
        bomber(g, slot, s);
        return true;
    case KIND_DIVER:
        diver(g, slot);
        return true;
    case KIND_WALKER:
        walker(g, slot, s);
        return true;
    case KIND_JUMPER:
        jumper(g, slot, s);
        return true;
    case KIND_LUNGER:
        lunger(g, slot, s);
        return true;
    case KIND_ROLLER_2:
        roller_2(g, slot, s);
        return true;
    case KIND_STAMPER:
        stamper(g, slot, s);
        return true;
    case KIND_HOMER:
        homer(g, slot);
        return true;
    default:
        return false;
    }
}
