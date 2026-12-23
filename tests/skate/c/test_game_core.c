/* test_game_core: keys, actor slots, terrain and collision, with hand-made tiles and sprites; the keys a player uses. */
#include <string.h>

#include "skate/game/actor.h"
#include "skate/game/contacts.h"
#include "skate/game/game.h"
#include "skate/game/items.h"
#include "skate/game/keys.h"
#include "skate/game/player.h"
#include "skate/game/terrain.h"
#include "skate/game/weapon.h"
#include "tests/common/check.h"

static game_t g;
static sprite_t sprites[4];

enum {
    MAP_W = 4,
    MAP_H = 4,
    MAP_CELLS = MAP_W * MAP_H
};

/* Tile 1: ground 5 high in both halves. Tile 2: a wall 15 high. Tile 3: ground 0 high on the left only. */
static void start(void)
{
    memset(&g, 0, sizeof g);
    memset(sprites, 0, sizeof sprites);
    g.map.width = MAP_W;
    g.map.height = MAP_H;
    g.tile_attributes[1].half[0] = TER_GROUND | 5;
    g.tile_attributes[1].half[1] = TER_GROUND | 5;
    g.tile_attributes[2].half[0] = TER_WALL | 15;
    g.tile_attributes[2].half[1] = TER_WALL | 15;
    g.tile_attributes[3].half[0] = TER_GROUND;
    g.actor_top = 30;
}

static void put_tile(int column, int row, uint8_t tile)
{
    g.map.cells[column * MAP_H + row] = tile;
}

static void test_keys(void)
{
    keys_t keys;
    keys_init(&keys);
    for (int i = 1; i <= 17; i++) {
        keys_press(&keys, (uint8_t)(i + 1));
    }
    for (int i = 3; i <= 17; i++) {
        CHECK(keys_take(&keys) == i + 1);
    }
    CHECK(!keys_pending(&keys));
    CHECK(keys_take(&keys) == 0);

    static const uint8_t held_only[] = {29, 42, 54, 56, 58, 69, 70};
    for (size_t i = 0; i < sizeof held_only; i++) {
        keys_press(&keys, held_only[i]);
        CHECK(keys.down[held_only[i]]);
        CHECK(!keys_pending(&keys));
    }
    keys_t before = keys;
    keys_press(&keys, 0);
    keys_press(&keys, 101);
    keys_press(&keys, 255);
    keys_release(&keys, 0);
    keys_release(&keys, 200);
    CHECK(memcmp(&before, &keys, sizeof keys) == 0);
    keys_press(&keys, 87);
    CHECK(keys.down[87] && keys_take(&keys) == 87);
    keys_release(&keys, 87);
    CHECK(!keys.down[87]);
    keys_press(&keys, SC_ENTER);
    keys_flush(&keys);
    CHECK(!keys_pending(&keys) && keys.down[SC_ENTER]);
}

static const actor_model_t thing = {1, 100, 50, 2, -3, KIND_STATIC, 1, 2, 0, 0};

static void test_freeing_the_top(void)
{
    start();
    g.actors[31].kind = KIND_STATIC;
    g.actors[40].kind = KIND_STATIC;
    g.actors[40].x = 77;
    g.actor_top = 40;
    actor_free(&g, 40);
    CHECK(g.actor_top == 31);
    CHECK(g.actors[40].kind == KIND_FREE && g.actors[40].x == 77);

    g.actors[31].kind = KIND_FREE;
    g.actors[31].contact = CT_HURT;
    actor_free(&g, 31);
    CHECK(g.actor_top == 29 && g.actors[31].contact == 0);
    actor_free(&g, 29);
    CHECK(g.actor_top == 29);
}

static void test_spawning(void)
{
    start();
    for (int slot = 31; slot <= 33; slot++) {
        g.actors[slot].kind = KIND_STATIC;
    }
    g.actors[34].hp = 99;
    CHECK(actor_find_free(&g, 31, 150) == 34);
    CHECK(actor_spawn(&g, &thing));
    CHECK(g.last_slot == 34 && g.actor_top == 34);
    const actor_t *a = &g.actors[34];
    CHECK(a->x == 100 && a->y == 50 && a->vx == 2 && a->vy == -3 && a->hp == 0 && a->layer == 2);
    for (int slot = 35; slot <= ACTOR_SLOTS; slot++) {
        g.actors[slot].kind = KIND_STATIC;
    }
    CHECK(!actor_spawn(&g, &thing));
    CHECK(g.last_slot == -1);
    CHECK(actor_find_free(&g, 16, 30) == 16);
}

