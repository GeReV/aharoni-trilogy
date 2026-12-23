#include "skate/game/items.h"

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/hint.h"
#include "skate/game/hud.h"
#include "skate/game/player.h"
#include "skate/game/scene.h"
#include "skate/game/text.h"
#include "skate/game/weapon.h"

/* The messages, in code page 862, the Hebrew in visual order. */

/* msg_CantUseHere: logical 'איו להשתמש בזה כאן', sic, for אין: you cannot use this here */
static const char cant_use_here[] = "\x8F\x80\x8B \x84\x86\x81 \x99\x8E\x9A\x99\x84\x8C \x85\x89\x80";

/* msg_NothingHere: logical 'כאן אין כלום', there is nothing here */
static const char nothing_here[] = "\x8D\x85\x8C\x8B \x8F\x89\x80 \x8F\x80\x8B";

/* msg_SecretCloset: logical 'ארון סודי!', a secret closet! */
static const char secret_closet[] = "!\x89\x83\x85\x91 \x8F\x85\x98\x80";

/* msg_PutIntoField: logical 'הכנס לתוך השדה', put it into the field */
static const char put_into_field[] = "\x84\x83\x99\x84 \x8A\x85\x9A\x8C \x91\x90\x8B\x84";

static void show(game_t *g, const char *text)
{
    uint8_t message[MESSAGE_SIZE];

    text_set(message, sizeof message, text);
    scene_show_message(g, message, 40);
}

/* Level 1's chest of points. */
static void open_chest(game_t *g)
{
    g->object_flags[1] = false;

    for (int k = 1; k <= 5; k++) {
        const actor_model_t m = actor_model(0x70, 730, 231, (k - 3) * 6, -8, KIND_BOUNCER, 11, 2, 0, CT_POINTS);

        if (actor_spawn(g, &m)) {
            actor_t *a = &g->actors[g->last_slot];
            a->aux2 = a->y;
            a->count = 3;
            a->value = 10;
        }
    }
}

/* Level 2's secret closet. */
static void open_closet(game_t *g)
{
    const actor_model_t prize = actor_model(0x75, 64, 16, 0, -10, KIND_BOUNCER, 2, 2, 0, CT_POINTS);

    g->object_flags[2] = false;

    if (actor_spawn(g, &prize)) {
        g->actors[g->last_slot].count = 1;
        g->actors[g->last_slot].value = 50;
    }

    for (int k = 1; k <= 6; k++) {
        const int vx = 8 - random_below(&g->random_seed, 16);
        const int vy = 4 - random_below(&g->random_seed, 16);
        const actor_model_t m = actor_model(0x7E, 80, 32, vx, vy, KIND_PROJECTILE, 2, 2, 0, 0);

        if (actor_spawn(g, &m)) {
            g->actors[g->last_slot].count = 1;
            g->actors[g->last_slot].direction = (int8_t)(random_below(&g->random_seed, 2) - 1);
        }
    }

    g->actors[32].kind = KIND_FREE;
    g->actors[32].layer = 0;
    show(g, secret_closet);
}

/* Enter on the hand: what is found where the skater is. */
static void search(game_t *g)
{
    const player_t *p = &g->player;
    const actor_t *a31 = &g->actors[31];

    if (g->level == 1 && g->object_flags[1] && p->x >= 698 && p->x <= 770 && p->y >= 240) {
        open_chest(g);
    } else if (g->level == 1 && p->y == 295 && a31->x - 32 <= p->x && a31->x + 32 >= p->x) {
        hint_show(g, a31->x + 8, a31->y, 1);
    } else if (g->level == 1 && p->y == 123 && p->x >= 1062 && p->x <= 1128) {
        hint_show(g, 1110, 110, 2);
    } else if (g->level == 3 && player_in_rect(g, 320, 1120, 368, 1152)) {
        hint_show(g, 320, 1120, 3);
    } else if (g->level == 3 && player_in_rect(g, 1232, 288, 1280, 320)) {
        hint_show(g, 1232, 288, 4);
    } else if (g->level == 5 && player_in_rect(g, 2032, 928, 2080, 960)) {
        hint_show(g, 2032, 928, 5);
    } else if (g->level == 2 && g->object_flags[2] && player_in_rect(g, 64, 16, 96, 48)) {
        open_closet(g);
    } else {
        show(g, nothing_here);
    }
}

