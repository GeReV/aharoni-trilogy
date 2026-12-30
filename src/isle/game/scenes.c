#include "isle/game/scenes.h"

#include <stdio.h>
#include <string.h>

#include "isle/game/motion.h"
#include "isle/game/tables.h"
#include "isle/game/texts.h"
#include "isle/game/wait.h"
#include "isle/game/window.h"

/* Pictures in the second table. Those from EXTRA_RIDER on are there while EXTRA_TITLE is loaded. */
enum {
    PICTURE_SHIP = 0,
    PICTURE_WINDOW_TOP = 1,
    PICTURE_WINDOW_BOTTOM = 2,
    PICTURE_CLOUD = 3,
    PICTURE_HEAD_RIGHT = 9,
    PICTURE_HEAD_LEFT = 10,
    PICTURE_SUN = 11,
    PICTURE_RIDER = 90,
    PICTURE_BODY = 91,
    PICTURE_TAIL = 92,
    PICTURE_FIGHT = 93,
    PICTURE_NAME = 94
};

enum {
    HORIZON = 128,
    MIDDLE_X = SCREEN_W / 2,
    LINE_H = 12,
    MAX_SHIPS = 12,
    SHIP_Y = 113,
    LINE_Y = 60, /* of the texts that fade */
    PARTS = 7, /* of the dragon: the head with the rider, five of the body, the tail */
    COUNTDOWN = 1000
};

/* The hidden page is drawn on, and the shown one runs over with it. */
static void begin_hidden(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.shown_page));
}

static void turn_page(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
}

static void reveal(game_t *g)
{
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
    window_reveal_page(g);
}

static void show(game_t *g)
{
    render_show_page(&g->renderer, g->renderer.draw_page);
}

static void copy_clean_rows(game_t *g, int y, int height)
{
    render_copy_rect(&g->renderer, PAGE_CLEAN, g->renderer.draw_page, 0, y, SCREEN_W, height);
}

/* ---- backdrops ---- */

void scene_draw_story(game_t *g, int y, int story)
{
    const char *text = text_story((language_t)g->language, story);
    size_t length = strlen(text);

    y -= (int)length / STORY_WIDTH * (LINE_H / 2);

    for (size_t at = 0; at < length; at += STORY_WIDTH) {
        char line[STORY_WIDTH + 1];

        snprintf(line, sizeof line, "%.*s", STORY_WIDTH, text + at);
        window_text_aligned(g, MIDDLE_X, y, line, ALIGN_MIDDLE);
        y += LINE_H;
    }
}

/* scr_DrawSky, ISLE 1c2a:008a */
static void draw_sky(game_t *g)
{
    for (int i = 0; i < HORIZON / 2; i++) {
        render_fill(&g->renderer, 0, i * 2, SCREEN_W - 1, i * 2 + 1, (uint8_t)(79 - i));
    }
}

/* What does not fit at the right goes on at the left, a row lower, as in the VGA's memory. */
static void draw_cloud(game_t *g, const image_view_t *cloud, int x, int y)
{
    render_put(&g->renderer, cloud, x, y);

    if (x + cloud->width > SCREEN_W) {
        render_put(&g->renderer, cloud, x - SCREEN_W, y + 1);
    }
}

void scene_draw_clouds(game_t *g)
{
    colors_set_screen(&g->colors);
    draw_sky(g);
    render_fill(&g->renderer, 0, 126, SCREEN_W - 1, SCREEN_H - 1, 231);

    for (int y = 122; y <= 224; y++) {
        int count = (227 - y) / 4 - 5;

        for (int i = 0; i < (count < 1 ? 1 : count); i++) {
            int x = game_random(g, 310);
            int kind = game_random(g, 3);

            draw_cloud(g, &g->images.extra[PICTURE_CLOUD + kind].view, x, y);
        }
    }
}

