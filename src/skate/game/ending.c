#include "skate/game/ending.h"

#include <string.h>

#include "common/random.h"
#include "skate/game/menu.h"
#include "skate/game/scores.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    FADE_FIRST = 1,
    FADE_LAST = 236,
    END_SONG = 0x267CC,
    NAME_LENGTH = 10,
    BUFFER_LENGTH = 15
};

/* The letter of each scan code from 1 to 57, in the game's code page; 0 for none. scn_KeyMap, SKATE 20f7:0186 */
static const uint8_t key_map[58] = {0,    27,   '1',  '2',  '3',  '4',  '5',  '6',  '7',  '8',  '9',  '0',
                                    '-',  '=',  8,    9,    '/',  '\'', 0x97, 0x98, 0x80, 0x88, 0x85, 0x8F,
                                    0x8D, 0x94, '[',  ']',  13,   0,    0x99, 0x83, 0x82, 0x8B, 0x92, 0x89,
                                    0x87, 0x8C, 0x8A, 0x93, ',',  '`',  0,    '\\', 0x86, 0x91, 0x81, 0x84,
                                    0x90, 0x8E, 0x96, 0x9A, 0x95, '.',  0,    0,    0,    ' '};

/* scn_ResetObjects, SKATE 19c7:0906 */
static void reset_objects(game_t *g)
{
    for (int i = 1; i <= SCENE_OBJECTS; i++) {
        g->scene[i].state = 0;
    }
    g->rocket_count = 0;
    g->scr_x = 0;
    g->scr_y = 0;
}

static int free_object(const game_t *g)
{
    int j = 1;

    while (j <= SCENE_OBJECTS && g->scene[j].state != 0) {
        j++;
    }
    return j;
}

static void launch_rocket(game_t *g)
{
    int j = free_object(g);

    if (j > SCENE_OBJECTS) {
        return;
    }
    scene_object_t *o = &g->scene[j];
    g->rocket_count++;
    o->vx = (int16_t)(random_below(&g->random_seed, 13) - 6);
    o->x = (int16_t)(o->vx * 2 + 160);
    o->vy = (int16_t)(-12 - random_below(&g->random_seed, 4));
    o->y = 192;
    o->div_x = (int16_t)(random_below(&g->random_seed, 4) + 8);
    o->state = 2;
    o->sprite = (int16_t)(random_below(&g->random_seed, 3) * 3 + 64 + 1);
}

/* The rocket in object i bursts into 7 sparks. */
static void burst(game_t *g, int i)
{
    scene_object_t *rocket = &g->scene[i];
    int base = rocket->sprite - 1;

    rocket->state = 0;
    g->rocket_count--;
    for (int k = 1; k <= 7; k++) {
        int j = free_object(g);
        if (j <= SCENE_OBJECTS) {
            scene_object_t *o = &g->scene[j];
            o->x = rocket->x;
            o->y = rocket->y;
            o->div_x = -1;
            o->vx = (int16_t)(random_below(&g->random_seed, 20) - 10);
            o->vy = (int16_t)(random_below(&g->random_seed, 12) - 8);
            o->sprite = (int16_t)base;
            o->state = 2;
            o->div_y = 0;
        }
    }
}

static void age_spark(scene_object_t *o)
{
    o->div_y++;
    if (o->div_y < 7 && o->div_y % 3 == 0) {
        o->sprite++;
    }
    if (o->div_y == 14) {
        o->state = 0;
    } else {
        o->vy++;
    }
}

/* scn_FireworksFrame, SKATE 19c7:093c: at most detail + 1 rockets in flight */
static void fireworks_frame(game_t *g)
{
    if (g->detail + 1 > g->rocket_count && random_below(&g->random_seed, 4) == 0) {
        launch_rocket(g);
    }
    for (int i = 1; i <= SCENE_OBJECTS; i++) {
        scene_object_t *o = &g->scene[i];
        if (o->state == 0) {
            continue;
        }
        o->x = (int16_t)(o->x + o->vx);
        o->y = (int16_t)(o->y + o->vy);
        if (o->div_x > 0) {
            o->div_x--;
        } else if (o->div_x == 0) {
            burst(g, i);
        } else {
            age_spark(o);
        }
    }
    game_flip_page(g);
    render_fill(&g->renderer, 0, 0, 319, 191, 0);
    for (int i = 1; i <= SCENE_OBJECTS; i++) {
        const scene_object_t *o = &g->scene[i];
        const sprite_t *s = game_sprite(g, o->sprite);
        if (o->state != 0 && s != NULL) {
            render_sprite(&g->renderer, s, o->x, o->y, game_camera(g));
        }
    }
}

