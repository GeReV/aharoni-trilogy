#include "skate/game/player.h"

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/hud.h"
#include "skate/game/quick.h"
#include "skate/game/terrain.h"
#include "skate/game/weapon.h"

/* 16 to a line, as in the original */
const int8_t player_pose_camera_y[POSE_COUNT] = {0,  0, 0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0, 0,  0,  0,  /* */
                                                 0,  0, 0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0, 0,  0,  0,  /* */
                                                 0,  0, 0, 0, 0, 16, 16, 61, 61, 61, 61, 61, 0, 54, 46, 36, /* */
                                                 26, 16};

const int8_t player_pose_y[POSE_COUNT] = {11, 10, 8,  8, 6, 5,  2,  0,  0,  0,  0,  0,  0, 0,  0,  0,  /* */
                                          0,  11, 10, 8, 8, 6,  5,  2,  0,  0,  0,  0,  0, 0,  0,  0,  /* */
                                          0,  0,  0,  0, 0, 16, 16, 61, 61, 61, 61, 61, 0, 54, 46, 36, /* */
                                          26, 16};

static player_t *ply(game_t *g)
{
    return &g->player;
}

/* Ins, or Z: many keyboards have no Ins. Not in the original (design 7.3); only a level reads them, so everywhere
 * else Z stays a letter. */
bool player_jump_held(const game_t *g)
{
    return g->keys.down[SC_INS] || g->keys.down[SC_Z];
}

/* Number-pad 5, or X. */
bool player_grab_held(const game_t *g)
{
    return g->keys.down[SC_PAD5] || g->keys.down[SC_X];
}

/* ply_SpawnDustPuff, SKATE 1000:0000 */
static void spawn_dust_puff(game_t *g, int x, int y)
{
    if (g->puff_count >= PUFF_COUNT) {
        return;
    }
    puff_t *p = &g->puffs[g->puff_count];
    p->x = (int16_t)(random_below(&g->random_seed, 9) + x - 4);
    p->y = (int16_t)(random_below(&g->random_seed, 9) + y - 4);
    p->frame = 0x40;
    p->serial = game_new_serial(g);
    g->puff_count++;
}

/* item_DropSlot, SKATE 1000:0d19 */
static void drop_slot(game_t *g, int slot)
{
    if (slot <= 0 || g->hud_slots[slot] <= 0) {
        return;
    }
    int vx = random_below(&g->random_seed, 33) - 16;
    int vy = -12 - random_below(&g->random_seed, 7);
    actor_model_t m = actor_model(g->hud_slots[slot], ply(g)->facing + ply(g)->x, ply(g)->y - 32, vx, vy,
                                  KIND_PROJECTILE, 2, 3, 0, 0);
    actor_spawn_low(g, &m, 1, 0);
}

void player_kill(game_t *g)
{
    player_t *p = ply(g);

    g->event = SND_KILLED;
    p->pose = p->facing > 0 ? 0x25 : 0x26;
    p->state = PS_KILLED;
    actor_model_t m = actor_model(0x49 + (p->facing < 0), p->x, p->y, p->facing, -12, KIND_PROJECTILE, 2, 3, 0, 0);
    actor_spawn_low(g, &m, 1, 0);
    for (int i = 1; i <= 6; i++) {
        drop_slot(g, i);
    }
    for (int i = 16; i <= 30; i++) {
        int vx = random_below(&g->random_seed, 17) - 8;
        int vy = 4 - random_below(&g->random_seed, 20);
        m = actor_model(0x43, p->x, p->y, vx, vy, KIND_PROJECTILE, 2, 3, 0, 0);
        actor_spawn_low(g, &m, 3, 0);
    }
    p->vx = p->facing;
    p->vy = -8;
    g->freeze = true;
}

void player_splash(game_t *g, int x)
{
    g->event = SND_SPLASH;
    actor_model_t m = actor_model(0x87, x, g->map.height * 16, 0, 0, KIND_SPARK, 0, 3, 0, 0);
    if (actor_spawn(g, &m)) {
        g->actors[g->last_slot].count = 3;
    }
}

