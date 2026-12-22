/* debris.c: what a killed actor leaves. */
#include "skate/game/debris.h"

#include "common/random.h"
#include "skate/game/actor.h"

/* A points bonus bouncing out of the actor. */
static void
spawn_points(game_t *g, int sprite, int x, int y, int vx, int vy, uint8_t state, uint8_t count, uint8_t value)
{
    const actor_model_t m = actor_model(sprite, x, y, vx, vy, KIND_BOUNCER, state, 2, 0, CT_POINTS);

    if (actor_spawn(g, &m)) {
        g->actors[g->last_slot].count = count;
        g->actors[g->last_slot].value = value;
    }
}

/* What a killed actor leaves: only one whose hit points are exactly 0. eng_SpawnDebrisBurst, SKATE 1c62:0628 */
void spawn_debris(game_t *g, int slot, int drop)
{
    const actor_t *a = &g->actors[slot];

    if (a->hp != 0) {
        return;
    }
    switch (drop) {
    case 1:
        spawn_points(g, 0x70, a->x, a->y, 0, -10, 11, 3, 10);
        break;
    case 2:
        for (int i = -3; i <= 3; i++) {
            spawn_points(g, 0x70, a->x, a->y, i * 4, -10, 11, 3, 10);
        }
        break;
    case 3:
    case 4:
        spawn_points(g, 0x73, a->x, a->y, 0, -10, 12, 1, 50);
        break;
    case DROP_BOSS:
        for (int i = -1; i <= 1; i++) {
            spawn_points(g, 0x73, a->x + 28, a->y - 16, i * 2, -4, 12, 1, 50);
        }
        break;
    case 5:
    case 6:
        spawn_points(g, random_below(&g->random_seed, 2) + 0x75, a->x, a->y, 0, -10, 2, 1, 100);
        break;
    case DROP_CHARGER:
        for (int i = -3; i <= 3; i++) {
            spawn_points(g, random_below(&g->random_seed, 2) + 0x75, a->x, a->y, i * 4, -10, 2, 1, 100);
        }
        break;
    default:
        break;
    }
}