static void test_range_shares_its_bytes(void)
{
    actor_t a;
    memset(&a, 0, sizeof a);
    actor_set_range(&a, -20, 500);
    CHECK(a.count == 236 && a.value == 255 && a.object == 244 && a.unused == 1);
    CHECK(actor_range_min(&a) == -20 && actor_range_max(&a) == 500);
    actor_set_key(&a, 3);
    CHECK(a.object == 3 && a.unused == 0 && a.count == 236 && actor_key(&a) == 3);
}

static void test_append_skips_taken_objects(void)
{
    start();
    g.object_flags[7] = false;
    actor_append(&g, &thing, 5, 2, 7);
    CHECK(g.actor_top == 30);
    g.object_flags[7] = true;
    actor_append(&g, &thing, 5, 2, 7);
    CHECK(g.actor_top == 31 && g.actors[31].hp == 5 && g.actors[31].count == 2 && g.actors[31].object == 7);
    actor_append(&g, &thing, 1, 0, 0);
    CHECK(g.actor_top == 32 && g.actors[32].object == 0);
}

static void test_slopes(void)
{
    start();
    put_tile(0, 1, 1); /* ground 5 high: things rest at y 16 + 14 - 5 = 25 */
    int16_t y = 25;
    CHECK(!collision_snap_to_ground(&g, 8, &y, 0) && y == 25);
    for (int below = 1; below <= 8; below++) {
        y = (int16_t)(25 + below);
        CHECK(!collision_snap_to_ground(&g, 8, &y, 0) && y == 25);
        y = (int16_t)(25 - below);
        CHECK(!collision_snap_to_ground(&g, 8, &y, 0) && y == 25);
    }
    y = 34;
    CHECK(collision_snap_to_ground(&g, 8, &y, 1) && y == 36);
    y = 34;
    CHECK(collision_snap_to_ground(&g, 8, &y, 2) && y == 42);
    y = 34;
    CHECK(collision_snap_to_ground(&g, 8, &y, 0) && y == 42);
    g.player.front_in_air = true;
    y = 34;
    CHECK(collision_snap_to_ground(&g, 8, &y, 2) && y == 34);

    /* falling: 3 pixels above the ground, at most 3; from far above, at most 16 */
    CHECK(collision_fall_distance(&g, TER_GROUND, 16, 8, 21) == 4 && g.landed);
    g.landed = false;
    CHECK(collision_fall_distance(&g, TER_GROUND, 40, 8, -40) == 16 && !g.landed);
    CHECK(collision_fall_distance(&g, TER_WALL, 16, 8, 21) == 16 && !g.landed);
}

static void test_walls_and_steps(void)
{
    start();
    put_tile(1, 1, 2);
    terrain_t t = terrain_at(&g, 20, 20);
    CHECK(t.kind == TER_WALL && t.height == 15);
    CHECK(collision_column_is_free(&g, 8, 0, 31, 20));
    CHECK(!collision_column_is_free(&g, 20, 0, 31, 20));
    CHECK(!collision_column_is_free(&g, -1, 0, 31, 20));
    CHECK(!collision_column_is_free(&g, MAP_W * 16, 0, 31, 20));

    start();
    put_tile(0, 2, 3); /* ground 0 high at x 0 to 7 */
    put_tile(1, 2, 1); /* ground 5 high at x 24 */
    CHECK(!terrain_can_step(&g, 2, 24, 44));
    CHECK(terrain_can_step(&g, 2, 56, 44)); /* no ground at x2 */
    CHECK(terrain_can_step(&g, 40, 24, 44)); /* none at x1 */
}