static void key_l1(game_t *g, int slot)
{
    const player_t *p = &g->player;

    if (g->level != 1 || !player_in_rect(g, 2700, 40, 2732, 100)) {
        show(g, cant_use_here);
        return;
    }

    items_throw(g, ITEM_KEY_L1, p->facing + p->x, p->y, 2708, 100, 1);
    g->object_flags[3] = false;
    hud_remove_item(g, slot);
}

static void key_l2(game_t *g, int slot)
{
    const player_t *p = &g->player;

    if (g->level != 2 || !player_in_rect(g, 752, 160, 816, 224)) {
        show(g, cant_use_here);
        return;
    }

    items_throw(g, ITEM_KEY_L2, p->facing + p->x, p->y - 42, 768, 160, 2);

    /* The original swaps even without a free slot, with what lies before its actors; here there is nothing to swap
     * then. */
    if (g->actor_top < ACTOR_SLOTS && g->last_slot >= 0) {
        /* the key goes to slot 31: swap the two through slot 150 */
        g->actors[150] = g->actors[31];
        g->actors[31] = g->actors[g->last_slot];
        g->actors[g->last_slot] = g->actors[150];
        g->actors[150].serial = game_new_serial(g); /* what stays there is a copy */
    }

    hud_remove_item(g, slot);
    g->object_flags[9] = false;
}

static void key_l3(game_t *g, int slot)
{
    const player_t *p = &g->player;

    if (g->level != 3 || !player_in_rect(g, 1132, 311, 1184, 359)) {
        show(g, cant_use_here);
        return;
    }

    items_throw(g, ITEM_KEY_L3, p->facing + p->x, p->y - 42, 1152, 276, 3);
    g->object_flags[14] = false;
    hud_remove_item(g, slot);
}

/* Whatever the level. */
static void key_l5(game_t *g, int slot)
{
    const player_t *p = &g->player;

    if (p->y != 703 || p->x < 2272) {
        show(g, cant_use_here);
        return;
    }

    if (p->x < 2336) {
        show(g, put_into_field);
        return;
    }

    items_throw(g, ITEM_KEY_L5, p->facing + p->x, p->y - 42, p->x - 48, 703, 4);
    hud_remove_item(g, slot);
    g->object_flags[28] = false;
}

static void blast_sparks(game_t *g, int sprite)
{
    for (int k = 1; k <= 5; k++) {
        const int vx = random_below(&g->random_seed, 16) - 8;
        const int vy = random_below(&g->random_seed, 16) - 8;
        weapon_spawn_at_player(g, KIND_SPARK, 0, sprite, 0, -32, vx, vy, 3, 1, 0);
    }
}

/* Eight shots, every way. */
static void blast_8(game_t *g, int slot)
{
    static const int8_t velocities[8][2] = {
        {16, 0}, {-16, 0}, {0, 16}, {0, -16}, {16, 16}, {-16, 16}, {16, -16}, {-16, -16},
    };

    g->event = SND_BLAST;
    hud_remove_item(g, slot);

    for (int i = 0; i < 8; i++) {
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 10, 0x66, 0, -32, velocities[i][0], velocities[i][1], 2, 6, 0);
    }

    blast_sparks(g, 0x62);
}

typedef struct blast_shot {
    int16_t sprite;
    int8_t vx, vy, direction;
} blast_shot_t;

/* Seven shots, every way but straight down, each its own picture. */
static void blast_7(game_t *g, int slot)
{
    static const blast_shot_t shots[7] = {
        {0x6C, 0, -16, 0},    {0x6D, 16, -16, 0}, {0x6E, 16, 0, 0},    {0x6F, 16, 16, 0},
        {0x6D, -16, -16, -1}, {0x6E, -16, 0, -1}, {0x6F, -16, 16, -1},
    };

    g->event = SND_BLAST;
    hud_remove_item(g, slot);

    for (int i = 0; i < 7; i++) {
        weapon_spawn_at_player(g, KIND_PLAYER_SHOT, 10, shots[i].sprite, 0, -32, shots[i].vx, shots[i].vy, 1, 12,
                               shots[i].direction);
    }

    blast_sparks(g, 0x68);
}

