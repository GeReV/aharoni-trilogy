#include "skate/game/actor.h"

#include <string.h>

sprite_box_t sprite_box(const game_t *g, int slot)
{
    sprite_box_t box = {0, 0, 0, 0};
    if (slot < 0 || slot >= SPRITE_SLOTS || g->sprites.slots[slot] == NULL) {
        return box;
    }
    const sprite_t *s = g->sprites.slots[slot];
    box.dx = s->dx;
    box.dy = s->dy;
    box.w = s->box_w;
    box.h = s->box_h;
    return box;
}

int16_t actor_range_min(const actor_t *a)
{
    return (int16_t)(uint16_t)(a->count | a->value << 8);
}

int16_t actor_range_max(const actor_t *a)
{
    return (int16_t)(uint16_t)(a->object | a->unused << 8);
}

void actor_set_range(actor_t *a, int16_t min, int16_t max)
{
    a->count = (uint8_t)((uint16_t)min & 0xFF);
    a->value = (uint8_t)((uint16_t)min >> 8);
    a->object = (uint8_t)((uint16_t)max & 0xFF);
    a->unused = (uint8_t)((uint16_t)max >> 8);
}

uint16_t actor_key(const actor_t *a)
{
    return (uint16_t)(a->object | a->unused << 8);
}

void actor_set_key(actor_t *a, uint16_t key)
{
    a->object = (uint8_t)(key & 0xFF);
    a->unused = (uint8_t)(key >> 8);
}

/* eng_FindFreeActorSlot, SKATE 1c62:12dc */
int actor_find_free(const game_t *g, int low, int high)
{
    int i = low;
    while (i <= high && g->actors[i].kind != KIND_FREE) {
        i++;
    }
    return i <= high ? i : -1;
}

/* eng_InitActorSlot, SKATE 1c62:002b */
void actor_init(game_t *g, int slot, const actor_model_t *model)
{
    actor_t *a = &g->actors[slot];
    memset(a, 0, sizeof *a);
    a->x = model->x;
    a->y = model->y;
    a->sprite = model->sprite;
    a->kind = (int8_t)model->kind;
    a->layer = model->layer;
    a->vulnerability = model->vulnerability;
    a->contact = model->contact;
    a->vx = model->vx;
    a->vy = model->vy;
    a->state = model->state;
    a->serial = game_new_serial(g);
    if (g->actor_top < slot) {
        g->actor_top = (uint8_t)slot;
    }
}

/* eng_SpawnActor, SKATE 1c62:1322 */
bool actor_spawn(game_t *g, const actor_model_t *model)
{
    g->last_slot = (int16_t)actor_find_free(g, 31, ACTOR_SLOTS);
    if (g->last_slot < 0) {
        return false;
    }
    actor_init(g, g->last_slot, model);
    return true;
}

/* act_AppendActor, SKATE 1000:0297 */
void actor_append(game_t *g, const actor_model_t *model, int16_t hp, uint8_t count, uint8_t object)
{
    if (object != 0 && !g->object_flags[object]) {
        return;
    }
    g->actor_top++;
    actor_t *a = &g->actors[g->actor_top];
    actor_init(g, g->actor_top, model);
    if (object > 0) {
        a->object = object;
    }
    a->count = count;
    a->hp = hp;
}

/* eng_FreeActor, SKATE 1c62:05c5 */
void actor_free(game_t *g, int slot)
{
    g->actors[slot].contact = 0;
    g->actors[slot].kind = KIND_FREE;
    g->actors[slot].layer = 0;
    if (slot == g->actor_top) {
        while (g->actors[g->actor_top].kind == KIND_FREE && g->actor_top >= 30) {
            g->actor_top--;
        }
    }
}

void actor_spawn_low(game_t *g, const actor_model_t *model, uint8_t count, int8_t direction)
{
    int slot = actor_find_free(g, 16, 30);
    if (slot < 0) {
        return;
    }
    actor_init(g, slot, model);
    g->actors[slot].count = count;
    g->actors[slot].direction = direction;
}

actor_model_t actor_model(int sprite,
                          int x,
                          int y,
                          int vx,
                          int vy,
                          uint8_t kind,
                          uint8_t state,
                          uint8_t layer,
                          uint8_t vulnerability,
                          uint8_t contact)
{
    actor_model_t m;
    m.sprite = (int16_t)sprite;
    m.x = (int16_t)x;
    m.y = (int16_t)y;
    m.vx = (int16_t)vx;
    m.vy = (int16_t)vy;
    m.kind = kind;
    m.state = state;
    m.layer = layer;
    m.vulnerability = vulnerability;
    m.contact = contact;
    return m;
}

void actor_clear(game_t *g, int first, int last)
{
    for (int i = first; i <= last; i++) {
        g->actors[i].kind = KIND_FREE;
        g->actors[i].layer = 0;
    }
}
