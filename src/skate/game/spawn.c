#include "skate/game/spawn.h"

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/terrain.h"

/* A place just off the left or the right of the screen, or along its top. The original also sets a Facing from
 * where the place is against the skater, and never reads it: left out. act_PickSpawnPoint, SKATE 1000:5305 */
static void pick_spawn_point(game_t *g, int *x, int *y)
{
    const uint8_t side = (uint8_t)random_below(&g->random_seed, 3); /* never 3, so nothing appears from below */

    if (side == 0) {
        *x = g->scr_x * 8 - 32;
    } else if (side == 2) {
        *x = g->scr_x * 8 + 320 + 32;
    } else {
        *x = g->scr_x * 8 + random_below(&g->random_seed, 320);
    }

    if (side == 1) {
        *y = g->scr_y - 32;
    } else if (side == 3) {
        *y = g->scr_y + 192 + 32;
    } else {
        *y = g->scr_y + random_below(&g->random_seed, 192);
    }
}

static void init(game_t *g, int slot, int sprite, int x, int y, uint8_t kind, uint8_t layer, uint8_t contact)
{
    const actor_model_t m = actor_model(sprite, x, y, 0, 0, kind, 2, layer, 2, contact);
    actor_init(g, slot, &m);
}

static void init_stamper(game_t *g, int slot, int x, int y)
{
    const actor_model_t m = actor_model(0x94, x, y, 0, 0, KIND_STAMPER, 0, 3, 2, CT_HURT_ONCE);
    actor_init(g, slot, &m);
}

static void level_1(game_t *g, int slot, int r, int x, int y)
{
    actor_t *a = &g->actors[slot];

    if (r < 12) {
        init(g, slot, 0x8C, x, y, KIND_HOMER, 3, CT_HURT_ONCE);
        a->hp = 1;
        a->aux1 = 6;
        a->aux2 = 6;
    } else if (r < 25) {
        init(g, slot, 0x90, x, y, KIND_HOMER, 3, CT_HURT_ONCE);
        a->hp = 2;
        a->aux1 = 8;
        a->aux2 = 8;
    } else if (r < 30) {
        const actor_model_t m = actor_model(0x83, x, y, 8, 0, KIND_ROLLER, 2, 3, 1, CT_HURT);
        actor_init(g, slot, &m);
    } else if (r < 55) {
        x = g->scr_x * 8 - 40 + random_below(&g->random_seed, 2) * 400;
        x = x - x % 4;
        y = 295;
        init_stamper(g, slot, x, y);
        a->hp = 2;
    }
}

static void level_3(game_t *g, int slot, int r, int x, int y)
{
    actor_t *a = &g->actors[slot];

    if (r < 30) {
        init(g, slot, 0x7F, x, y, KIND_BOMBER, 2, CT_HURT_ONCE);
        a->hp = 4;
    } else if (r < 45) {
        init(g, slot, 0x8C, x, y, KIND_WALKER, 2, CT_HURT_ONCE);
        a->hp = 6;
        a->aux1 = 4;
    } else if (r < 60) {
        init(g, slot, 0x94, x, y, KIND_WALKER, 2, CT_HURT_ONCE);
        a->aux1 = 4;
        a->hp = 6;
    }
}

static void level_4(game_t *g, int slot, int r, int x, int y)
{
    actor_t *a = &g->actors[slot];

    if (r < 25) {
        init(g, slot, 0x84, x, y, KIND_WALKER, 2, CT_HURT_ONCE);
        a->hp = 6;
        a->aux1 = 4;
    } else if (r < 70) {
        init(g, slot, 0x9E, x, y, KIND_DIVER, 2, CT_HURT_ONCE);
        a->hp = 12;
    }
}

static void level_5(game_t *g, int slot, int r, int x, int y)
{
    actor_t *a = &g->actors[slot];

    if (r < 25) {
        init(g, slot, 0x84, x, y, KIND_WALKER, 2, CT_HURT_ONCE);
        a->aux1 = 4;
        a->hp = 9;
    } else if (r < 50) {
        init(g, slot, 0x88, x, y, KIND_HOMER_2, 2, CT_HURT_ONCE);
        a->hp = 12;
        a->count = 2;
    } else if (r < 75) {
        init(g, slot, 0x92, x, y, KIND_JUMPER, 2, CT_HURT_ONCE);
        a->hp = 12;
    }
}

static void level_6(game_t *g, int slot, int r, int x, int y)
{
    actor_t *a = &g->actors[slot];

    if (r < 25) {
        init(g, slot, 0x7D, x, y, KIND_LUNGER, 2, CT_HURT_ONCE);
        a->hp = 24;
    } else if (r < 50) {
        init(g, slot, 0x86, x, y, KIND_HOMER_2, 2, CT_HURT_ONCE);
        a->hp = 12;
        a->count = 3;
    } else if (r < 75) {
        init(g, slot, 0x9D, x, y, KIND_HOMER, 3, CT_HURT_ONCE);
        a->hp = 24;
        a->aux1 = 6;
        a->aux2 = 6;
    } else if (r < 100) {
        init(g, slot, 0xA1, x, y, KIND_HOMER, 3, CT_HURT_ONCE);
        a->hp = 24;
        a->aux1 = 8;
        a->aux2 = 8;
    }
}

/* act_SpawnRandomEnemy, SKATE 1000:53e0 */
void spawn_random_enemy(game_t *g)
{
    /* The traced build of the original leaves at once when its Quiet flag is set; the caller has drawn its random
     * number already. */
    if (g->quiet) {
        return;
    }

    const int r = random_below(&g->random_seed, 100);
    const int slot = actor_find_free(g, 31, ACTOR_SLOTS);
    int x = 0;
    int y = 0;

    if (slot < 0) {
        return;
    }

    pick_spawn_point(g, &x, &y);

    if (!collision_column_is_free(g, x, y - 8, y, y)) {
        return;
    }

    if (y + 64 >= g->map.height * 16) {
        return;
    }

    switch (g->level) {
    case 1:
        level_1(g, slot, r, x, y);
        break;
    case 3:
        level_3(g, slot, r, x, y);
        break;
    case 4:
        level_4(g, slot, r, x, y);
        break;
    case 5:
        level_5(g, slot, r, x, y);
        break;
    case 6:
        level_6(g, slot, r, x, y);
        break;
    default: /* levels 2 and 7 have none */
        break;
    }
}