/* A line across from x1, cut at the right edge. */
static void draw_wave(game_t *g, int x1, int length, int y, int color)
{
    int x2 = x1 + length < SCREEN_W ? x1 + length : SCREEN_W - 1;

    render_fill(&g->renderer, x1, y, x2, y, (uint8_t)color);
}

/* The sky with the sun, the sea with random waves, and the sun's glitter on it. scr_DrawSeaScene, ISLE 1c2a:0196 */
static void draw_sea(game_t *g)
{
    draw_sky(g);
    render_put(&g->renderer, &g->images.extra[PICTURE_SUN].view, 58, 106);

    for (int y = HORIZON; y < SCREEN_H; y++) {
        render_fill(&g->renderer, 0, y, SCREEN_W - 1, y, (uint8_t)((y - HORIZON) / 2 + 80));
    }

    for (int y = HORIZON; y < SCREEN_H; y++) {
        for (int i = 0; i <= 50; i++) {
            int x = game_random(g, SCREEN_W);
            int length = game_random(g, (y - HORIZON) / 10);

            draw_wave(g, x, length, y, (y - HORIZON) / 2 + 88);
        }
    }

    for (int y = HORIZON + 8; y < SCREEN_H; y++) {
        int below = y - HORIZON;

        for (int i = 0; i <= below / 13; i++) {
            int x = game_random(g, below * 2 / 3 + 10) + 60 - below / 3;
            int length = game_random(g, below / 20);
            int brightness = below / 22 + game_random(g, 3);

            draw_wave(g, x, length, y, 148 - (brightness > 4 ? 4 : brightness));
        }
    }
}

/* Both pages and the clean one get a sea. The waves are random: the page that is shown first has others. */
static void draw_seas(game_t *g)
{
    begin_hidden(g);
    draw_sea(g);
    render_copy_page(&g->renderer, g->renderer.draw_page, PAGE_CLEAN);
    draw_sea(g);
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
}

static void reveal_sea(game_t *g)
{
    window_reveal_page(g);
    colors_set_scheme(&g->colors, 0);
    render_copy_page(&g->renderer, PAGE_CLEAN, g->renderer.draw_page);
}

/* The two ornaments at a height, the right one mirrored. */
static void draw_corners(game_t *g, int picture, int left, int right, int y)
{
    const image_view_t *view = &g->images.extra[picture].view;

    render_put(&g->renderer, view, left, y);
    render_put_mirrored(&g->renderer, view, right, y);
}

void scene_draw_window(game_t *g, int x1, int y1, int x2, int y2)
{
    renderer_t *r = &g->renderer;

    render_fill(r, x1, y1, x2, y2, 7);

    if (x2 - x1 >= 64) {
        render_fill(r, x1 + 48, y1, x2 - 48, y1, 8);
        render_fill(r, x1 + 64, y1, x2 - 64, y1, 0);
        render_fill(r, x1 + 48, y2, x2 - 48, y2, 8);
        render_fill(r, x1 + 64, y2, x2 - 64, y2, 0);
    }

    if (y2 - y1 >= 64) {
        render_fill(r, x1, y1 + 40, x1, y2 - 40, 8);
        render_fill(r, x1, y1 + 48, x1, y2 - 48, 0);
        render_fill(r, x2, y1 + 40, x2, y2 - 36, 8); /* not 40, as at the left */
        render_fill(r, x2, y1 + 48, x2, y2 - 48, 0);
    }

    draw_corners(g, PICTURE_WINDOW_TOP, x1 - 4, x2 - 27, y1 - 4);
    draw_corners(g, PICTURE_WINDOW_BOTTOM, x1 - 4, x2 - 27, y2 - 27);
}

void scene_clear(game_t *g)
{
    begin_hidden(g);
    render_fill(&g->renderer, 0, 0, SCREEN_W - 1, SCREEN_H - 1, 0);
    reveal(g);
}

/* ---- lines that fade in and out ---- */

enum {
    SCHEME_SKY = 3, /* the text is as the sky */
    SCHEME_LAST = 10, /* after it comes SCHEME_RED */
    SCHEME_RED = 0
};

