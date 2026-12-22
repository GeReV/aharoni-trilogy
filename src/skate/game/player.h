/* player.h: the skater: riding, jumping, turning, hanging and climbing, getting hurt and dying. */
#ifndef SKATE_GAME_PLAYER_H
#define SKATE_GAME_PLAYER_H

#include <stdint.h>

#include "skate/game/game.h"

enum {
    POSE_COUNT = 50
};

/* How far above the wheels the camera looks, and the arm is drawn, by pose. ply_PoseCamYOfs, SKATE 20f7:0024;
 * ply_PoseYOfs, SKATE 20f7:0056 */
extern const int8_t player_pose_camera_y[POSE_COUNT];
extern const int8_t player_pose_y[POSE_COUNT];

/* One step. ply_Update, SKATE 1000:18c3 */
void player_update(game_t *g);

/* A protector of that kind of hit takes it if there is one. ply_Hurt, SKATE 1000:1088 */
void player_hurt(game_t *g, int hit);

/* ply_Kill, SKATE 1000:0e83 */
void player_kill(game_t *g);

/* Whether the skater's box meets the rectangle. ply_InRect, SKATE 1000:6b31 */
bool player_in_rect(const game_t *g, int x1, int y1, int x2, int y2);

/* act_SpawnBottomSplash, SKATE 1000:0136 */
void player_splash(game_t *g, int x);

#endif
