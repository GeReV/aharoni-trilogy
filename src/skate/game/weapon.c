#include "skate/game/weapon.h"

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/hud.h"
#include "skate/game/keys.h"
#include "skate/game/player.h"

typedef struct shot_template {
    int muzzle_dx, muzzle_dy, direction_sprite, vx, vy, spread_x, spread_y;
} shot_template_t;

/* By aim, -4 to 4. wpn_ShotTemplates, SKATE 20f7:0088 */
static const shot_template_t shot_templates[9] = {
    {-12, -44, 3, -1, 1, 1, 2}, {-12, -45, 2, -1, 0, 0, 2}, {-12, -54, 1, -1, -1, -1, 2},
    {6, -62, 0, 0, -1, -2, 0},  {0, 0, 0, 0, 0, 0, 0},      {-12, -62, 0, 0, -1, -2, 0},
    {-4, -54, 1, 1, -1, 1, 2},  {0, -45, 2, 1, 0, 0, 2},    {-4, -44, 3, 1, 1, -1, 2},
};

void weapon_choose_aim(game_t *g)
{
    const player_t *p = &g->player;

    if (p->state == PS_KILLED || g->weapon_cooldown != 0) {
        return;
    }
    g->weapon_cooldown = 2;
    if (g->keys.down[SC_UP]) {
        g->aim = (int16_t)(p->facing / 8);
    } else if (g->keys.down[SC_PGUP]) {
        g->aim = 2;
    } else if (g->keys.down[SC_PGDN]) {
        g->aim = 4;
    } else if (g->keys.down[SC_HOME]) { /* the original asks about Up a second time first: never true there */
        g->aim = -2;
    } else if (g->keys.down[SC_END]) {
        g->aim = -4;
    } else {
        g->aim = (int16_t)(p->facing / 8 * 3);
    }
}

/* wpn_SpawnAtPlayer, SKATE 1000:1345 */
void weapon_spawn_at_player(game_t *g,
                            uint8_t kind,
                            uint8_t state,
                            int sprite,
                            int offset_x,
                            int offset_y,
                            int vx,
                            int vy,
                            int count,
                            int hp,
                            int direction)
{
    const player_t *p = &g->player;
    int slot = actor_find_free(g, 1, 15);

    if (slot < 0) {
        return;
    }
    actor_t *a = &g->actors[slot];
    a->direction = (int8_t)direction;
    a->kind = (int8_t)kind;
    a->state = state;
    a->vx = (int16_t)vx;
    a->vy = (int16_t)vy;
    a->x = (int16_t)(p->facing + p->x + offset_x);
    a->y = (int16_t)(p->y + offset_y);
    a->count = (uint8_t)count;
    a->hp = (int16_t)hp;
    a->sprite = (int16_t)sprite;
    a->frame = 0;
    a->layer = p->facing >= 0 ? 3 : 2;
    a->contact = 0;
    a->vulnerability = 0;
    a->serial = game_new_serial(g);
}

static void spawn_sparks(game_t *g, int sprite, int muzzle_dy)
{
    for (int i = 1; i <= 5; i++) {
        int vx = random_below(&g->random_seed, 16) - 8;
        int vy = random_below(&g->random_seed, 16) - 8;
        weapon_spawn_at_player(g, KIND_SPARK, 0, sprite, 0, muzzle_dy, vx, vy, 3, 1, 0);
    }
}

void weapon_fire(game_t *g)
{
    shot_template_t r = shot_templates[g->aim + 4];
    int direction = g->aim < 0 ? -1 : 1;

    g->event = SND_FIRE;
    r.muzzle_dy = player_pose_y[g->player.pose] + r.muzzle_dy;
    switch (g->weapon) {
    case 1:
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 0, r.direction_sprite + 0x58, r.muzzle_dx, r.muzzle_dy, r.vx * 16,
                               r.vy * 16, 1, 1, direction);
        break;
    case 2:
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 0, 0x5C, r.muzzle_dx, r.muzzle_dy, r.vx * 16, r.vy * 16, 4, 2,
                               direction);
        break;
    case 3:
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 10, 0x66, r.muzzle_dx, r.muzzle_dy, r.vx * 16, r.vy * 16, 2, 6, 0);
        spawn_sparks(g, 0x62, r.muzzle_dy);
        break;
    case 4:
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 0, 0x60, r.muzzle_dx, r.muzzle_dy, r.vx * 16, r.vy * 16, 2, 3, 0);
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 0, 0x60, r.muzzle_dx, r.muzzle_dy, r.vx * 16 - r.spread_x * 2,
                               r.vy * 16 - r.spread_y * 2, 2, 3, 0);
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 0, 0x60, r.muzzle_dx, r.muzzle_dy, r.vx * 16 + r.spread_x * 2,
                               r.vy * 16 + r.spread_y * 2, 2, 3, 0);
        break;
    case 5:
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 10, r.direction_sprite + 0x6C, r.muzzle_dx, r.muzzle_dy, r.vx * 16,
                               r.vy * 16, 1, 12, direction);
        spawn_sparks(g, 0x68, r.muzzle_dy);
        break;
    default:
        break;
    }
}

/* The actor's picture, for a shot: its box with the frame. */
static sprite_box_t frame_box(const game_t *g, const actor_t *a)
{
    return sprite_box(g, a->sprite + a->frame);
}

/* wpn_ShotHitActors, SKATE 1000:2569 */
static void shot_hit_actors(game_t *g, int x1, int y1, int x2, int y2, int16_t *power)
{
    int i = 1;

    for (; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];
        if (a->kind == KIND_FREE || a->vulnerability == 0) {
            continue;
        }
        sprite_box_t box = frame_box(g, a);
        if (a->x + box.dx <= x2 && a->x + box.dx + box.w - 1 >= x1 && a->y + box.dy + box.h - 1 >= y1 &&
            a->y + box.dy <= y2) {
            break;
        }
    }
    if (i > g->actor_top) {
        return;
    }
    actor_t *a = &g->actors[i];
    if (a->vulnerability == 1) {
        *power = 0;
        g->event = SND_HIT;
        return;
    }
    if (a->hp > 0) {
        g->event = SND_HIT;
    }
    int t;
    if (a->hp < *power) {
        t = a->hp;
        *power = (int16_t)(*power - t);
    } else {
        t = *power;
        *power = 0;
    }
    hud_set_score(g, 10 * t + g->score);
    a->hp = (int16_t)(a->hp - t);
    if (a->hp <= 0) {
        a->contact = 0;
    }
}

void weapon_shot_hit_test(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];
    sprite_box_t box = frame_box(g, a);
    int x1 = box.dx + a->x;
    int x2 = box.w + x1 - 1;
    int y1 = box.dy + a->y;
    int y2 = box.h + y1 - 1;

    shot_hit_actors(g, x1, y1, x2, y2, &a->hp);
}
