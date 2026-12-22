/* bosses.c: the rollers, crawlers, breakable walls and the levels' big enemies, of act_UpdateAll's "case Kind of". */
#include "skate/game/bosses.h"

#include <stdlib.h>

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/debris.h"
#include "skate/game/level_data.h"

/* SpawnActor's arguments in its order. Sets g->last_slot. */
static bool spawn(game_t *g,
                  int sprite,
                  int x,
                  int y,
                  int vx,
                  int vy,
                  uint8_t kind,
                  uint8_t state,
                  uint8_t layer,
                  uint8_t vuln,
                  uint8_t contact)
{
    const actor_model_t m = actor_model(sprite, x, y, vx, vy, kind, state, layer, vuln, contact);

    return actor_spawn(g, &m);
}

/* Turns its frames 0x83 to 0x86 the way it rolls. */
static void roller(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    if (a->vx < 0) {
        if (a->sprite == 0x86) {
            a->sprite = 0x83;
        } else {
            a->sprite++;
        }
    } else if (a->vx > 0) {
        if (a->sprite == 0x83) {
            a->sprite = 0x86;
        } else {
            a->sprite--;
        }
    }

    actors_roller_step(g, slot, s);
}

/* Eats its way left along a row of tile 0x3F, leaving 0x40 behind; stops where the row ends. */
static void crawler(game_t *g, actor_t *a, actor_scratch_t *s)
{
    if (a->x % 16 == 4) {
        s->probe_x = a->y / 16 + a->x / 16 * g->map.height;
        if (g->map.cells[s->probe_x] != 0x3F) {
            a->kind = KIND_STATIC;
            a->contact = 0;
            a->layer = 0;
        }

        g->map.cells[s->probe_x + g->map.height] = 0x40;
    }

    if (g->page == 0) {
        a->x--;
    }

    a->frame = (int16_t)(1 - a->frame);
}

/* Once hit, breaks into four pieces. */
static void breakable(game_t *g, int slot)
{
    const actor_t *a = &g->actors[slot];

    if (a->state == 0) {
        return;
    }

    g->event = SND_WALL;
    g->object_flags[13] = false;
    if (spawn(g, 0x90, a->x, a->y, 2, -8, KIND_PROJECTILE, 2, 2, 0, 0)) {
        g->actors[g->last_slot].count = 1;
    }

    if (spawn(g, 0x91, a->x, a->y, -8, -4, KIND_PROJECTILE, 2, 2, 0, 0)) {
        g->actors[g->last_slot].count = 1;
    }

    if (spawn(g, 0x92, a->x, a->y, 8, -6, KIND_PROJECTILE, 2, 2, 0, 0)) {
        g->actors[g->last_slot].count = 1;
    }

    if (spawn(g, 0x93, a->x, a->y, -2, -2, KIND_PROJECTILE, 2, 2, 0, 0)) {
        g->actors[g->last_slot].count = 1;
    }

    actor_free(g, slot);
}

/* Level 2's: waits (state 6) for the player in its arena, then jumps at the player between x 328 and 656. */
static void arena_jumper(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->hp <= 0) {
        /* freed first: the debris and the key may take its slot, and then x and y are theirs */
        actor_free(g, slot);
        spawn_debris(g, slot, g->level);
        g->object_flags[10] = false;
        if (spawn(g, ITEM_KEY_L2, a->x, a->y, 0, -8, KIND_BOUNCER, 2, 2, 0, CT_ITEM)) {
            actor_t *key = &g->actors[g->last_slot];

            key->count = 1;
            key->aux2 = key->y;
        }
    } else if (a->state == 6) {
        if (g->player.x > 328 && g->player.y == 207) {
            a->state = 0;
            a->vulnerability = 2;
        }

        a->direction = -1;
    } else if (a->state == 0) {
        if (g->player.x > a->x) {
            a->direction = 1;
        } else {
            a->direction = -1;
        }

        if (random_below(&g->random_seed, 4) == 0) {
            a->state = 2;
            a->vy = -20;
            a->vx = (int16_t)((g->player.x - a->x) / 16);
            a->frame = 1;
        }
    } else {
        a->y = (int16_t)(a->y + a->vy);
        a->vy = (int16_t)(a->vy + 2);
        if (a->x + a->vx > 328 && a->x + a->vx < 656) {
            a->x = (int16_t)(a->x + a->vx);
        }

        if (a->y > 207) {
            a->y = 207;
            a->frame = 0;
            a->state = 0;
        }
    }
}

/* The charger's state 6: once the player is past x 2336, sets the crawler in the next slot going, and wakes when it
 * has stopped. */
static void charger_wait(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    actor_t *next = &g->actors[slot + 1];

    a->direction = -1;
    if (g->player.x <= 2336) {
        return;
    }

    if (next->contact == 0) {
        a->state = 0;
        a->vulnerability = 2;
    } else if (next->layer == 0) {
        next->kind = KIND_CRAWLER;
        next->layer = 2;
    }
}

/* Waits (state 6) behind the crawler in the next slot, then charges between x 2240 and 2554: winds up
 * (state 7), runs (state 1) and winds down (state 8). */