void player_hurt(game_t *g, int hit)
{
    player_t *p = ply(g);

    if (p->state == PS_KILLED) {
        return;
    }
    if (p->state == PS_FREE_MOVE) {
        return;
    }
    int i = 16;
    while (i <= 30 && (g->actors[i].kind != KIND_PROTECTOR || g->actors[i].value != hit)) {
        i++;
    }
    if (i <= 30) {
        actor_t *a = &g->actors[i];
        if (a->hp == 1) {
            a->kind = KIND_PROJECTILE;
            a->vx = (int16_t)((random_below(&g->random_seed, 2) * 2 - 1) * 16);
            a->vy = -16;
            a->count = 1;
            a->state = 2;
        } else {
            a->hp--;
        }
        return;
    }
    switch (hit) {
    case HIT_KILL:
        player_kill(g);
        break;
    case HIT_HURT:
        if (p->energy <= 6) {
            hud_set_energy(g, 0);
            player_kill(g);
        } else {
            hud_set_energy(g, p->energy - 6);
        }
        break;
    case HIT_SPLASH:
        player_splash(g, p->facing + p->x);
        p->vx = 0;
        p->vy = 16;
        p->y = (int16_t)(p->y + 16);
        p->y2 = p->y;
        p->state = PS_KILLED;
        g->freeze = true;
        break;
    default:
        break;
    }
}

/* game_SetTiltPose, SKATE 1000:0774 */
void player_set_tilt_pose(game_t *g, int pose_bank)
{
    player_t *p = ply(g);

    if (p->y - 16 > p->y2) {
        p->y2 = (int16_t)(p->y - 16);
    }
    if (p->y + 16 < p->y2) {
        p->y2 = (int16_t)(p->y + 16);
    }
    p->pose = (int16_t)((p->y - p->y2) / 2 + 8 + pose_bank);
}

/* ply_ApplyGravity, SKATE 1000:11d9 */
static void apply_gravity(game_t *g, int pose_bank, int step_x)
{
    player_t *p = ply(g);
    int t;

    g->landed = false;
    p->vy = (int16_t)(p->vy + 2);
    if (p->vy <= -2) {
        p->y2 = (int16_t)(p->y2 + p->vy + 2);
    } else {
        p->y2 = (int16_t)(collision_fall_distance(g, TER_GROUND, p->vy + 2, step_x + p->x, p->y2) + p->y2);
    }
    if (player_grab_held(g) && p->vy > 0) {
        t = collision_fall_distance(g, TER_HANG, p->vy, p->facing + p->x, p->y - 58); /* and nothing comes of it */
    } else {
        t = p->vy;
    }
    if (t <= 0) {
        p->y = (int16_t)(p->y + t);
    } else {
        p->y = (int16_t)(collision_fall_distance(g, TER_GROUND, t, p->x, p->y) + p->y);
    }
    player_set_tilt_pose(g, pose_bank);
}

/* ply_DownOnHangSurface, SKATE 1000:1599 */
static bool down_on_hang_surface(game_t *g)
{
    return g->keys.down[SC_DOWN] && (terrain_surface_at(g, ply(g)->x, ply(g)->y) & TER_HANG) != 0 &&
           g->weapon_cooldown == 0;
}

/* ply_GrabHangSurfaceAbove, SKATE 1000:15d1 */
void player_grab(game_t *g)
{
    player_t *p = ply(g);
    bool riding =
        p->state == PS_AIR_RIGHT || p->state == PS_AIR_LEFT || p->state == PS_RIDE_RIGHT || p->state == PS_RIDE_LEFT;

    if (player_grab_held(g) && riding && p->vy >= 0 &&
        (terrain_surface_at(g, p->facing + p->x, p->y - 58) & TER_HANG) != 0) {
        p->state = PS_HANG;
        p->pose = (int16_t)((p->facing < 0) * 2 + 0x27);
        p->y = (int16_t)(p->y - 58);
        g->origin_y -= 58; /* from the feet to the hands: no motion */
        p->y2 = p->y;
        p->x = (int16_t)(p->facing + p->x);
    }
}

static void free_move(game_t *g)
{
    player_t *p = ply(g);

    if (g->keys.down[SC_UP]) {
        p->y = (int16_t)(p->y - 16);
        p->y2 = (int16_t)(p->y2 - 16);
    } else if (g->keys.down[SC_DOWN]) {
        p->y = (int16_t)(p->y + 16);
        p->y2 = (int16_t)(p->y2 + 16);
    } else if (g->keys.down[SC_LEFT]) {
        p->x = (int16_t)(p->x - 16);
    } else if (g->keys.down[SC_RIGHT]) {
        p->x = (int16_t)(p->x + 16);
    }
}

