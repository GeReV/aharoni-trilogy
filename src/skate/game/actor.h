/* actor.h: the actor slots: taking, filling and freeing them. */
#ifndef SKATE_GAME_ACTOR_H
#define SKATE_GAME_ACTOR_H

#include <stdbool.h>

#include "skate/game/game.h"

/* The box of a sprite slot, as the rules see it: the original picture's size, never an edited one's. All zero for an
 * empty slot. */
typedef struct sprite_box {
    int dx, dy, w, h;
} sprite_box_t;

sprite_box_t sprite_box(const game_t *g, int slot);

/* A wrapper's or a patroller's range: the last four bytes as two words. */
int16_t actor_range_min(const actor_t *a);
int16_t actor_range_max(const actor_t *a);
void actor_set_range(actor_t *a, int16_t min, int16_t max);

/* A thrown key's number: the last two bytes as a word. */
uint16_t actor_key(const actor_t *a);
void actor_set_key(actor_t *a, uint16_t key);

/* The fields InitActorSlot takes. */
typedef struct actor_model {
    int16_t sprite, x, y, vx, vy;
    uint8_t kind, state, layer, vulnerability, contact;
} actor_model_t;

/* The first free slot from low to high; -1: none. eng_FindFreeActorSlot, SKATE 1c62:12dc */
int actor_find_free(const game_t *g, int low, int high);

/* Clears the slot and fills it in. eng_InitActorSlot, SKATE 1c62:002b */
void actor_init(game_t *g, int slot, const actor_model_t *model);

/* In a free slot from 31 on. Sets g->last_slot, to -1 when there is none. eng_SpawnActor, SKATE 1c62:1322 */
bool actor_spawn(game_t *g, const actor_model_t *model);

/* The next slot after the top, unless its object (1 to 100; 0 for none) has been taken. act_AppendActor,
 * SKATE 1000:0297 */
void actor_append(game_t *g, const actor_model_t *model, int16_t hp, uint8_t count, uint8_t object);

/* In a free slot from 16 to 30, the player's things: nothing if there is none. act_SpawnInSlots16to30,
 * SKATE 1000:00ca */
void actor_spawn_low(game_t *g, const actor_model_t *model, uint8_t count, int8_t direction);

/* An actor_model_t in one line. */
actor_model_t actor_model(int sprite,
                          int x,
                          int y,
                          int vx,
                          int vy,
                          uint8_t kind,
                          uint8_t state,
                          uint8_t layer,
                          uint8_t vulnerability,
                          uint8_t contact);

/* act_ClearSlots1to30, SKATE 1000:0061, and act_ClearSlots31to150, SKATE 1000:0095 */
void actor_clear(game_t *g, int first, int last);

/* Keeps the other fields. eng_FreeActor, SKATE 1c62:05c5 */
void actor_free(game_t *g, int slot);

#endif
