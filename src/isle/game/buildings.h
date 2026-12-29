/* buildings.h: how buildings and fountains come, stand and go. */
#ifndef ISLE_GAME_BUILDINGS_H
#define ISLE_GAME_BUILDINGS_H

#include "isle/game/game.h"

/* Whether it has hit points. At 0 it falls, and leaves its owner's count and its land. BuildingStands, ISLE 1000:473f */
bool building_stands(game_t *g, int number);

/* The builder's owner pays, down to 0, and the builder starts on a site where he stands. StartBuilding, ISLE 1000:4a6f */
void building_start(game_t *g, int builder, object_kind_t kind);

/* Becomes a site that falls down if nobody builds on it. RuinBuilding, ISLE 1000:6155 */
void building_ruin(game_t *g, int number);

/* An unclaimed fountain at a random fertile place. The copy chooses its picture, as an owner does. NewFountain,
 * ISLE 1000:0f34 */
void fountain_new(game_t *g, object_kind_t kind, int copy);

/* TakeMoney, ISLE 1000:4a13 */
void player_take_money(player_t *player, int amount);

/* Pays for its upkeep, or falls into ruin. */
void turn_upkeep(game_t *g, int number);

void turn_home(game_t *g, int number);
void turn_remains(object_t *o);
void turn_training_building(game_t *g, int number);
void turn_wind_mill(game_t *g, int number);
void turn_site(game_t *g, int number);
void turn_unclaimed_fountain(game_t *g, int number);
void turn_fountain(game_t *g, int number);

#endif