static void killed(game_t *g)
{
    player_t *p = ply(g);

    g->weapon_cooldown = 0;
    p->x = (int16_t)(p->x + p->vx);
    p->y = (int16_t)(p->y + p->vy);
    p->vy = (int16_t)(p->vy + 2);
    if (p->vx > 0) {
        p->vx = (int16_t)(p->vx - g->page); /* every other frame: the page decides */
    } else if (p->vx < 0) {
        p->vx = (int16_t)(p->vx + g->page);
    }
}

void player_steer_in_air(game_t *g, int dir)
{
    player_t *p = ply(g);

    p->vx = (int16_t)(g->keys.down[dir > 0 ? SC_RIGHT : SC_LEFT] ? 8 * dir : 0);
}

bool player_can_fly_on(game_t *g, int dir)
{
    const player_t *p = ply(g);

    return p->vx != 0 && collision_column_is_free(g, p->x + 24 * dir, p->y2 - 8, p->y2, p->y2) &&
           collision_column_is_free(g, p->x + 8 * dir, p->y - 8, p->y, p->y) &&
           terrain_can_step(g, p->x, p->x + 8 * dir, p->y) &&
           terrain_can_step(g, p->x + 16 * dir, p->x + 24 * dir, p->y2);
}

void player_land(game_t *g, int dir)
{
    player_t *p = ply(g);

    p->state = dir > 0 ? PS_RIDE_RIGHT : PS_RIDE_LEFT;
    g->event = SND_LAND;
    if (p->vy > 24) {
        player_hurt(g, HIT_KILL);
    }
}

void player_turn_in_air(game_t *g, int dir)
{
    player_t *p = ply(g);

    p->state = dir > 0 ? PS_AIR_LEFT : PS_AIR_RIGHT;
    p->vx = (int16_t)(-8 * dir);
    p->facing = (int8_t)(-8 * dir);
    p->x = (int16_t)(p->x + 8 * dir);
    g->origin_x = (int16_t)(g->origin_x + AIR_TURN_ORIGIN * dir);
    p->pose = dir > 0 ? 0x21 : 0x10;
    p->y2 = (int16_t)(p->y - 16);
}

/* In the air; dir 1 facing right, -1 left. */
static void air(game_t *g, int dir)
{
    player_t *p = ply(g);

    player_steer_in_air(g, dir);
    if (player_can_fly_on(g, dir)) {
        p->x = (int16_t)(p->x + 8 * dir);
    }
    apply_gravity(g, dir > 0 ? 0 : 0x11, 16 * dir);
    if (g->landed) {
        player_land(g, dir);
    } else if (g->keys.down[dir > 0 ? SC_LEFT : SC_RIGHT]) {
        player_turn_in_air(g, dir);
    }
}

static void jump(game_t *g, int dir)
{
    player_t *p = ply(g);

    p->state = dir > 0 ? PS_AIR_RIGHT : PS_AIR_LEFT;
    p->y2 = (int16_t)(p->y2 - 12);
    player_set_tilt_pose(g, dir > 0 ? 0 : 0x11);
    p->vy = -14;
}

void player_ride_keys(game_t *g, int dir)
{
    player_t *p = ply(g);
    bool right = dir > 0;

    if (player_jump_held(g)) {
        jump(g, dir);
    } else if (right && (g->keys.down[SC_LEFT] || g->keys.down[SC_HOME] || g->keys.down[SC_END])) {
        p->state = PS_TURN_TO_LEFT;
    } else if (!right && (g->keys.down[SC_RIGHT] || g->keys.down[SC_PGUP] || g->keys.down[SC_PGDN])) {
        p->state = PS_TURN_TO_RIGHT;
    } else if (down_on_hang_surface(g)) {
        p->state = PS_GRAB_DOWN;
    }
}

