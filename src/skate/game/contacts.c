#include "skate/game/contacts.h"

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/hud.h"
#include "skate/game/player.h"
#include "skate/game/terrain.h"

/* The object the actor stands for is gone for good. */
static void take(game_t *g, int slot)
{
    if (g->actors[slot].object > 0) {
        g->object_flags[g->actors[slot].object] = false;
    }
    actor_free(g, slot);
}

static void take_weapon(game_t *g, int slot)
{
    g->event = SND_ITEM;
    switch (g->actors[slot].sprite) {
    case 0x58:
        g->weapon = 1;
        break;
    case 0x5C:
        g->weapon = 2;
        break;
    case 0x66:
        g->weapon = 3;
        break;
    case 0x60:
        g->weapon = 4;
        break;
    case 0x6E:
        g->weapon = 5;
        break;
    default:
        break;
    }
    take(g, slot);
}

static void take_protector(game_t *g, int slot)
{
    int j = actor_find_free(g, 16, 30);

    if (j < 0) {
        return;
    }
    g->event = SND_ITEM;
    g->actors[j] = g->actors[slot];
    g->actors[j].aux2 = (int16_t)-random_below(&g->random_seed, 62);
    g->actors[j].kind = KIND_PROTECTOR;
    g->actors[j].state = 3;
    g->actors[j].contact = 0;
    take(g, slot);
}

static void touch(game_t *g, int slot)
{
    actor_t *a = &g->actors[slot];

    switch (a->contact) {
    case CT_HURT_ONCE:
        g->event = SND_HURT;
        player_hurt(g, HIT_HURT);
        a->contact = 0;
        a->hp = -1;
        break;
    case CT_HURT:
        player_hurt(g, HIT_HURT);
        g->event = SND_HURT;
        break;
    case CT_KILL:
        player_hurt(g, HIT_KILL);
        break;
    case CT_ITEM:
        if (hud_add_item(g, a->sprite, a->count)) {
            g->event = SND_ITEM;
            take(g, slot);
        }
        break;
    case CT_ENERGY:
        g->event = SND_ENERGY;
        hud_set_energy(g, g->player.energy + (a->sprite - 0x77 + 1) * 4 * 3); /* 12 a size */
        take(g, slot);
        break;
    case CT_WEAPON:
        take_weapon(g, slot);
        break;
    case CT_POINTS:
        g->event = SND_POINTS;
        hud_set_score(g, a->value + g->score);
        take(g, slot);
        break;
    case CT_PROTECTOR:
        take_protector(g, slot);
        break;
    default:
        break;
    }
}

void contacts_check(game_t *g)
{
    const player_t *p = &g->player;
    sprite_box_t pose = sprite_box(g, p->pose);
    int px1 = pose.dx + p->x;
    int px2 = pose.w + px1 - 1;
    int py1;
    int py2;

    if (p->state == PS_HANG) {
        py1 = p->y;
        py2 = p->y + 62;
    } else {
        py1 = p->y - 62 + player_pose_y[p->pose];
        py2 = p->y;
    }
    for (int i = 1; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];
        if (a->kind <= KIND_FREE) {
            continue;
        }
        sprite_box_t box = sprite_box(g, a->sprite);
        int ax1 = a->x + box.dx;
        int ax2 = box.w + ax1 - 1;
        int ay1 = a->y + box.dy;
        int ay2 = box.h + ay1 - 1;
        if (ax1 <= px2 && ax2 >= px1 && ay1 <= py2 && ay2 >= py1 && a->contact > 0 && (a->contact & 0xF0) == 0) {
            touch(g, i);
        }
    }
    terrain_t t = terrain_at(g, p->x, p->y);
    if ((t.kind & TER_HAZARD) != 0) {
        player_hurt(g, t.height);
    }
    t = terrain_at(g, p->facing * 2 + p->x, p->y2);
    if ((t.kind & TER_HAZARD) != 0) {
        player_hurt(g, t.height);
    }
    if (g->level == 4 && p->y > 528) {
        player_hurt(g, HIT_SPLASH);
    }
}