typedef struct fading {
    int scheme;
    int direction; /* 1 in, -1 out, 0: it is done */
} fading_t;

/* Begins to fade in a message, on both pages. */
static void begin_line(game_t *g, fading_t *f, int message)
{
    const char *text = text_message((language_t)g->language, message);

    colors_set_scheme(&g->colors, SCHEME_SKY);
    f->scheme = SCHEME_SKY;
    f->direction = 1;
    turn_page(g);
    window_text_aligned(g, MIDDLE_X, LINE_Y, text, ALIGN_MIDDLE);
    turn_page(g);
    window_text_aligned(g, MIDDLE_X, LINE_Y, text, ALIGN_MIDDLE);
}

/* The text is wiped off both pages. */
static void end_line(game_t *g, fading_t *f)
{
    f->direction = 0;
    copy_clean_rows(g, LINE_Y, 8);
    turn_page(g);
    copy_clean_rows(g, LINE_Y, 8);
    turn_page(g);
}

/* scr_FadeTextStep, ISLE 1c2a:03a1 */
static void fade_step(game_t *g, fading_t *f)
{
    if (f->direction == 0) {
        return;
    }

    colors_set_scheme(&g->colors, f->scheme);

    if (f->direction == 1) {
        if (f->scheme == SCHEME_LAST) {
            f->scheme = SCHEME_RED;
        } else if (f->scheme == SCHEME_RED) {
            f->direction = 0;
        } else {
            f->scheme++;
        }
    } else if (f->scheme == SCHEME_RED) {
        f->scheme = SCHEME_LAST;
    } else if (f->scheme == SCHEME_SKY) {
        end_line(g, f);
    } else {
        f->scheme--;
    }
}

/* ---- the ships ---- */

/* Draws the moving things of a picture on the draw page, whose rows here are wiped, and says so for smooth motion. */
static void draw_moving(game_t *g, int wiped_y, int wiped_height, const moving_sprite_t *sprites, int count)
{
    copy_clean_rows(g, wiped_y, wiped_height);

    for (int i = 0; i < count; i++) {
        render_on_screen(&g->renderer, sprites[i].sprite, sprites[i].x, sprites[i].y);
    }

    motion_scene(g, wiped_y, wiped_height, sprites, count);
}

static void set_sprite(game_t *g, moving_sprite_t *sprite, int picture, int x, int y)
{
    sprite->sprite = &g->images.extra[picture];
    sprite->x = (int16_t)x;
    sprite->y = (int16_t)y;
}

static void draw_ships(game_t *g, int ship_x[MAX_SHIPS], int ships)
{
    moving_sprite_t sprites[MAX_SHIPS];

    for (int i = 0; i < ships; i++) {
        set_sprite(g, &sprites[i], PICTURE_SHIP, ship_x[i], SHIP_Y);
        ship_x[i] += 2;
    }

    draw_moving(g, SHIP_Y, 20, sprites, ships);
}

/* The four lines about the invasion, 50 pictures each. */
static void tell_of_invasion(game_t *g, fading_t *f, int *frame, int *line)
{
    if (*line >= 4) {
        return;
    }

    (*frame)++;

    if (*frame == 10) {
        begin_line(g, f, *line + 38);
    } else if (*frame == 40) {
        f->direction = -1;
    } else if (*frame == 50) {
        *frame = 0;
        (*line)++;
    }
}

static void begin_story(game_t *g, int story)
{
    for (int i = 0; i < 2; i++) {
        scene_draw_story(g, 64, story);
        turn_page(g);
    }

    sound_play_track(g, TRACK_SAIL, false, true);
    sound_play_tune(g, TUNE_SAIL);
}