bool player_roll(game_t *g, int dir)
{
    player_t *p = ply(g);
    bool right = dir > 0;
    int bank = right ? 0 : 0x11;

    p->vx = (int16_t)(g->keys.down[right ? SC_RIGHT : SC_LEFT] ? 8 * dir : 0);
    if (collision_column_is_free(g, p->x + 24 * dir, p->y2 - 8, p->y2, p->y2 - 8) &&
        collision_column_is_free(g, p->x + 8 * dir, p->y - 8, p->y, p->y - 8)) {
        p->x = (int16_t)(p->x + p->vx);
    }
    p->front_in_air = collision_snap_to_ground(g, p->x + 16 * dir, &p->y2, 1);
    p->back_in_air = collision_snap_to_ground(g, p->x, &p->y, 2);
    if (p->front_in_air) {
        p->y2 = (int16_t)(p->y2 + p->y - p->y_at_frame);
    }
    player_set_tilt_pose(g, bank);

    if (p->front_in_air && p->back_in_air) {
        p->vx = (int16_t)(8 * dir);
        p->state = right ? PS_AIR_RIGHT : PS_AIR_LEFT;
        p->vy = (int16_t)(p->y_at_frame - p->y_prev_frame - 2);
        p->y = (int16_t)(p->y + p->vy);
        p->y2 = (int16_t)(p->y2 + p->vy);
    } else if (p->back_in_air && p->y - p->y2 == 16) {
        p->vx = (int16_t)(8 * dir);
        p->vy = 0;
        p->state = right ? PS_AIR_RIGHT : PS_AIR_LEFT;
        p->y2 = (int16_t)(p->y - 14);
    }

    return !p->back_in_air;
}

/* On the ground; dir 1 facing right, -1 left. */
static void ride(game_t *g, int dir)
{
    if (player_roll(g, dir)) {
        player_ride_keys(g, dir);
    }
}

static void turn_to_left(game_t *g)
{
    player_t *p = ply(g);

    if (g->keys.down[SC_RIGHT]) {
        p->state = PS_TURN_TO_RIGHT;
    } else if (down_on_hang_surface(g)) {
        p->state = PS_GRAB_DOWN;
    } else {
        p->facing = -8;
        if (p->pose == 0x21) {
            p->state = PS_RIDE_LEFT;
        } else if (p->pose == 0x10) {
            p->pose = 0x22;
        } else if (p->pose < 0x22 || p->pose > 0x24) {
            p->pose = 0x10;
        } else if (p->pose == 0x24) {
            p->pose = 0x21;
            p->y2 = (int16_t)(p->y - 16);
            p->state = PS_RIDE_LEFT;
        } else {
            p->pose++;
        }
    }
}

static void turn_to_right(game_t *g)
{
    player_t *p = ply(g);

    if (g->keys.down[SC_LEFT]) {
        p->state = PS_TURN_TO_LEFT;
    } else if (down_on_hang_surface(g)) {
        p->state = PS_GRAB_DOWN;
    } else {
        p->facing = 8;
        if (p->pose == 0x10) {
            p->state = PS_RIDE_RIGHT;
        } else if (p->pose == 0x21) {
            p->pose = 0x24;
        } else if (p->pose < 0x22 || p->pose > 0x24) {
            p->pose = 0x21;
        } else if (p->pose == 0x22) {
            p->pose = 0x10;
            p->y2 = (int16_t)(p->y - 16);
            p->state = PS_RIDE_RIGHT;
        } else {
            p->pose--;
        }
    }
}

static void standing(game_t *g)
{
    player_t *p = ply(g);

    if (g->keys.down[SC_RIGHT]) {
        p->pose = 0x23;
        p->state = PS_TURN_TO_RIGHT;
    } else if (g->keys.down[SC_LEFT]) {
        p->pose = 0x23;
        p->state = PS_TURN_TO_LEFT;
    } else if (player_jump_held(g)) {
        p->state = p->facing >= 0 ? PS_AIR_RIGHT : PS_AIR_LEFT;
        p->vy = -14;
        p->pose = p->facing >= 0 ? 0x10 : 0x21;
        p->y2 = (int16_t)(p->y - 16);
    }
    if (down_on_hang_surface(g)) {
        p->state = PS_GRAB_DOWN;
    }
}

static void climb_up(game_t *g)
{
    player_t *p = ply(g);

    if (p->pose < 0x31) {
        p->pose++;
    } else {
        p->pose = 0x2C;
        p->state = PS_STANDING;
    }
}