void ending_the_end(game_t *g)
{
    bool first = true;

    keys_flush(&g->keys);
    reset_objects(g);
    g->font = 1;
    sound_load_bank(&g->sound, 0, END_SONG);
    sound_play_song(&g->sound, 0, 0, true);
    do {
        fireworks_frame(g);
        text_draw_c(g, 118, 130, "- \x93\x85\x91 -"); /* logical '- סוף -', The End */
        wait_show_pass(g);
        if (first) {
            wait_fade_in(g, FADE_FIRST, FADE_LAST);
            first = false;
        }
    } while (!keys_pending(&g->keys));
    g->font = 0;
    wait_fade_out(g, FADE_FIRST, FADE_LAST);
}

/* A key of the name entry: a letter, Backspace, or the cursor moved. */
static void name_key(game_t *g, uint8_t *buffer, int *pos)
{
    g->last_scan = keys_take(&g->keys);
    uint8_t c = g->last_scan <= 57 ? key_map[g->last_scan] : 0;

    if (c >= ' ') {
        buffer[*pos] = c;
        (*pos)--;
    }
    if (g->last_scan == SC_BACKSPACE && *pos < NAME_LENGTH) {
        (*pos)++;
        buffer[*pos] = '_';
    } else if (g->last_scan == SC_LEFT) {
        (*pos)--;
    } else if (g->last_scan == SC_RIGHT) {
        (*pos)++;
    }
    if (*pos == 0) {
        *pos = 1;
    } else if (*pos > NAME_LENGTH) {
        *pos = NAME_LENGTH;
    }
}

void ending_enter_name(game_t *g, uint8_t name[11])
{
    /* logical 'שמך: __________', Your name: (a String[15], from 1) */
    uint8_t buffer[BUFFER_LENGTH + 1];
    bool first = true;
    int pos = NAME_LENGTH; /* the name fills from 10 leftwards */

    text_set(buffer, sizeof buffer, "__________ :\x8A\x8E\x99");
    keys_flush(&g->keys);
    reset_objects(g);
    g->font = 1;
    g->last_scan = 0;
    do {
        fireworks_frame(g);
        /* logical 'נכנסת להיכל התהילה!', you have entered the hall of fame! */
        text_draw_c(g, 40, 120, "! \x84\x8C\x89\x84\x9A\x84 \x8C\x8B\x89\x84\x8C \x9A\x91\x90\x8B\x90");
        text_draw(g, 70, 140, buffer);
        if (g->page == 1) {
            text_draw_c(g, 12 * pos + 58, 140, "O");
        }
        wait_show_pass(g);
        if (first) {
            wait_fade_in(g, FADE_FIRST, FADE_LAST);
            first = false;
        }
        if (keys_pending(&g->keys)) {
            name_key(g, buffer, &pos);
        }
    } while (g->last_scan != SC_ENTER && g->last_scan != SC_ESC);
    name[0] = NAME_LENGTH;
    bool blank = true;
    for (int i = 1; i <= NAME_LENGTH; i++) {
        name[i] = buffer[i] == '_' ? ' ' : buffer[i];
        blank = blank && name[i] == ' ';
    }
    if (blank) {
        name[NAME_LENGTH] = '?';
    }
    g->font = 0;
    wait_fade_out(g, FADE_FIRST, FADE_LAST);
}

void ending_record_score(game_t *g)
{
    score_table_t *hi = &g->hi;

    if (g->score <= hi->scores[SCORE_ENTRIES]) {
        return;
    }
    g->hs_pos = SCORE_ENTRIES;
    while (g->hs_pos > 1 && hi->scores[g->hs_pos - 1] < g->score) {
        g->hs_pos--;
    }
    for (g->hs_i = SCORE_ENTRIES; g->hs_i >= g->hs_pos + 1; g->hs_i--) {
        memcpy(hi->names[g->hs_i], hi->names[g->hs_i - 1], sizeof hi->names[0]);
        hi->scores[g->hs_i] = hi->scores[g->hs_i - 1];
    }
    if (g->hs_pos < SCORE_ENTRIES) {
        g->hs_i = (int16_t)(g->hs_pos + 1); /* a Pascal for leaves its variable at the last value */
    }
    ending_enter_name(g, hi->names[g->hs_pos]);
    hi->scores[g->hs_pos] = g->score;
    (void)scores_save(hi, g->scores_path);
    menu_show_hiscores(g);
}