static void test_outside_the_map(void)
{
    start();
    put_tile(0, 0, 1);
    static const int places[][2] = {{-1, 0}, {0, -16}, {MAP_W * 16, 0}, {0, MAP_H * 16}};
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        terrain_t t = terrain_at(&g, places[i][0], places[i][1]);
        CHECK(t.kind == 0 && t.height == 0);
    }
    /* past the map but inside its array: what an earlier map left there */
    g.map.cells[MAP_CELLS] = 1;
    CHECK(terrain_surface_at(&g, MAP_W * 16 + 3, 9) == TER_GROUND && g.outside_lookups == 0);
    CHECK(terrain_surface_at(&g, 3, -40) == 0 && g.outside_lookups == 1);
    CHECK(terrain_surface_at(&g, -8, 9) == 0 && g.outside_lookups == 2);
    CHECK(terrain_surface_at(&g, 3, 9) == TER_GROUND && g.outside_lookups == 2);
    CHECK(terrain_surface_at(&g, 3, 8) == 0);
}

static void test_edited_art_changes_no_rule(void)
{
    int results[2][3];
    for (int edited = 0; edited < 2; edited++) {
        start();
        sprites[1].box_w = 32;
        sprites[1].box_h = 16;
        sprites[1].dx = -4;
        sprites[1].view.width = edited ? 128 : 32;
        sprites[1].view.height = edited ? 64 : 16;
        g.sprites.slots[1] = &sprites[1];
        g.map.width = 20;
        actor_model_t platform = {1, 100, 60, 0, 0, KIND_STATIC, 0, 2, 0, TER_GROUND | TER_WALL};
        actor_append(&g, &platform, 0, 0, 0);
        results[edited][0] = collision_fall_distance(&g, TER_GROUND, 16, 120, 50);
        results[edited][1] = collision_fall_distance(&g, TER_GROUND, 16, 126, 50);
        results[edited][2] = collision_column_is_free(&g, 120, 50, 70, 0);
    }
    CHECK(results[0][0] == 9 && results[0][1] == 16 && results[0][2] == 0);
    CHECK(memcmp(results[0], results[1], sizeof results[0]) == 0);
    CHECK(sprite_box(&g, 1).w == 32 && sprite_box(&g, 2).w == 0 && sprite_box(&g, 500).w == 0);
}

/* The player after one update in the state given, on the ground, with the key held. */
static player_t one_update(player_state_t state, int16_t pose, uint8_t key)
{
    start();
    g.map.width = 20;
    for (int column = 0; column < 20; column++) {
        put_tile(column, 2, 1);
    }
    g.player.state = state;
    g.player.pose = pose;
    g.player.facing = 8;
    g.player.x = 48;
    g.player.y = 41; /* on the ground of row 2 */
    g.player.y2 = 41;
    if (key != 0) {
        keys_press(&g.keys, key);
    }
    player_update(&g);
    return g.player;
}

/* Design 7.3: in a level, Z does what Ins does (jump) and X what number-pad 5 does (grab). */
static void test_z_jumps_and_x_grabs(void)
{
    player_t still = one_update(PS_STANDING, 0x23, 0);
    player_t ins = one_update(PS_STANDING, 0x23, SC_INS);
    player_t z = one_update(PS_STANDING, 0x23, SC_Z);
    CHECK(still.state == PS_STANDING && ins.state == PS_AIR_RIGHT && ins.vy == -14);
    CHECK(memcmp(&ins, &z, sizeof ins) == 0);

    still = one_update(PS_RIDE_RIGHT, 0x10, 0);
    ins = one_update(PS_RIDE_RIGHT, 0x10, SC_INS);
    z = one_update(PS_RIDE_RIGHT, 0x10, SC_Z);
    CHECK(still.state == PS_RIDE_RIGHT && ins.state == PS_AIR_RIGHT && ins.vy == -14);
    CHECK(memcmp(&ins, &z, sizeof ins) == 0);

    still = one_update(PS_HANG, 0x27, 0);
    player_t pad5 = one_update(PS_HANG, 0x27, SC_PAD5);
    player_t x = one_update(PS_HANG, 0x27, SC_X);
    CHECK(still.pose != 0x28 && pad5.pose == 0x28);
    CHECK(memcmp(&pad5, &x, sizeof pad5) == 0);
}

