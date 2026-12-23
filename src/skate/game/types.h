/* types.h: the names the original gives its numbers, and an actor. */
#ifndef SKATE_GAME_TYPES_H
#define SKATE_GAME_TYPES_H

#include <stdint.h>

typedef enum actor_kind {
    KIND_FREE = 0,
    KIND_STATIC = 1,
    KIND_FALLING = 2,
    KIND_BOUNCER = 3,
    KIND_WRAPPER = 4,
    KIND_ROLLER = 5,
    KIND_ROLLER_2 = 6,
    KIND_HOMER = 7,
    KIND_WALKER = 8,
    KIND_TURRET = 9,
    KIND_TURRET_UP = 10,
    KIND_BOMBER = 11,
    KIND_AMBUSHER = 12,
    KIND_DIVER = 13,
    KIND_LUNGER = 14,
    KIND_HOMER_2 = 15,
    KIND_STAMPER = 16,
    KIND_JUMPER = 17,
    KIND_BOSS = 18,
    KIND_CRAWLER = 19,
    KIND_BREAKABLE = 20,
    KIND_CHARGER = 21,
    KIND_ARENA_JUMPER = 22,
    KIND_CYCLER = 23,
    KIND_FINAL_FLYER = 24,
    KIND_PATROLLER = 25,
    KIND_DYING = 26,
    KIND_ONE_SHOT = 27,
    KIND_PROTECTOR = 28,
    KIND_PLAYER_SHOT = 29,
    KIND_TIMER = 31,
    KIND_SPARK = 32,
    KIND_PROJECTILE = 33,
    KIND_THROWN = 34
} actor_kind_t;

/* What touching an actor does. */
typedef enum contact {
    CT_NONE = 0,
    CT_KILL = 1,
    CT_HURT_ONCE = 2,
    CT_HURT = 3,
    CT_ITEM = 5,
    CT_POINTS = 7,
    CT_WEAPON = 8,
    CT_PROTECTOR = 9,
    CT_ENERGY = 10
} contact_t;

/* The terrain bits of a tile half, above its height; an actor's contact uses TER_GROUND and TER_WALL too. */
typedef enum terrain_bits {
    TER_GROUND = 0x10,
    TER_HANG = 0x20,
    TER_HAZARD = 0x40,
    TER_WALL = 0x80
} terrain_bits_t;

typedef enum player_state {
    PS_RIDE_LEFT = 0,
    PS_TURN_TO_RIGHT = 1,
    PS_AIR_LEFT = 2,
    PS_RIDE_RIGHT = 3,
    PS_TURN_TO_LEFT = 4,
    PS_AIR_RIGHT = 5,
    PS_HANG = 6,
    PS_CLIMB_UP = 7,
    PS_GRAB_DOWN = 8,
    PS_KILLED = 9,
    PS_STANDING = 10,
    PS_FREE_MOVE = 11
} player_state_t;

typedef enum hit {
    HIT_KILL = 1,
    HIT_HURT = 2,
    HIT_SPLASH = 4
} hit_t;

/* Items are their sprites. A key belongs to one level. */
typedef enum item {
    ITEM_KEY_L2 = 0x52,
    ITEM_KEY_L1 = 0x53,
    ITEM_KEY_L5 = 0x54,
    ITEM_KEY_L3 = 0x56,
    ITEM_BLAST_8 = 0x7B,
    ITEM_BLAST_7 = 0x7C
} item_t;

/* A menu choice, or how a level ended. */
typedef enum game_result {
    RES_NONE = 0,
    RES_PLAY = 1,
    RES_HISCORES = 2,
    RES_TRAINING = 3,
    RES_NEXT_LEVEL = 4,
    RES_LIFE_LOST = 5,
    RES_WON = 6,
    RES_GAME_OVER = 7,
    RES_EXIT = 8
} game_result_t;

typedef enum sound_effect {
    SND_NONE = -1,
    SND_FIRE = 0,
    SND_HIT = 1,
    SND_POINTS = 2,
    SND_SPLASH = 3,
    SND_LAND = 4,
    SND_FLYER = 5,
    SND_HURT = 6,
    SND_KILLED = 7,
    SND_KEY_L2 = 8,
    SND_KEY_L1 = 9,
    SND_BLAST = 10,
    SND_BOSS_SHOT = 11,
    SND_ENERGY = 12,
    SND_WALL = 13,
    SND_ITEM = 14,
    SND_KEY_L3 = 15,
    SND_KEY_L5 = 16
} sound_effect_t;

/* Drops of spawn_debris besides the level numbers 1 to 6. */
enum {
    DROP_BOSS = 40,
    DROP_CHARGER = 50
};

enum {
    ACTOR_SLOTS = 150, /* numbered from 1, as in the original: slots 31 to 33 have their own uses */
    OBJECT_FLAGS = 100 /* numbered from 1 */
};

/* eng_TActor, 28 bytes in the original, whose order this keeps. The last four bytes are also a range (a wrapper's
 * or a patroller's), or a thrown key's number in the last two: see actor_range_min and actor_key. */
typedef struct actor {
    int16_t x, y;       /* in the map */
    int16_t vx, vy;     /* a frame */
    int16_t aux1, aux2; /* each kind its own way */
    int16_t sprite;     /* the first frame's slot in the sprite table */
    int16_t frame;      /* added to sprite */
    int8_t direction;   /* < 0: drawn mirrored */
    int16_t hp;         /* hit points, or a shot's power */
    uint8_t state;
    uint8_t vulnerability; /* shots: 0 pass, 1 are absorbed, 2 do damage */
    uint8_t layer;         /* 0 hidden, 1 behind the map, 2 behind the player, 3 in front */
    int8_t kind;           /* actor_kind_t */
    uint8_t contact;       /* contact_t, or TER_GROUND and TER_WALL */
    uint8_t count;         /* frames left, or the animation's length */
    uint8_t value;         /* points; the hit a protector blocks */
    uint8_t object;        /* lvl_ObjFlag's index; 0: none */
    uint8_t unused;
    uint32_t serial; /* not the original's: which thing this is, for smooth motion; see game_new_serial */
} actor_t;

#endif
