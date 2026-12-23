/* player.h: the skater: riding, jumping, turning, hanging and climbing, getting hurt and dying. */
#ifndef SKATE_GAME_PLAYER_H
#define SKATE_GAME_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "skate/game/game.h"

enum {
    POSE_COUNT = 50,
    AIR_TURN_ORIGIN = 14 /* the pictures facing left lie this much further left of x */
};

/* How far above the wheels the camera looks, and the arm is drawn, by pose. ply_PoseCamYOfs, SKATE 20f7:0024;
 * ply_PoseYOfs, SKATE 20f7:0056 */
extern const int8_t player_pose_camera_y[POSE_COUNT];
extern const int8_t player_pose_y[POSE_COUNT];

/* One step. ply_Update, SKATE 1000:18c3 */
void player_update(game_t *g);

/* ---- the parts of an update that quick.h needs one by one ----
 * dir is 1 facing right, -1 left. */

bool player_jump_held(const game_t *g);
bool player_grab_held(const game_t *g);

/* The pose for the wheels' heights, which it keeps within 16 pixels of each other. */
void player_set_tilt_pose(game_t *g, int pose_bank);

/* On the ground, one column on if a key and the terrain say so. Returns true if the back wheel is on the ground: then
 * player_ride_keys follows, a jump, a turn or a grab. */
bool player_roll(game_t *g, int dir);
void player_ride_keys(game_t *g, int dir);

/* In the air: the speed by the keys; whether the next column is free; what landing and turning round do. */
void player_steer_in_air(game_t *g, int dir);
bool player_can_fly_on(game_t *g, int dir);
void player_land(game_t *g, int dir);
void player_turn_in_air(game_t *g, int dir);

/* ply_GrabHangSurfaceAbove, SKATE 1000:15d1 */
void player_grab(game_t *g);

/* A protector of that kind of hit takes it if there is one. ply_Hurt, SKATE 1000:1088 */
void player_hurt(game_t *g, int hit);

/* ply_Kill, SKATE 1000:0e83 */
void player_kill(game_t *g);

/* Whether the skater's box meets the rectangle. ply_InRect, SKATE 1000:6b31 */
bool player_in_rect(const game_t *g, int x1, int y1, int x2, int y2);

/* act_SpawnBottomSplash, SKATE 1000:0136 */
void player_splash(game_t *g, int x);

#endif