/* Every new thing gets a serial of its own, and keeps it when it changes its place in the array. */
static void test_serials(void)
{
    start();
    g.map.width = 20;
    CHECK(actor_spawn(&g, &thing));
    uint32_t first = g.actors[31].serial;
    CHECK(first >= FIRST_SERIAL);
    actor_append(&g, &thing, 1, 0, 0);
    CHECK(g.actors[32].serial == first + 1);
    actor_spawn_low(&g, &thing, 1, 1);
    CHECK(g.actors[16].serial == first + 2);
    weapon_spawn_at_player(&g, KIND_PLAYER_SHOT, 0, 1, 0, 0, 16, 0, 1, 1, 1);
    CHECK(g.actors[1].serial == first + 3);
    actor_free(&g, 32);
    CHECK(actor_spawn(&g, &thing) && g.last_slot == 32 && g.actors[32].serial == first + 4);

    start();
    g.player.state = PS_RIDE_RIGHT;
    g.player.vx = 8;
    g.detail = 2;
    g.map.width = 20;
    player_update(&g);
    CHECK(g.puff_count == 2 && g.puffs[0].serial >= FIRST_SERIAL && g.puffs[1].serial == g.puffs[0].serial + 1);
}

static void test_a_protector_keeps_its_serial(void)
{
    static const actor_model_t protector = {1, 100, 60, 0, 0, KIND_STATIC, 0, 2, 0, CT_PROTECTOR};

    start();
    sprites[1].box_w = 32;
    sprites[1].box_h = 32;
    g.sprites.slots[1] = &sprites[1];
    g.player.pose = 1;
    g.player.x = 100;
    g.player.y = 80;
    CHECK(actor_spawn(&g, &protector));
    uint32_t serial = g.actors[31].serial;
    contacts_check(&g);
    CHECK(g.actors[16].kind == KIND_PROTECTOR && g.actors[16].serial == serial && g.actors[31].kind == KIND_FREE);
}

/* Level 2's key goes to slot 31, through slot 150: what is left there is nobody's. */
static void test_the_key_swaps_serials(void)
{
    start();
    g.level = 2;
    g.player.x = 760;
    g.player.y = 200;
    CHECK(actor_spawn(&g, &thing));
    uint32_t door = g.actors[31].serial;
    g.hud_slots[1] = ITEM_KEY_L2;
    items_use(&g, 1);
    CHECK(g.actors[31].kind == KIND_THROWN && g.actors[32].serial == door && g.actors[31].serial > door);
    CHECK(g.actors[150].serial > g.actors[31].serial);
}

/* Where the player's place jumps without a motion: see picture.h. */
static void test_origins(void)
{
    for (int dir = 1; dir >= -1; dir -= 2) { /* high above the ground */
        start();
        g.player.state = dir > 0 ? PS_AIR_RIGHT : PS_AIR_LEFT;
        g.player.facing = (int8_t)(8 * dir);
        g.player.x = 32;
        g.player.y = g.player.y2 = 20;
        keys_press(&g.keys, dir > 0 ? SC_LEFT : SC_RIGHT);
        player_update(&g);
        CHECK(g.player.state == (dir > 0 ? PS_AIR_LEFT : PS_AIR_RIGHT) && g.player.x == 32 + 8 * dir);
        CHECK(g.origin_x == 14 * dir && g.origin_y == 0);
    }

    player_t dropped = one_update(PS_HANG, 0x27, 0);
    CHECK(dropped.state == PS_AIR_RIGHT && dropped.y == 41 + 58);
    CHECK(g.origin_x == 0 && g.origin_y == 58);

    (void)one_update(PS_RIDE_RIGHT, 0x10, 0);
    CHECK(g.origin_x == 0 && g.origin_y == 0);
    start();
    g.tile_attributes[4].half[0] = g.tile_attributes[4].half[1] = TER_HANG | 15;
    put_tile(2, 0, 4); /* to hang from, at the top of the map */
    g.player.state = PS_AIR_RIGHT;
    g.player.facing = 8;
    g.player.vy = -2;
    g.player.x = 32;
    g.player.y = g.player.y2 = 57;
    keys_press(&g.keys, SC_X);
    player_update(&g);
    CHECK(g.player.state == PS_HANG && g.player.x == 40 && g.player.y == 57 - 58);
    CHECK(g.origin_x == 0 && g.origin_y == -58);
}

int main(void)
{
    test_keys();
    test_freeing_the_top();
    test_spawning();
    test_range_shares_its_bytes();
    test_append_skips_taken_objects();
    test_slopes();
    test_walls_and_steps();
    test_outside_the_map();
    test_edited_art_changes_no_rule();
    test_z_jumps_and_x_grabs();
    test_serials();
    test_a_protector_keeps_its_serial();
    test_the_key_swaps_serials();
    test_origins();
    return check_result();
}
