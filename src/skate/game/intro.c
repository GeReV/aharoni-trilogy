#include "skate/game/intro.h"

#include <string.h>

#include "common/random.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    SONG_BANK_INTRO = 0x1BCC2,
    STILL_FRAMES = 45,
    CREDITS_END_Y = 560
};

/* scn_Obj: X, Y, VX, VY, DivY, DivX, Spr, State. 0 is not used. */
static const scene_object_t initial_objects[SCENE_OBJECTS + 1] = {
    {0, 0, 0, 0, 0, 0, 0, 0},       {150, 350, 0, 0, 2, 2, 126, 1}, {30, 400, 0, 0, 2, 2, 126, 1},
    {120, 250, 0, 0, 4, 2, 127, 1}, {80, 300, 0, 0, 4, 2, 127, 1},  {180, 230, 0, 0, 6, 2, 128, 1},
    {240, 250, 0, 0, 6, 2, 128, 1}, {40, 240, 0, 0, 8, 2, 129, 1},  {162, 260, 0, 0, 8, 2, 129, 1},
    {80, 230, 0, 0, 8, 2, 129, 1},  {40, 192, 0, 0, 16, 2, 130, 1}, {80, 50, 0, 0, 0, 0, 131, 2},
};

void intro_init_objects(game_t *g)
{
    memcpy(g->scene, initial_objects, sizeof g->scene);
}

static void draw_object(game_t *g, const scene_object_t *o)
{
    const sprite_t *s = game_sprite(g, o->sprite);
    if (s == NULL) {
        return;
    }
    if (o->state == 1) {
        render_sprite_behind(&g->renderer, s, o->x, o->y, o->div_x, o->div_y, game_camera(g));
    } else {
        render_sprite(&g->renderer, s, o->x, o->y, game_camera(g));
    }
}

/* scn_DrawFrame, SKATE 19c7:003b */
static void draw_frame(game_t *g)
{
    g->page = (uint8_t)(1 - g->page);
    render_set_draw_page(&g->renderer, g->page);
    render_tile_map(&g->renderer, g->tile_set, &g->map, game_camera(g));

    if (keys_pending(&g->keys)) {
        g->last_scan = wait_key(g);
        g->intro_key_hit = g->last_scan == SC_ESC ? 2 : 1;
    }
    for (uint8_t state = 1; state <= 3; state++) {
        for (int i = 1; i <= SCENE_OBJECTS; i++) {
            if (g->scene[i].state == state) {
                draw_object(g, &g->scene[i]);
            }
        }
    }
}

/* scn_IntroStill, SKATE 19c7:077f */
static void still(game_t *g)
{
    g->scr_x = 0;
    g->scr_y = 0;
    colors_set(&g->colors, 1, 0, 0, 0);
    draw_frame(g);
    wait_show_page(g);
    wait_frames_or_key(g, STILL_FRAMES);
}

/* scn_IntroCredits, SKATE 19c7:01a9 */
static void credits(game_t *g)
{
    g->scr_x = 0;
    g->scr_y = -16;
    colors_set(&g->colors, 0xF2, 40, 40, 45);
    colors_set(&g->colors, 0xF3, 33, 33, 38);
    colors_set(&g->colors, 0xF4, 26, 26, 31);
    colors_set(&g->colors, 0xF5, 15, 15, 20);

    do {
        g->scr_y += 16;
        draw_frame(g);
        wait_show_page(g);
        if (g->scr_y <= 120) {
            colors_set(&g->colors, 1, 0, 0, (uint8_t)(63 * g->scr_y / 120));
        }
    } while (g->scr_y < CREDITS_END_Y && !keys_pending(&g->keys));

    if (g->scr_y < CREDITS_END_Y) {
        return;
    }
    do {
        draw_frame(g);
        uint16_t clock = g->sound.song_ticks;
        g->font = 0;
        if (clock >= 200 && clock < 1200) {
            text_draw_c(g, 140, 80, ":\x85\x81\x9A\x8B"); /* logical 'כתבו:', Written by: */
        }
        g->font = 1;
        if (clock >= 200 && clock < 700) {
            text_draw_c(g, 94, 90,
                        "\x89\x90\x85\x98\x84\x80 \x89\x83\x85\x80"); /* logical 'אודי אהרוני', Udi Aharoni */
        }
        if (clock > 800 && clock < 1200) {
            text_draw_c(g, 94, 90,
                        "\x89\x90\x85\x98\x84\x80 \x8C\x81\x85\x89"); /* logical 'יובל אהרוני', Yuval Aharoni */
        }
        wait_show_page(g);
    } while (g->sound.song_ticks <= 1400 && !keys_pending(&g->keys));
}

/* scn_TileToObject, SKATE 19c7:02d6: two cells of the map become a falling piece. */
static void tile_to_object(game_t *g, int slot, int column, int row)
{
    scene_object_t *o = &g->scene[slot];

    g->map.cells[column * g->map.height + row] = 0;
    g->map.cells[(column + 1) * g->map.height + row] = 0;
    o->x = (int16_t)(column * 16);
    o->y = (int16_t)(row * 16);
    o->sprite = column > 9 ? 132 : 133;
    o->vx = (int16_t)((o->x - 144) / 2);
    if (o->vx < -8) {
        o->vx = -8;
    } else if (o->vx > 8) {
        o->vx = 8;
    }
    o->vy = (int16_t)((o->y - 640) / 4);
    o->state = 3;
}