/* item_UseSelected, SKATE 1000:6b6f */
void items_use(game_t *g, int slot)
{
    if (slot == 0) {
        search(g);
        return;
    }

    switch (g->hud_slots[slot]) {
    case ITEM_KEY_L1:
        key_l1(g, slot);
        break;
    case ITEM_KEY_L2:
        key_l2(g, slot);
        break;
    case ITEM_KEY_L3:
        key_l3(g, slot);
        break;
    case ITEM_KEY_L5:
        key_l5(g, slot);
        break;
    case ITEM_BLAST_8:
        blast_8(g, slot);
        break;
    case ITEM_BLAST_7:
        blast_7(g, slot);
        break;
    default:
        break;
    }
}

/* act_SpawnThrownItem, SKATE 1000:017e */
void items_throw(game_t *g, int sprite, int x, int y, int target_x, int target_y, uint16_t key)
{
    g->last_slot = (int16_t)actor_find_free(g, 31, ACTOR_SLOTS);
    if (g->last_slot < 0) {
        return;
    }

    const actor_model_t m = actor_model(sprite, x, y, 0, 0, KIND_THROWN, 0, 3, 0, 0);
    actor_t *a = &g->actors[g->last_slot];

    actor_init(g, g->last_slot, &m);
    a->aux1 = (int16_t)target_x;
    a->aux2 = (int16_t)target_y;
    a->vx = 8; /* the original tests x against target_x, and goes 8 both ways: a key always sets off to the right */
    a->vy = (int16_t)((a->aux2 - y) / 8);

    if (a->vy == 0) {
        if (a->aux2 < y) {
            a->vy = -1;
        } else if (a->aux2 > y) {
            a->vy = 1;
        }
    }

    actor_set_key(a, key);
}

/* Level 1's door: a timer, and the bits of the lock flying. */
static void open_door_l1(game_t *g)
{
    const actor_model_t timer = actor_model(0x89, 2706, 84, 0, 0, KIND_TIMER, 0, 2, 0, 6);

    g->event = SND_KEY_L1;
    actor_spawn(g, &timer);
    /* The original sets the count even when there was no slot, before its actors; here nothing is set then. */
    if (g->last_slot >= 0) {
        g->actors[g->last_slot].count = 10;
    }

    for (int k = 1; k <= 6; k++) {
        const int sprite = random_below(&g->random_seed, 2) + 0x8A;
        const int vx = random_below(&g->random_seed, 17) - 8;
        const int vy = 4 - random_below(&g->random_seed, 20);
        const actor_model_t m = actor_model(sprite, 2722, 100, vx, vy, KIND_PROJECTILE, 2, 2, 0, 0);

        if (actor_spawn(g, &m)) {
            g->actors[g->last_slot].count = 1;
            g->actors[g->last_slot].direction = (int8_t)(random_below(&g->random_seed, 2) - 1);
        }
    }
}

/* act_ThrownItemArrives, SKATE 1000:234b */
void items_arrive(game_t *g, int x, uint16_t key)
{
    switch (key) {
    case 1:
        open_door_l1(g);
        break;
    case 2: {
        int k = 31;

        while (k <= g->actor_top && g->actors[k].sprite != 0x7F) {
            k++;
        }

        if (k <= g->actor_top) {
            g->actors[k].kind = KIND_ONE_SHOT;
        }

        g->event = SND_KEY_L2;
        break;
    }
    case 3:
        g->map.cells[72 * 100 + 16]--; /* 100 for the map's height */
        g->actors[31].kind = KIND_ROLLER_2;
        g->actors[31].vx = 8;
        actor_free(g, 33);
        g->event = SND_KEY_L3;
        break;
    case 4: {
        const actor_model_t m = actor_model(0x82, x - 8, 703, 0, 0, KIND_CRAWLER, 2, 2, 0, CT_KILL);
        actor_spawn(g, &m);
        g->event = SND_KEY_L5;
        break;
    }
    default:
        break;
    }
}