static void charger(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->hp <= 0) {
        g->object_flags[25] = false;
        actor_free(g, slot);
        spawn_debris(g, slot, DROP_CHARGER);
    } else if (a->state == 6) {
        charger_wait(g, slot);
    } else if (a->state == 0) {
        if (g->player.x > a->x) {
            a->direction = 1;
        } else {
            a->direction = -1;
        }

        if (random_below(&g->random_seed, 20) == 0) {
            a->state = 7;
        }
    } else if (a->state == 7) {
        a->frame++;
        if (a->frame == 3) {
            a->state = 1;
            a->count = 15;
        }
    } else if (a->state == 1) {
        if ((a->x < 2554 || a->direction < 0) && (a->x > 2240 || a->direction > 0)) {
            a->x = (int16_t)(a->direction * 8 + a->x);
        }

        a->frame = (int16_t)(7 - a->frame);
        a->count--;
        if (a->count == 0) {
            a->frame = 3;
            a->state = 8;
        }
    } else if (a->state == 8) {
        a->frame--;
        if (a->frame == 0) {
            a->state = 0;
        }
    }
}

/* The sparks of level 7's cycler, at up to 8 pixels from it. */
static void cycler_spark(game_t *g, const actor_t *a)
{
    const int16_t rx = (int16_t)random_below(&g->random_seed, 16);
    const int16_t ry = (int16_t)random_below(&g->random_seed, 16);

    if (spawn(g, 0x83, rx + a->x - 8, ry + a->y - 8, 0, 0, KIND_SPARK, 0, 2, 0, 0)) {
        g->actors[g->last_slot].count = 3;
    }
}

/* Where level 7's cycler goes for the player at (x, y): a waypoint from 1 to 7. */
static int cycler_waypoint(int x, int y)
{
    if (y < 112) {
        return 1;
    }

    if (y < 192) {
        return x < 304 ? 2 : 3;
    }

    if (y < 272) {
        return 4;
    }

    if (y < 352) {
        return x < 304 ? 5 : 6;
    }

    return 7;
}

/* Level 7's: cycles colour 0xF2, throws sparks, and moves to the waypoint (aux1, aux2) of the player's part of the
 * screen (state 2), then circles it (state 1). */
static void cycler(game_t *g, actor_t *a, actor_scratch_t *s)
{
    colors_set(&g->colors, 0xF2, (uint8_t)g->cycle_rgb[1], (uint8_t)g->cycle_rgb[2], (uint8_t)g->cycle_rgb[3]);
    g->cycle_rgb[g->cycle_channel] = (int16_t)(g->cycle_rgb[g->cycle_channel] - 3);
    s->probe_x = g->cycle_channel % 3 + 1;
    g->cycle_rgb[s->probe_x] = (int16_t)(g->cycle_rgb[s->probe_x] + 3);
    if (g->cycle_rgb[g->cycle_channel] == 0) {
        g->cycle_channel = (int16_t)s->probe_x;
    }

    if (g->detail > 0) {
        cycler_spark(g, a);
        if (g->detail == 2) {
            cycler_spark(g, a);
        }
    }

    if (a->state == 2) {
        if (a->x < a->aux1 - 10) {
            a->x = (int16_t)(a->x + 10);
        } else if (a->x > a->aux1 + 10) {
            a->x = (int16_t)(a->x - 10);
        } else {
            a->x = a->aux1;
        }

        if (a->y < a->aux2 - 8) {
            a->y = (int16_t)(a->y + 8);
        } else if (a->y > a->aux2 + 8) {
            a->y = (int16_t)(a->y - 8);
        } else {
            a->y = a->aux2;
        }

        if (a->x == a->aux1 && a->y == a->aux2) {
            a->state = 1;
        }
    } else if (a->state == 1) {
        a->x = (int16_t)((a->y - a->aux2) / 2 + a->x);
        a->y = (int16_t)(a->y - (a->x - a->aux1) / 2); /* with the new x */
        if (abs(a->y - a->aux2) < 4 && a->x >= a->aux1 && a->x <= a->aux1 + 80) {
            a->x = (int16_t)(a->x + 5);
        }

        s->probe_x = cycler_waypoint(g->player.x, g->player.y);
        if (a->value != s->probe_x) {
            a->aux1 = level_l7_waypoints[s->probe_x].x;
            a->aux2 = level_l7_waypoints[s->probe_x].y;
            a->state = 2;
            a->value = (uint8_t)s->probe_x;
        }
    }
}

/* Flies about inside x 112 to 464 and y 67 to 440, its speed drifting at random. Shot down, the game is
 * won. */