/* scn_LoosenTiles, SKATE 19c7:03a9: two more pieces of the building fall, from the middle out. */
static void loosen_tiles(game_t *g)
{
    int count = 0;

    for (int row = 35; row <= 46; row++) {
        for (int k = 0; k <= 19; k++) {
            int column = k % 2 == 0 ? k / 2 + 10 : 9 - k / 2;
            uint8_t cell = g->map.cells[column * g->map.height + row];
            if (cell != 1 && cell != 4) {
                continue;
            }
            int i = 3;
            while (i <= SCENE_OBJECTS && g->scene[i].state != 0) {
                i++;
            }
            if (i > SCENE_OBJECTS) {
                continue;
            }
            tile_to_object(g, i, column, row);
            g->scene[i].vy = (int16_t)(random_below(&g->random_seed, 4) + 3);
            g->scene[i].vx = (int16_t)(random_below(&g->random_seed, 5) - 2);
            count++;
            if (count == 2) {
                return;
            }
        }
    }
}

static void place(scene_object_t *o, int x, int y, int sprite)
{
    o->x = (int16_t)x;
    o->y = (int16_t)y;
    o->state = 2;
    o->sprite = (int16_t)sprite;
    o->vx = 0;
    o->vy = 0;
}

/* The burst: the pieces fly, the explosion grows and the skater appears. */
static void burst(game_t *g)
{
    scene_object_t *o = g->scene;

    o[13].x = 144;
    o[13].y = 592;
    o[13].vy = -12;
    o[13].state = 2;
    o[13].div_x = 2;
    o[13].div_y = 2;
    o[13].sprite = 125;
    tile_to_object(g, 14, 9, 38);
    tile_to_object(g, 3, 10, 39);
    tile_to_object(g, 8, 8, 39);
    tile_to_object(g, 4, 9, 40);
    tile_to_object(g, 9, 11, 40);
    tile_to_object(g, 5, 10, 41);
    tile_to_object(g, 10, 8, 41);
    tile_to_object(g, 6, 9, 42);
    tile_to_object(g, 11, 11, 42);
    tile_to_object(g, 7, 10, 43);
    place(&o[1], 160, 608, 136);
    colors_set(&g->colors, 1, 0, 0, 32);

    for (int n = 15; n > 0;) {
        draw_frame(g);
        wait_show_page(g);
        for (int i = 3; i <= 14; i++) {
            o[i].x = (int16_t)(o[i].x + o[i].vx);
            o[i].y = (int16_t)(o[i].y + o[i].vy);
            o[i].vy = (int16_t)(o[i].vy + 2);
        }
        if (o[1].sprite > 134) {
            o[1].y = (int16_t)(o[1].y - 4);
            o[1].sprite--;
            if (o[1].sprite == 134) {
                o[1].x = (int16_t)(o[1].x - 150);
            }
        }
        n--;
        if (n == 12) {
            place(&o[2], 200, 566, 137);
        }
    }
}

/* scn_IntroDebris, SKATE 19c7:04e1 */
static void debris(game_t *g)
{
    scene_object_t *o = g->scene;

    burst(g);
    wait_key(g);
    for (int n = 35; n <= 46; n++) {
        if (n % 2 == 0) {
            g->map.cells[n] = 0; /* column 0, not the building's: as the original */
        }
    }
    int n = 48;
    do {
        draw_frame(g);
        wait_show_page(g);
        colors_set(&g->colors, 1, 0, 0, (uint8_t)(n * 2 / 3));
        if (n > 0) {
            n--;
        }
        for (int i = 1; i <= SCENE_OBJECTS; i++) {
            if (o[i].state == 0) {
                continue;
            }
            o[i].x = (int16_t)(o[i].x + o[i].vx);
            o[i].y = (int16_t)(o[i].y + o[i].vy);
            o[i].vy = (int16_t)(o[i].vy + 2);
            if (o[i].y > 736) {
                o[i].state = 0;
            }
        }
        loosen_tiles(g);
    } while (o[3].state != 0);
}

/* scn_SetRampPalette, SKATE 19c7:07af: the sky of the burst. */
static void set_ramp_palette(game_t *g)
{
    for (int i = 0; i <= 42; i++) {
        int a = (21 - i) * 63 / 21;
        int b = (i - 21) * 63 / 21;
        if (a < 0) {
            a = 0;
        }
        if (b < 0) {
            b = 0;
        }
        colors_set(&g->colors, (uint8_t)(i + 146), (uint8_t)(a / 6 + b / 3), (uint8_t)(a / 6 + b),
                   (uint8_t)(a + b / 3));
    }
}

void intro_play(game_t *g)
{
    bool speaker = g->sound.mode == SOUND_SPEAKER;

    g->font = 1;
    g->intro_key_hit = 0;
    sprite_table_load(&g->sprites, g->assets, SPRITES_INTRO);
    game_load_map(g, MAP_INTRO);
    if (!speaker) {
        sound_load_bank(&g->sound, 0, SONG_BANK_INTRO);
    }
    still(g);
    keys_flush(&g->keys);
    if (!speaker) {
        sound_play_song(&g->sound, 0, 0, true);
    } else {
        sound_start_speaker_music(&g->sound, 0);
    }
    credits(g);
    if (!keys_pending(&g->keys)) {
        set_ramp_palette(g);
        debris(g);
    }
    keys_flush(&g->keys);
    render_fill(&g->renderer, 0, 0, 319, 191, 0);
    wait_palette_level(g, 0, 1, 236);
    g->font = 0;
    if (speaker) {
        sound_stop_speaker_music(&g->sound);
    }
}
