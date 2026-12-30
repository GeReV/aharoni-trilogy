/* find.h: looking for objects on the map. Distances are the larger of dx and twice dy, as the map is seen from the side. */
#ifndef ISLE_GAME_FIND_H
#define ISLE_GAME_FIND_H

#include "isle/game/game.h"

/* These three leave their result in g->nearest (a number, 0: none), nearest_distance, in_range and touching. */

/* The unit or building of another owner that is not inside a building. FindNearestEnemy, ISLE 1000:2ad5 */
void find_nearest_enemy(game_t *g, int number);

/* What a monk may be sent to. in_range and touching are only cleared. FindPeasantOrHome, ISLE 1000:2b9b */
void find_peasant_or_home(game_t *g, int number);

/* A unit, also one inside a building; in_range if the archer can shoot that far. FindEnemyInRange, ISLE 1000:2c44 */
void find_enemy_in_range(game_t *g, int number);

/* The nth object whose picture is at a point of the map, or 0: buildings first. ObjectAtPoint, ISLE 1000:278e */
int find_at_point(const game_t *g, int x, int y, int nth);

/* The same among other objects, as those of a picture. */
int find_among(const game_t *g, const object_t *objects, int count, int x, int y, int nth);

/* Whether find_at_point can find it at all. */
bool find_can_be_seen(const object_t *o);

/* IsLiveTarget, ISLE 1000:2a6b, and IsTarget, ISLE 1000:2aa9, which takes those inside a building too */
bool find_is_live_target(game_t *g, int number);
bool find_is_target(game_t *g, int number);

/* NearStatue, ISLE 1000:168d */
bool find_is_near_statue(const game_t *g, int x, int y, int owner);

/* The nearest temple of a side, or 0. NearestTemple, ISLE 1000:340e */
int find_nearest_temple(const game_t *g, int x, int y, int owner);

/* The next three never look at the last object. */

/* A peasant with an enemy near, or 0. ThreatenedPeasant, ISLE 1000:7c68 */
int find_threatened_peasant(game_t *g, int owner, int spread);

/* A tower with room, or 0. EmptiestTower, ISLE 1000:7cfb */
int find_emptiest_tower(const game_t *g, int owner);

/* One of the first twenty, or 0. RandomFarmer, ISLE 1000:7d97 */
int find_random_farmer(game_t *g, int owner);

/* What a side should attack, or 0. ChooseBuildingToAttack, ISLE 1000:593c */
int find_building_to_attack(game_t *g, int side);

#endif