static void final_flyer(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (a->hp == 0) {
        g->result = RES_WON;
        actor_free(g, slot);
        return;
    }

    if (random_below(&g->random_seed, 50) == 0) {
        g->event = SND_FLYER;
    }

    a->frame = (int16_t)(1 - a->frame);
    if (a->x < 112) {
        a->vx = (int16_t)abs(a->vx);
    }

    if (a->y < 67) {
        a->vy = (int16_t)abs(a->vy);
    }

    if (a->x > 464) {
        a->vx = (int16_t)-abs(a->vx);
    }

    if (a->y > 440) {
        a->vy = (int16_t)-abs(a->vy);
    }

    a->x = (int16_t)(a->x + a->vx);
    a->y = (int16_t)(a->y + a->vy);
    if (a->vx > 0) {
        a->direction = 1;
    } else if (a->vx < 0) {
        a->direction = -1;
    }

    const int16_t rx = (int16_t)random_below(&g->random_seed, 3);
    a->vx = (int16_t)(rx + a->vx - 1);
    const int16_t ry = (int16_t)random_below(&g->random_seed, 3);
    a->vy = (int16_t)(ry + a->vy - 1);
    if (a->vx > 16) {
        a->vx = 16;
    } else if (a->vx < -16) {
        a->vx = -16;
    }

    if (a->vy > 16) {
        a->vy = 16;
    } else if (a->vy < -16) {
        a->vy = -16;
    }
}

/* The boss's state 4, shot down: sinks with its part in slot 32 until below slot 31, then all three go. */
static void boss_sink(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    actor_t *part = &g->actors[32];

    if (a->y > g->actors[31].y) {
        actor_free(g, 31);
        actor_free(g, 32);
        actor_free(g, 33);
        level_place_boss_block_l4(g);
        spawn_debris(g, slot, DROP_BOSS);
        return;
    }

    a->y = (int16_t)(a->y + 2);
    part->frame = (int16_t)(13 - part->frame);
    part->y = a->y;
}

/* The boss's state 2, on page 0: shows its part in slot 32 for one such frame after a shot, else fires one in five. */
static void boss_fire(game_t *g, const actor_t *a)
{
    actor_t *part = &g->actors[32];

    if (part->layer != 0) {
        part->layer = 0;
        return;
    }

    if (random_below(&g->random_seed, 5) != 0) {
        return;
    }

    if (spawn(g, 0x93, a->x + 17, a->y + 40, 0, 0, KIND_BOSS, 9, 3, 2, CT_HURT_ONCE)) {
        part->layer = 2;
        g->actors[g->last_slot].frame = 1;
        g->actors[g->last_slot].hp = 2;
        g->event = SND_BOSS_SHOT;
    }
}

/* A boss in state 9 is the boss's shot: it goes left while the player is to its left, until it is off the screen
 * or hit. */
static void boss_shot(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    if (g->player.x < a->x) {
        a->x = (int16_t)(a->x - 8);
    }

    if (a->x < g->scr_x * 8 - 32 || a->hp <= 0) {
        actor_free(g, slot);
        return;
    }

    if (a->frame == 0) {
        if (g->player.x < a->x) {
            a->y = (int16_t)(a->y - 8);
        } else {
            a->y = (int16_t)(a->y + 16);
        }
    }

    if (a->frame == 3) {
        a->frame = 0;
    } else if (a->frame > 0) {
        a->frame++;
    }
}

/* Level 4's boss, with slots 31 to 33 its parts, and its shots, which are bosses in state 9. */
static void boss(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    actor_t *part = &g->actors[32];

    if (a->state == 6) {
        if (a->x - 132 <= g->player.x) {
            a->state = 7;
            a->layer = 2;
            a->count = 30;
            a->frame = 2;
        }
    } else if (a->state == 7) {
        a->frame = (int16_t)(5 - a->frame);
        a->count--;
        if (a->count == 0) {
            g->actors[33].state = 5;
            g->actors[33].layer = 2;
            g->actors[33].aux2 = a->y;
            a->state = 8;
            a->frame = 4;
        }
    } else if (a->state == 8) {
        a->frame = (int16_t)(9 - a->frame);
    } else if (a->state == 5) {
        if (a->aux2 - 96 < a->y) {
            a->y = (int16_t)(a->y - 4);
        } else {
            a->state = 2;
            a->vulnerability = 2;
            part->y = a->y;
            part->frame = 1;
        }
    } else if (a->state == 4) {
        boss_sink(g, slot);
    } else if (a->state == 2 && a->hp <= 0) {
        a->state = 4;
        part->frame = 6;
        part->layer = 2;
        g->object_flags[19] = false;
    } else if (a->state == 2 && g->page == 0) {
        boss_fire(g, a);
    } else if (a->state == 9) {
        boss_shot(g, slot);
    }
}

bool bosses_update(game_t *g, int slot, actor_scratch_t *s)
{
    actor_t *a = &g->actors[slot];

    switch (a->kind) {
    case KIND_ROLLER:
        roller(g, slot, s);
        return true;
    case KIND_CRAWLER:
        crawler(g, a, s);
        return true;
    case KIND_BREAKABLE:
        breakable(g, slot);
        return true;
    case KIND_ARENA_JUMPER:
        arena_jumper(g, slot);
        return true;
    case KIND_CHARGER:
        charger(g, slot);
        return true;
    case KIND_CYCLER:
        cycler(g, a, s);
        return true;
    case KIND_FINAL_FLYER:
        final_flyer(g, slot);
        return true;
    case KIND_BOSS:
        boss(g, slot);
        return true;
    default:
        return false;
    }
}