void scene_sail(game_t *g, int ships, int story, bool wait_first)
{
    int ship_x[MAX_SHIPS] = {0}, x = 0, frame = 0, line = 0;
    fading_t fading = {0, 0};

    draw_seas(g);

    if (wait_first) {
        wait_key_or_click(g);
        sound_stop_tune(g);
    }

    reveal_sea(g);

    if (story > 0) {
        begin_story(g, story);
    }

    for (int i = 0; i < ships; i++) {
        ship_x[i] = x;
        x -= 16 + game_random(g, 48);
    }

    keys_flush(&g->keys);

    do {
        if (story == 0) {
            tell_of_invasion(g, &fading, &frame, &line);
        }

        turn_page(g);
        fade_step(g, &fading);
        draw_ships(g, ship_x, ships);
        show(g);
        wait_two_ticks(g);
    } while (ship_x[ships - 1] < SCREEN_W && !keys_waiting(&g->keys));

    if (story > 0) {
        sound_stop_tune(g);
    }

    keys_flush(&g->keys);
}

void scene_credits(game_t *g)
{
    int frame = 0, line = 0;
    fading_t fading = {0, 0};

    draw_seas(g);
    reveal_sea(g);
    keys_flush(&g->keys);

    do {
        frame++;

        if (frame == 20) {
            begin_line(g, &fading, line + 42);
        } else if (frame == 50) {
            fading.direction = -1;
        } else if (frame == 60) {
            frame = 19;
            line++;
        }

        turn_page(g);
        fade_step(g, &fading);
        show(g);
        wait_speed(g);
    } while (line < 4 && !keys_waiting(&g->keys));

    keys_flush(&g->keys);
}

void scene_island_intro(game_t *g, int island, bool wait_first)
{
    int ships = 1;

    if (island >= 6) {
        ships = 3;
    } else if (island >= 3) {
        ships = 2;
    }

    colors_set_screen(&g->colors);
    scene_sail(g, ships, island + 3, wait_first);
}

/* ---- scores ---- */

/* A file may hold any length, but there are only so many characters. */
static void draw_score_name(game_t *g, int y, const uint8_t name[SCORE_NAME_SIZE])
{
    uint8_t text[SCORE_NAME_SIZE];

    memcpy(text, name, sizeof text);

    if (text[0] >= SCORE_NAME_SIZE) {
        text[0] = SCORE_NAME_SIZE - 1;
    }

    window_pascal_text(g, 84, y, text, ALIGN_START);
}

void scene_history(game_t *g)
{
    sound_play_track(g, TRACK_SCORES, false, true);
    sound_play_tune(g, TUNE_SCORES);
    begin_hidden(g);
    colors_set_screen(&g->colors);
    scene_draw_clouds(g);
    reveal(g);
    colors_set_scheme(&g->colors, 11);
    g->line_width = 96;

    for (int i = SCORE_ENTRIES - 1; i >= 0; i--) {
        const score_t *score = &g->scores.entries[i];
        int y = 28 + i * 16;
        char number[16];

        draw_score_name(g, y, score->name);
        snprintf(number, sizeof number, "%6ld", (long)score->points);
        number[6] = '\0'; /* a String[6] */
        window_text(g, 188, y, number);
        wait_tick(g);
    }

    wait_key_or_click(g);
    sound_stop_tune(g);
}

/* ---- the dragon ---- */

typedef struct part {
    int x, y;
} part_t;

static void place_dragon(part_t parts[PARTS], int y)
{
    parts[0].x = 130;
    parts[0].y = y;
    parts[1].x = parts[0].x + 22;
    parts[1].y = parts[0].y + 48;

    for (int i = 2; i < PARTS; i++) {
        parts[i].x = parts[i - 1].x + 9;
        parts[i].y = parts[i - 1].y + 3;
    }
}

/* The original reads before the start of its table when the countdown is below 0, and finds the same numbers there. */
static int wave(int place)
{
    int at = place % WAVE_LENGTH;

    return wave_heights[at < 0 ? at + WAVE_LENGTH : at];
}

