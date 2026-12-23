/* small_level.h: a small level with the game's real rules, for tests that play it. */
#ifndef TESTS_SKATE_SMALL_LEVEL_H
#define TESTS_SKATE_SMALL_LEVEL_H

#include <string.h>

#include "skate/game/game.h"

enum {
    FLOOR = 1,
    FLOOR_ROW = 7,
    FLOOR_Y = 123, /* where the skater stands on it */
    START_X = 1080,
    INK = 200,
    PAPER = 20 /* and the floor's columns from here on */
};

static game_t g;
static int chip_writes;

static void count_write(void *context, uint32_t tick, chip_write_t write)
{
    (void)context;
    (void)tick;
    (void)write;
    chip_writes++;
}

static void set_map(int width, int height, int floor_row, uint8_t floor_height)
{
    memset(&g.map, 0, sizeof g.map);
    g.map.width = width;
    g.map.height = height;
    g.tile_attributes[FLOOR].half[0] = g.tile_attributes[FLOOR].half[1] = (uint8_t)(TER_GROUND | floor_height);

    for (int column = 0; column < width; column++) {
        g.map.cells[column * height + floor_row] = FLOOR;
    }
}

/* The skater at rest on the floor of level 1, where a hint is. */
static void start_level(void)
{
    static assets_t assets;
    static songs_t songs;
    static tile_set_t tiles;
    static sprite_t sprite;
    static uint8_t sprite_pixels[TILE_SIZE * TILE_SIZE], paper[TILE_SIZE * TILE_SIZE], floor[TILE_SIZE * TILE_SIZE];

    memset(&g, 0, sizeof g);
    memset(&sprite, 0, sizeof sprite);
    memset(sprite_pixels, INK, sizeof sprite_pixels);
    memset(paper, PAPER, sizeof paper);

    for (int i = 0; i < TILE_SIZE * TILE_SIZE; i++) {
        floor[i] = (uint8_t)(PAPER + i % TILE_SIZE);
    }

    sprite.view.pixels = sprite_pixels;
    sprite.view.stride = sprite.view.width = sprite.view.height = TILE_SIZE;
    sprite.box_w = sprite.box_h = TILE_SIZE;

    for (int i = 0; i < MAX_TILES; i++) {
        tiles.tiles[i] = sprite.view;
        tiles.tiles[i].pixels = i == FLOOR ? floor : paper;
    }

    for (int i = 0; i < SPRITE_SLOTS; i++) {
        g.sprites.slots[i] = &sprite;
    }

    g.assets = &assets;
    g.tile_set = &tiles;
    keys_init(&g.keys);
    render_init(&g.renderer);
    colors_init(&g.colors);
    sound_init(&g.sound, &songs, SOUND_ADLIB, count_write, NULL);
    g.sound.on = true;
    g.quiet = true;
    g.level = 1;
    g.detail = 2;
    g.weapon = 1;
    g.actor_top = 30;
    set_map(80, 30, FLOOR_ROW, 3);
    g.player.state = PS_RIDE_RIGHT;
    g.player.facing = 8;
    g.player.x = START_X;
    g.player.y = g.player.y2 = g.player.y_at_frame = FLOOR_Y;
    g.player.energy = 40;
    g.player.lives = 1;
    g.scr_x = 115;
    g.random_seed = 5;
    chip_writes = 0;
}

#endif
