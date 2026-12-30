#include "isle/game/results.h"

#include <stdio.h>

#include "host/host.h"
#include "isle/game/choice.h"
#include "isle/game/picture.h"
#include "isle/game/repairs.h"
#include "isle/game/scenes.h"
#include "isle/game/scores.h"
#include "isle/game/wait.h"
#include "isle/game/window.h"

enum {
    PATH_SIZE = 1024,
    COUNT_STEPS = 54,
    NUMBER_WIDTH = 48,
    PAPER = 7,
    MESSAGE_TIME = 25,
    MESSAGE_FIGHT = 26,
    MESSAGE_HUMANITY = 27,
    MESSAGE_SCORE = 28,
    MESSAGE_WON = 29, /* two lines */
    MESSAGE_LOST = 31,
    STORY_LOST = 2
};

static const char *message(const game_t *g, int number)
{
    return text_message((language_t)g->language, number);
}

/* ---- the table of scores ---- */

static void find_scores(const game_t *g, char path[PATH_SIZE])
{
    snprintf(path, PATH_SIZE, "%s/score.dat", g->folder);
}

void results_load_scores(game_t *g)
{
    char path[PATH_SIZE];

    find_scores(g, path);
    g->scores_locked = scores_load(&g->scores, path, (language_t)g->language) == SCORES_FOREIGN;

    if (g->scores_locked) {
        notice_set(&g->notice, "SCORE FILE IS FOREIGN", host_time_ms());
    }
}

void results_enter_score(game_t *g)
{
    char path[PATH_SIZE];

    if (!scores_add(g, g->settings.score, g->settings.player_name)) {
        return;
    }

    find_scores(g, path);

    if (g->scores_locked || !scores_save(&g->scores, path)) {
        notice_set(&g->notice, "SCORES NOT SAVED", host_time_ms());
    }

    scene_clear(g);
    scene_history(g);
}

/* ---- the bonuses ---- */

/* The products are 16-bit: from 14 fights won on, the bonus for them is wrong. Nothing raises the humanity. */
bonuses_t results_bonuses(const game_t *g)
{
    const settings_t *s = &g->settings;
    int divisor = 3 - s->difficulty, fights = (int16_t)(s->fights_won + s->fights_lost);
    int humanity = s->humanity < 0 ? 0 : s->humanity;
    bonuses_t bonuses = {0, 0, 0};

    if (s->island_years <= 150) {
        bonuses.time = 5000 / divisor;
    } else {
        bonuses.time = 750000 / s->island_years / divisor;
    }

    if (fights != 0) {
        int points = 2500 * s->fights_won;

        /* In the original's 16 bits more than 13 fights are too many (defect 4). */
        if (!repair_is_on(g, REPAIR_FIGHT_BONUS)) {
            points = (int16_t)points;
        }

        bonuses.fight = points / fights / divisor;
    }

    bonuses.humanity = (int16_t)(1000 * humanity) / divisor;
    return bonuses;
}

static void turn_page(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
}

static void draw_number(game_t *g, int x, int y, int32_t value)
{
    char number[16];

    snprintf(number, sizeof number, "%5ld", (long)value);
    number[6] = '\0'; /* a String[6] */
    render_fill(&g->renderer, x, y, x + NUMBER_WIDTH, y + 7, PAPER);
    window_text(g, x, y, number);
}

/* A text and a number that runs up; a key ends the running. CountUpLine, ISLE 1000:a5e6 */
static void count_up_line(game_t *g, int y, int32_t from, int32_t to, int text)
{
    int text_x = g->language == ENGLISH ? 200 : 136;
    int number_x = g->language == ENGLISH ? text_x + 8 : text_x - 8 - NUMBER_WIDTH;
    int32_t value = from, step = (to - from) / COUNT_STEPS;

    g->line_width = 0;

    for (uint8_t page = 0; page < 2; page++) {
        render_set_draw_page(&g->renderer, page);
        window_text_aligned(g, text_x, y, message(g, text), ALIGN_END);
    }

    render_set_draw_page(&g->renderer, g->renderer.shown_page);

    if (step == 0) {
        step = 1;
    }

    do {
        value += step;

        if (value > to) {
            value = to;
        }

        if (keys_waiting(&g->keys)) {
            keys_flush(&g->keys);
            value = to;
        }

        turn_page(g);
        draw_number(g, number_x, y, value);
        render_show_page(&g->renderer, g->renderer.draw_page);
        wait_tick(g);
    } while (value != to);

    turn_page(g);
    draw_number(g, number_x, y, value);
}

/* ---- the end of an island ---- */

static void tell_result(game_t *g)
{
    int first = g->island_result == RESULT_LOST ? MESSAGE_LOST : MESSAGE_WON;

    window_open(g, 80, 32, 239, 159);
    picture_small_map(g, 160, 96, 1, true);
    window_text_aligned(g, 160, 40, message(g, first), ALIGN_MIDDLE);
    window_text_aligned(g, 160, 140, message(g, first + 1), ALIGN_MIDDLE);
    choice_clear(g);
    window_run(g);
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.shown_page));
    render_fill(&g->renderer, 0, 0, SCREEN_W - 1, SCREEN_H - 1, 0);
}

/* The hidden page is ready to run in. */
static void end_drawing(game_t *g)
{
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
    colors_set_game(&g->colors);
}

static void end_lost(game_t *g)
{
    scene_draw_window(g, 40, 60, 280, 180);
    scene_draw_story(g, 120, STORY_LOST);
    end_drawing(g);
    colors_set_scheme(&g->colors, 2);
    window_reveal_page(g);
    wait_key_or_click(g);
}

static void count_bonuses(game_t *g)
{
    settings_t *s = &g->settings;
    bonuses_t bonuses = results_bonuses(g);
    int32_t old_score = s->score;

    if (s->humanity < 0) {
        s->humanity = 0;
    }

    count_up_line(g, 84, 0, bonuses.time, MESSAGE_TIME);
    count_up_line(g, 100, 0, bonuses.fight, MESSAGE_FIGHT);
    count_up_line(g, 116, 0, bonuses.humanity, MESSAGE_HUMANITY);
    s->score = (int32_t)((uint32_t)old_score + (uint32_t)(bonuses.fight + bonuses.humanity + bonuses.time));
    count_up_line(g, 140, old_score, s->score, MESSAGE_SCORE);
}

static void end_won(game_t *g)
{
    sound_play_track(g, TRACK_SCORES, false, true);
    sound_play_tune(g, TUNE_SCORES);
    scene_draw_window(g, 42, 60, 278, 180);
    end_drawing(g);
    window_reveal_page(g);
    colors_set_scheme(&g->colors, 2);
    count_bonuses(g);
    scene_island_intro(g, g->island, true);
    scene_clear(g);
    colors_set_game(&g->colors);
}

void results_end_island(game_t *g)
{
    tell_result(g);

    if (g->island_result == RESULT_LOST) {
        end_lost(g);
    } else {
        end_won(g);
    }
}
