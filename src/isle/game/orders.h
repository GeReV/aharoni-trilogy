/* orders.h: what a unit is told to do. */
#ifndef ISLE_GAME_ORDERS_H
#define ISLE_GAME_ORDERS_H

#include "isle/game/game.h"

enum {
    COMMAND_RELEASE = 9 /* a group command that is no order: the unit follows no more */
};

/* To another object. OrderGo, ISLE 1000:3183 */
void order_go(object_t *o, int target);

/* OrderAttack, ISLE 1000:31ab */
void order_attack(object_t *o, int target);

/* To hold the place where it stands. OrderDefend, ISLE 1000:62b5 */
void order_defend(object_t *o);

/* What it does when nobody told it anything. OrderDefault, ISLE 1000:631b */
void order_default(object_t *o);

/* To farm where it stands. OrderWork, ISLE 1000:3fb9 */
void order_work(game_t *g, object_t *o);

/* To build a home in the neighbourhood; without a place it farms. FindHomeSite, ISLE 1000:40af */
void order_settle(game_t *g, object_t *o);

/* To what was picked: to the object there, or to the point, or with "spread" near it. OrderUnitTo, ISLE 1000:639f */
void order_to_point(game_t *g, int number, const pick_t *pick, bool spread);

/* The player's command to all that follow. ObeyGroupCommand, ISLE 1000:8846 */
void order_from_group(game_t *g, int number);

/* The computer's to a new unit. FirstOrder, ISLE 1000:7e29 */
void order_first(game_t *g, int number);

/* The next click sends it. MarkUnit, ISLE 1000:5ce5 */
void unit_mark(game_t *g, int number);

/* Out of the building that it is in. LeaveBuilding, ISLE 1000:61a9 */
void unit_leave_building(game_t *g, int number);

#endif
