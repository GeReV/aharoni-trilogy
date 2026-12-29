/* island.h: an island and what stands on it, as the original stores them. */
#ifndef ISLE_RENDER_ISLAND_H
#define ISLE_RENDER_ISLAND_H

#include <stdbool.h>
#include <stdint.h>

#include "isle/render/sheets.h"

/* What an object is. Those from KIND_HOME on are buildings, but for the last, which is only in menus. */
typedef enum object_kind {
    KIND_GONE = 0,
    KIND_HIDDEN = 2,
    KIND_UNCLAIMED = 3,
    KIND_FREE = 4,
    KIND_RUBBLE = 5,
    KIND_DYING = 6,
    KIND_MOVING = 7,
    KIND_PARTICLE = 8,
    KIND_MISSILE = 9,
    KIND_FIRE_BALL = 10,
    KIND_TIMED = 11,
    KIND_BLAST = 13,
    KIND_SHIP = 14,
    KIND_SITE = 17,
    KIND_PEASANT = 18,
    KIND_MONK = 19,
    KIND_SWORDSMEN = 20,
    KIND_CAVALRY = 21,
    KIND_ARCHER = 22,
    KIND_NINJA = 23,
    KIND_ELEPHANT = 24,
    KIND_RAM = 25,
    KIND_SPY = 26,
    KIND_HOME = 27,
    KIND_MONASTERY = 28,
    KIND_KNIGHTS = 29,
    KIND_ARCHERS = 30,
    KIND_SECRET = 31,
    KIND_STABLES = 32,
    KIND_TOWER = 33,
    KIND_STATUE = 34,
    KIND_TEMPLE = 35,
    KIND_WIND_MILL = 36,
    KIND_OIL = 37,
    KIND_HEALING = 38,
    KIND_CASTLE = 39,
    KIND_FORTRESS = 40,
    KIND_LONG_BOW = 41
} object_kind_t;

typedef enum object_order {
    ORDER_NONE,
    ORDER_BUILD,
    ORDER_WORK,
    ORDER_ATTACK,
    ORDER_DEFEND,
    ORDER_FOLLOW,
    ORDER_GO,
    ORDER_GO_TO,
    ORDER_TRAIN,
    ORDER_PRAY,
    ORDER_GO_SETTLE,
    ORDER_WAIT_ATTACK
} object_order_t;

/* What an object is doing. */
typedef enum object_mode {
    MODE_BUZZER = 0,
    MODE_SHIP_REAR = 2,
    MODE_SAIL_IN = 3,
    MODE_LANDING = 4,
    MODE_SAIL_OUT = 5,
    MODE_ORDER_DONE = 6,
    MODE_READY = 7,
    MODE_PUFF = 8,
    MODE_INSIDE = 9,
    MODE_BUILDING = 11,
    MODE_FIGHTING = 12,
    MODE_STRIKING = 13,
    MODE_SHOOTING = 14,
    MODE_HARVEST = 15,
    MODE_DUCH = 16,
    MODE_OBSTACLE = 17
} object_mode_t;

enum {
    OWNER_PLAYER = 0,
    OWNER_COMPUTER = 1,
    OWNER_NOBODY = 5,
    OBJECT_EXTRA_SIZE = 16,
    SIDE_KINDS = 19
};

/* Bytes 26 to 41 of the original's record, which hold other fields for each kind. What is written by one name is read by
 * another, leftovers included. Little-endian, like every machine this is built for. */
typedef union object_extra {
    uint8_t bytes[OBJECT_EXTRA_SIZE];

    struct {
        int16_t resident, follow, work_left, site_or_shot, opponent, post_x, post_y, turn_dir;
    } unit;

    /* The words begin at odd places: extra_word and extra_set_word. */
    struct {
        int8_t real_kind; /* the kind it is when finished or claimed */
        uint8_t next_stage[2]; /* turns for each stage of building; 0 when finished */
        uint8_t site_timer[2], occupants[2], capacity[2];
        uint8_t reach[2]; /* how far a tower shoots */
    } building;

    struct {
        uint8_t same[5];
        int8_t to_train;
    } training;

    struct {
        int16_t spare, height;
    } air;
} object_extra_t;

typedef char object_extra_is_16_bytes_t[sizeof(object_extra_t) == OBJECT_EXTRA_SIZE ? 1 : -1];

/* What the game can go on with, in an island's file and in a saved game. The numbers of kinds and modes have gaps. */
bool object_kind_exists(int kind);
bool object_mode_exists(int mode);

/* Ships, sites, units and buildings are always one side's, and are drawn with its flag or fight for it. */
bool object_owner_fits(int kind, int owner);

/* How many pictures there are for this kind to choose from. */
int object_picture_limit(int kind);

/* Kinds that are not drawn hold leftovers, and any picture fits them. */
bool object_picture_fits(int kind, int picture);

int16_t extra_word(const uint8_t bytes[2]);
void extra_set_word(uint8_t bytes[2], int16_t value);

/* A unit, a building or site, or an effect. eng TObject */
typedef struct object {
    int16_t x, y; /* in pixels of the map; y is the foot */
    uint8_t owner; /* OWNER_... */
    int8_t kind; /* object_kind_t */
    int8_t order; /* object_order_t */
    int16_t step_x, step_y, dest_x, dest_y;
    uint8_t mode; /* object_mode_t */
    int16_t image; /* the first of its images */
    int16_t frame; /* the one on display, counted from there */
    bool building;
    int8_t facing; /* -1: left, drawn mirrored */
    int16_t full_hp, hp;
    object_extra_t extra;
    int16_t strength;
} object_t;

/* eng TSide */
typedef struct side {
    int16_t grow_limit; /* turns between two peasants of one home */
    int16_t home_x, home_y;
    int16_t count[SIDE_KINDS]; /* objects of the kinds from KIND_PEASANT on */
} side_t;

typedef struct tile_map {
    int width, height;
    uint8_t cells[MAX_MAP_CELLS]; /* column by column, as in the original */
} tile_map_t;

typedef struct island {
    tile_map_t map;
    int object_count;
    object_t objects[MAX_OBJECTS + 1]; /* from 1 on, as other objects name them */
    side_t sides[2];
} island_t;

#endif