static void draw_dragon(game_t *g, const part_t parts[PARTS], int countdown)
{
    moving_sprite_t sprites[PARTS];

    begin_hidden(g);

    for (int i = PARTS - 1; i >= 0; i--) { /* the tail first */
        int picture = PICTURE_BODY, place = countdown + i + 1;

        if (i == PARTS - 1) {
            picture = PICTURE_TAIL;
            place = countdown + 1;
        } else if (i == 0) {
            picture = PICTURE_RIDER;
        }

        set_sprite(g, &sprites[PARTS - 1 - i], picture, parts[i].x, parts[i].y + wave(place));
    }

    draw_moving(g, 0, SCREEN_H, sprites, PARTS);
}

/* It rises, hovers, and flies off. */
static void move_dragon(part_t parts[PARTS], int countdown)
{
    for (int i = 0; i < PARTS; i++) {
        if (countdown >= 984) {
            parts[i].y -= 8;
        } else if (countdown < 966) {
            parts[i].x -= 20;
            parts[i].y -= 10;
        }
    }
}

/* One of the two heads that fly past. */
static void draw_head(game_t *g, int picture, int x, int y, int wiped_y, int wiped_height)
{
    moving_sprite_t head;

    begin_hidden(g);
    set_sprite(g, &head, picture, x, y);
    draw_moving(g, wiped_y, wiped_height, &head, 1);
    show(g);
    wait_speed(g);
}

void scene_title(game_t *g)
{
    part_t parts[PARTS];
    int x = 340, countdown = COUNTDOWN;

    begin_hidden(g);
    scene_draw_clouds(g);
    render_copy_page(&g->renderer, g->renderer.draw_page, PAGE_CLEAN);
    reveal(g);
    keys_flush(&g->keys);

    do {
        draw_head(g, PICTURE_HEAD_LEFT, x + 2, 158, 144, 36);
        x -= 8;
    } while (x >= -120 && !keys_waiting(&g->keys));

    x = -20;

    do {
        draw_head(g, PICTURE_HEAD_RIGHT, x, 194, 184, 34);
        x += 16;
    } while (x <= 600 && !keys_waiting(&g->keys));

    place_dragon(parts, 240);

    do {
        draw_dragon(g, parts, countdown);
        countdown--;
        move_dragon(parts, countdown);
        show(g);
        wait_speed(g);
    } while (parts[PARTS - 1].x >= -50 && !keys_waiting(&g->keys));

    begin_hidden(g);
    render_copy_page(&g->renderer, PAGE_CLEAN, g->renderer.draw_page);
    colors_set_scheme(&g->colors, 11);
    render_put_centered(&g->renderer, &g->images.extra[PICTURE_FIGHT].view, 152, 138);
    render_put_centered(&g->renderer, &g->images.extra[PICTURE_NAME].view, MIDDLE_X, 40);
    reveal(g);
    wait_key_rounds(g, 90);
}

void scene_ending(game_t *g, int tune, int story)
{
    part_t parts[PARTS];
    int16_t countdown = COUNTDOWN; /* wraps round if the player waits for half an hour */

    sound_play_track(g, tune == TUNE_SCORES ? TRACK_SCORES : TRACK_SAIL, false, true);
    sound_play_tune(g, tune);
    images_load_extra(&g->images, g->assets, EXTRA_TITLE);
    begin_hidden(g);
    scene_draw_clouds(g);
    scene_draw_story(g, 64, story);
    render_copy_page(&g->renderer, g->renderer.draw_page, PAGE_CLEAN);
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
    colors_set_screen(&g->colors);
    colors_set_scheme(&g->colors, 11);
    window_reveal_page(g);
    place_dragon(parts, 108);
    keys_flush(&g->keys);

    do {
        draw_dragon(g, parts, countdown);
        countdown = (int16_t)(countdown == INT16_MIN ? INT16_MAX : countdown - 1);
        show(g);
        wait_speed(g);
    } while (!keys_waiting(&g->keys));

    sound_stop_tune(g);
}
