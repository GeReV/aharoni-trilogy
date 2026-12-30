/* object_table.h: finding and creating objects. */
#ifndef ISLE_GAME_OBJECT_TABLE_H
#define ISLE_GAME_OBJECT_TABLE_H

#include "isle/game/game.h"

enum {
    FIRST_TARGET = 16 /* kinds below it cannot be fought: free slots, ruins, dying units, missiles, effects */
};

/* Objects name each other by number, and a leftover number may be any. For one outside 0 to 500 this gives object 0, which
 * the game never uses, and counts it. */
object_t *object_at(game_t *g, int number);

int object_number(const game_t *g, const object_t *object);

/* By owner; the unused slot for an object of nobody. */
side_t *side_of(game_t *g, const object_t *object);
player_t *player_of(game_t *g, const object_t *object);
dragon_t *dragon_of(game_t *g, const object_t *object);

/* How many of a kind a side has. For kinds without a count, the unused slot's. */
int16_t *side_count(game_t *g, int owner, int kind);

/* Its fighting units: all but peasants and monks. ArmySize, ISLE 1000:0af9 */
int side_army(game_t *g, int owner);

/* What an object starts with. */
typedef struct object_model {
    object_kind_t kind;
    int image; /* the player's; the computer gets its own */
    int x, y;
    int owner;
    int hp, strength;
    bool building;
} object_model_t;

/* InitObject, ISLE 1000:06d2 */
void object_init(game_t *g, int number, const object_model_t *model);

/* Every object counts as another one from now on: a game was loaded. */
void objects_renew(game_t *g);

/* In the first free slot, or behind the last object; its number is in g->last_created. Ends the program if all 500 are in
 * use. NewObject, ISLE 1000:07bf */
object_t *object_new(game_t *g, const object_model_t *model);

/* An object without an owner's colours, hit points and strength. */
object_t *effect_new(game_t *g, object_kind_t kind, int image, int x, int y);

/* Counts it for its owner. NewUnit, ISLE 1000:0852 */
object_t *unit_new(game_t *g, int x, int y, int image, object_kind_t kind, object_order_t order, int owner);

/* A new building, finished. NewObject and SetUpBuilding */
object_t *building_new(game_t *g, int x, int y, object_kind_t kind, int owner);

/* Puts it in the middle of its cell, gives it what depends on its kind, counts it and takes its land. A castle or a
 * fortress becomes a tower with more room. SetUpBuilding, ISLE 1000:08d3 */
void building_set_up(game_t *g, object_t *object);

/* Two halves. The player's home moves to the shore beside it. NewShip, ISLE 1000:0b56 */
void ship_new(game_t *g, int x, int y, int owner);

#endif