static void grab_down(game_t *g)
{
    player_t *p = ply(g);
    int pose = p->pose;

    if (pose < 0x21 && pose >= 0x11) {
        p->pose = 0x21;
    } else if (pose == 0x21) {
        p->pose = 0x24;
    } else if (pose == 0x24 || pose == 0x22) { /* the original asks about 0x22 further down: nothing else takes it */
        p->pose = 0x23;
    } else if (pose == 0x23) {
        p->pose = 0x2C;
    } else if (pose < 0x10 && pose >= 0) {
        p->pose = 0x10;
    } else if (pose == 0x10) {
        p->pose = 0x22;
    } else if (pose == 0x2C) {
        p->pose = 0x31;
    } else if (pose > 0x2D) {
        p->pose--;
    } else if (pose == 0x2D) {
        p->pose = 0x2B;
        p->state = PS_HANG;
    }
}

static void hang(game_t *g)
{
    player_t *p = ply(g);

    g->weapon_cooldown = 0;
    if (g->keys.down[SC_UP] && p->pose == 0x2B && (terrain_surface_at(g, p->x, p->y) & TER_GROUND) != 0) {
        p->state = PS_CLIMB_UP;
        p->pose = 0x2D;
    } else if (player_grab_held(g)) {
        if (p->pose == 0x27 || p->pose == 0x29) {
            p->pose++;
        } else {
            p->pose = 0x2B;
        }
    } else if (p->pose == 0x2B) {
        p->pose = (int16_t)((p->facing < 0) * 2 + 0x27 + 1);
    } else if (p->pose == 0x28 || p->pose == 0x2A) {
        p->pose--;
    } else {
        /* let go: 58 pixels down, into the air */
        if (p->facing > 0) {
            p->pose = 8;
            p->state = PS_AIR_RIGHT;
        } else {
            p->pose = 0x19;
            p->state = PS_AIR_LEFT;
        }
        p->vy = 0;
        p->y = (int16_t)(p->y + 58);
        g->origin_y += 58;
        p->y2 = p->y;
        p->x = (int16_t)(p->x - p->facing);
    }
}

static void count_down_weapon(game_t *g)
{
    if (g->weapon_cooldown > 0) {
        g->weapon_cooldown--;
        if (g->weapon_cooldown == 1) {
            weapon_fire(g);
        }
    }
}

void player_update(game_t *g)
{
    player_t *p = ply(g);

    if (p->state == PS_FREE_MOVE) {
        free_move(g); /* no routine ever sets this state */
        count_down_weapon(g);
        return;
    }

    bool in_steps = quick_is_running(g); /* then quick.h has moved the skater already */

    if (!in_steps) {
        p->y_prev_frame = p->y_at_frame;
        p->y_at_frame = p->y;
    }
    if (p->vx != 0 && p->state != PS_KILLED && p->state != PS_HANG && g->detail > 0) {
        spawn_dust_puff(g, p->x + 2, p->y - 4);
        if (g->detail == 2) {
            spawn_dust_puff(g, p->x + 2, p->y - 4);
        }
    }
    if (in_steps) {
        count_down_weapon(g);
        return;
    }
    switch (p->state) {
    case PS_KILLED:
        killed(g);
        break;
    case PS_AIR_RIGHT:
        air(g, 1);
        break;
    case PS_AIR_LEFT:
        air(g, -1);
        break;
    case PS_RIDE_RIGHT:
        ride(g, 1);
        break;
    case PS_RIDE_LEFT:
        ride(g, -1);
        break;
    case PS_TURN_TO_LEFT:
        turn_to_left(g);
        break;
    case PS_TURN_TO_RIGHT:
        turn_to_right(g);
        break;
    case PS_STANDING:
        standing(g);
        break;
    case PS_CLIMB_UP:
        climb_up(g);
        break;
    case PS_GRAB_DOWN:
        grab_down(g);
        break;
    case PS_HANG:
        hang(g);
        break;
    default:
        break;
    }
    player_grab(g);
    count_down_weapon(g);
}

bool player_in_rect(const game_t *g, int x1, int y1, int x2, int y2)
{
    const player_t *p = &g->player;
    return p->x <= x2 && p->x + 24 >= x1 && p->y >= y1 && p->y - 62 <= y2;
}
