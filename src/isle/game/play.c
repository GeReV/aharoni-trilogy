#include "isle/game/play.h"

#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "isle/game/bar.h"
#include "isle/game/choice.h"
#include "isle/game/computer.h"
#include "isle/game/dragons.h"
#include "isle/game/input.h"
#include "isle/game/island_start.h"
#include "isle/game/land.h"
#include "isle/game/object_table.h"
#include "isle/game/picture.h"
#include "isle/game/reports.h"
#include "isle/game/results.h"
#include "isle/game/scenes.h"
#include "isle/game/slots.h"
#include "isle/game/tables.h"
#include "isle/game/text_input.h"
#include "isle/game/turn.h"
#include "isle/game/wait.h"
#include "isle/game/window.h"

enum {
    STARS = 200,
    PICTURE_LEVEL = 90, /* of difficulty, and then of the races */
    PICTURE_RACE = 93,
    PICTURE_FIGHT = 93,
    PICTURE_NAME = 94,
    FIRST_CHOICE = 2,
    STORY_ENDING = 13,
    MESSAGE_30_YEARS = 55,
    MESSAGE_400_YEARS = 56,
    WARNING_VOLUME = 100
};

typedef enum menu_choice {
    MENU_NEW = FIRST_CHOICE,
    MENU_LOAD,
    MENU_HISTORY,
    MENU_END
} menu_choice_t;

static const char *message(const game_t *g, int number)
{
    return text_message((language_t)g->language, number);
}

static void begin_hidden(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.shown_page));
}

static void reveal(game_t *g)
{
    render_set_draw_page(&g->renderer, g->renderer.shown_page);
    window_reveal_page(g);
}

/* Waits for one of so many choices, the first of which is FIRST_CHOICE. */
static int choose(game_t *g, int count)
{
    int choice;

    do {
        choice = choice_wait(g, (uint8_t)(1 - g->renderer.draw_page));
    } while (choice < FIRST_CHOICE || choice >= FIRST_CHOICE + count);

    return choice - FIRST_CHOICE;
}

/* ---- a new game ---- */

static void draw_stars(game_t *g)
{
    render_fill(&g->renderer, 0, 0, SCREEN_W - 1, SCREEN_H - 1, 0);

    for (int i = 0; i < STARS; i++) {
        int x = game_random(g, SCREEN_W);
        int y = game_random(g, SCREEN_H);

        render_pixel(&g->renderer, x, y, star_colors[game_random(g, STAR_COLORS)]);
    }
}

static void ask_name(game_t *g)
{
    settings_t *s = &g->settings;

    window_text_aligned(g, 160, 20, message(g, 34), ALIGN_MIDDLE);
    s->player_name[0] = 0;
    text_input(g, 112, 30, 12, s->player_name);
    memcpy(g->side_names[0], s->player_name, (size_t)s->player_name[0] + 1);
}

/* The fifth flag has no button, but the original would take its key. */
static void ask_flag(game_t *g)
{
    window_text_aligned(g, 160, 60, message(g, 35), ALIGN_MIDDLE);
    choice_clear(g);

    for (int i = 0; i < 4; i++) {
        int x = i * 48 + 64;

        window_button(g, x - 4, 76, x + 34, 104, BUTTON_AREA, (uint8_t)(i + FIRST_CHOICE));
        render_put(&g->renderer, &g->images.map[IMAGE_FLAG + i].view, x, 80);
    }

    g->players[0].color = (uint8_t)choose(g, 5);
}

static void ask_race(game_t *g)
{
    window_text_aligned(g, 160, 120, message(g, 36), ALIGN_MIDDLE);
    choice_clear(g);
    scene_draw_window(g, 76, 132, 244, 176);

    for (int i = 0; i < 3; i++) {
        int x = i * 48 + 96;

        window_button(g, x - 4, 136, x + 34, 172, BUTTON_AREA, (uint8_t)(i + FIRST_CHOICE));
        window_extra(g, x + 16, 154, PICTURE_RACE + i);
    }

    g->players[0].race = (uint8_t)choose(g, 3);
    colors_set_side(&g->colors, 0, g->players[0].race);
}

/* The answer is not kept: the original is the same at every level. */
static void ask_difficulty(game_t *g)
{
    window_text_aligned(g, 160, 180, message(g, 37), ALIGN_MIDDLE);
    choice_clear(g);

    for (int i = 0; i < 3; i++) {
        int x = i * 48 + 88;

        window_button(g, x - 4, 196, x + 34, 224, BUTTON_ON, (uint8_t)(i + FIRST_CHOICE));
        window_extra(g, x + 16, 210, PICTURE_LEVEL + i);
    }

    choose(g, 3);
}

/* NewGameScreen, ISLE 1000:b82f */
static void new_game_screen(game_t *g)
{
    sound_play_track(g, TRACK_NEW_GAME, true, true);
    scene_clear(g);
    colors_set_game(&g->colors);
    images_load_extra(&g->images, g->assets, EXTRA_NEW_GAME);
    begin_hidden(g);
    draw_stars(g);
    reveal(g);
    colors_set_scheme(&g->colors, 0);
    ask_name(g);
    ask_flag(g);
    ask_race(g);
    ask_difficulty(g);
}

/* Deals the flags that the player did not take to the peoples. ShufflePeoples */
static void shuffle_peoples(game_t *g)
{
    uint8_t flags[5] = {0, 1, 2, 3, 0};
    int taken = g->players[0].color;

    g->settings.people_flag[3] = 4;

    for (int i = 0; i < 3; i++) {
        flags[taken] = flags[3 - i];
        taken = game_random(g, 3 - i);
        g->settings.people_flag[i] = flags[taken];
    }
}

static void begin_new_game(game_t *g)
{
    if (g->hooks.at_game_start == NULL) {
        new_game_screen(g);
    }

    /* The original's order: the trace runner's values come in place of the screen, but the island's number after. */
    g->island = 1;

    if (g->hooks.at_game_start != NULL) {
        g->hooks.at_game_start(g, g->hooks.context);
    }

    shuffle_peoples(g);
    g->settings.game_years = 0;
    g->settings.difficulty = 0;
    g->settings.score = 0;
    images_color_side(&g->images, SET_PLAYER, g->players[0].color);
    images_color_dragon(&g->images, 0, g->players[0].color);
}

/* ---- an island ---- */

static void begin_island(game_t *g)
{
    int level;

    island_start(g, g->island);
    g->settings.island_years = 0;
    g->turn = 0;
    level = g->settings.level;

    if (level >= 7) {
        g->players[OWNER_PLAYER].level = 2;
    } else {
        g->players[OWNER_PLAYER].level = level >= 3 ? 1 : 0;
    }
}

static void show_island(game_t *g)
{
    begin_hidden(g);
    bar_draw(g);
    dragons_move(g);
    picture_draw_map(g);
    picture_draw(g);
    reveal(g);
    report_island(g);
}

static void warn(game_t *g, int text)
{
    bar_add_numbered_message(g, text);
    sound_request(g, EFFECT_WARNING, WARNING_VOLUME);
}

static void end_year(game_t *g)
{
    settings_t *s = &g->settings;

    s->island_years++;

    if (g->turn == 30 * YEAR) {
        warn(g, MESSAGE_30_YEARS);
    }

    if (g->turn == 400 * YEAR) {
        g->enemy_builds = 0;
        warn(g, MESSAGE_400_YEARS);
    }

    /* The original meant 24 from island 5 on, but never comes to it. */
    if (g->turn % (100 * YEAR) == 0 && g->island >= 3) {
        s->enemy_bonus = (int16_t)(s->enemy_bonus + 8);
    }

    bar_show_year(g);
    s->game_years++;
}

static bool is_in_hand(const game_t *g, const object_t *o)
{
    return !g->hooks.still && (!g->hooks.peaceful || o->kind < KIND_MONK || o->kind > KIND_SPY);
}

static void move_everything(game_t *g)
{
    land_grow_crops(g);

    if (!g->hooks.still) {
        computer_turn(g);
    }

    g->enemy_alive = g->hooks.still;
    g->any_reserve = 0;

    for (int i = 1, count = g->object_count; i <= count; i++) { /* those made meanwhile wait for the next turn */
        if (is_in_hand(g, &g->objects[i])) {
            turn_object(g, i);
        }
    }

    dragons_move(g);
    pay_mill_bonus(g);
}

static void look_for_end(game_t *g)
{
    if (!g->enemy_alive) {
        g->island_result = RESULT_WON;
    }

    if (!g->debug_mode && g->turn > 6 * YEAR &&
        *side_count(g, OWNER_PLAYER, KIND_HOME) + *side_count(g, OWNER_PLAYER, KIND_PEASANT) == 0) {
        g->island_result = RESULT_LOST;
    }
}

static void take_turn(game_t *g)
{
    move_everything(g);
    look_for_end(g);

    if (g->turn % 16 == 0 && g->players[OWNER_PLAYER].money / DOLLAR != g->money_shown) {
        bar_show_money(g, OWNER_PLAYER);
    }

    if (g->turn % YEAR == 0) {
        end_year(g);
    }

    g->turn++;
}

static void show_turn(game_t *g)
{
    begin_hidden(g);
    input_player(g);
    picture_draw_map(g);
    picture_draw(g);
    picture_draw_pointer(g);
    sound_play_request(g);
    render_show_page(&g->renderer, g->renderer.draw_page);
    wait_turn(g);
    sound_clear_request(g);
    picture_animate_tiles(g);
}

/* A turn for each pass. The right Shift key halts the game. */
void play_island(game_t *g, bool loaded)
{
    if (!loaded) {
        begin_island(g);
    }

    g->island_result = RESULT_NONE;
    g->blink = false;
    g->turn_mod4 = 0;
    mouse_center(&g->mouse);
    g->mark_kind = 0;
    sound_clear_request(g);
    colors_set_side(&g->colors, OWNER_PLAYER, g->players[OWNER_PLAYER].race);
    colors_set_side(&g->colors, OWNER_COMPUTER, g->players[OWNER_COMPUTER].race);
    show_island(g);
    g->enemy_builds = 1;
    sound_play_track(g, g->settings.song1, false, false);

    while (g->island_result == RESULT_NONE) {
        g->blink = !g->blink;
        g->turn_mod24 = (int16_t)(g->turn % TURN_PERIOD);
        g->turn_mod4 = (int16_t)(g->turn % 4);

        if (g->sound.tick_enabled == 0) {
            sound_play_track(g, g->settings.song1, true, false);
        }

        show_turn(g);

        if (g->debug_mode && g->any_reserve) {
            window_text(g, 0, 0, "waitattack");
        }

        if (!g->keys.down[SC_RSHIFT]) {
            take_turn(g);
        }
    }
}

/* A new one, or one that was saved. False if the player chose none. */
static bool begin_game(game_t *g, bool from_file)
{
    if (!from_file) {
        begin_new_game(g);
        return true;
    }

    return slots_load(g, true);
}

/* One island after another, until the player gives up, or loses one, or has won them all. */
static void play_islands(game_t *g, bool loaded)
{
    while (true) {
        play_island(g, loaded);
        loaded = false;
        g->island++;

        if (g->island_result == RESULT_WON && g->island == LAST_ISLAND) {
            scene_clear(g);
            scene_ending(g, TUNE_SCORES, STORY_ENDING);
            return;
        }

        /* The original looks for an island 11, which only a cheat can lead to. */
        if (g->island_result == RESULT_QUIT || (g->island > LAST_ISLAND && g->island_result != RESULT_LOST)) {
            return;
        }

        if (g->island_result != RESULT_SKIPPED) {
            results_end_island(g);
        }

        if (g->island_result == RESULT_LOST) {
            return;
        }
    }
}

/* PlayGame, ISLE 1000:bb85 */
static void play_game(game_t *g, bool from_file)
{
    bar_clear_messages(g);

    if (!begin_game(g, from_file)) {
        g->island_result = RESULT_QUIT;
        return;
    }

    images_load_extra(&g->images, g->assets, EXTRA_ISLAND);

    if (!from_file && g->hooks.at_game_start == NULL) {
        scene_clear(g);
        scene_island_intro(g, g->island, false);
    }

    scene_clear(g);
    colors_set_game(&g->colors);
    play_islands(g, from_file);
    results_enter_score(g);
}

/* ---- the main menu ---- */

static void draw_menu(game_t *g)
{
    static const int messages[] = {33, 7, 46, 53};

    begin_hidden(g);
    render_fill(&g->renderer, 0, 0, SCREEN_W - 1, SCREEN_H - 1, 0);
    scene_draw_clouds(g);
    render_put_centered(&g->renderer, &g->images.extra[PICTURE_FIGHT].view, 160, 170);
    render_put_centered(&g->renderer, &g->images.extra[PICTURE_NAME].view, 160, 4);
    colors_set_scheme(&g->colors, 0);
    choice_clear(g);

    for (int i = 0; i < 4; i++) {
        window_wide_button(g, 100, 108 + i * 16, 120, BUTTON_AREA, (uint8_t)(MENU_NEW + i), message(g, messages[i]));
    }

    reveal(g);
}

/* MainMenu, ISLE 1000:bcd8 */
static void main_menu(game_t *g)
{
    while (true) {
        scene_clear(g);
        sound_play_track(g, TRACK_TITLE, false, true);
        images_load_extra(&g->images, g->assets, EXTRA_TITLE);
        colors_set_game(&g->colors);
        colors_set_screen(&g->colors);
        draw_menu(g);

        switch ((menu_choice_t)(choose(g, 4) + FIRST_CHOICE)) {
        case MENU_NEW:
            play_game(g, false);
            break;
        case MENU_LOAD:
            play_game(g, true);
            break;
        case MENU_HISTORY:
            scene_history(g);
            break;
        case MENU_END:
            return;
        }
    }
}

/* ---- the opening ---- */

/* The dragons are kept off the map. */
static void begin_landing(game_t *g)
{
    static const int16_t ships[][2] = {{-70, 200}, {0, 210}, {-40, 230}, {-20, 250}};

    g->island = LAST_ISLAND;
    images_color_side(&g->images, SET_PLAYER, 4);
    images_color_side(&g->images, SET_COMPUTER, 3);
    images_color_dragon(&g->images, OWNER_PLAYER, 4);
    colors_set_side(&g->colors, OWNER_PLAYER, 0);
    colors_set_side(&g->colors, OWNER_COMPUTER, 1);
    island_load(g, LAST_ISLAND);

    for (size_t i = 0; i < sizeof ships / sizeof ships[0]; i++) {
        ship_new(g, ships[i][0], ships[i][1], OWNER_PLAYER);
    }

    keys_flush(&g->keys);
    g->dragons[OWNER_PLAYER].x = 4000;
    g->dragons[OWNER_COMPUTER].x = 4000;
    g->view_x = 0;
    g->view_y = 140;
    g->turn = 0;
    memset(g->players, 0, sizeof g->players);
    memset(&g->plan, 0, sizeof g->plan);
}

static void show_landing_turn(game_t *g)
{
    enum {
        STILL_TURNS = 60,
        LAST_VIEW_X = 32
    };

    g->players[OWNER_COMPUTER].money = 5000;
    g->players[OWNER_PLAYER].money = 5000;
    g->turn++;
    g->blink = !g->blink;
    g->turn_mod24 = (int16_t)(g->turn % TURN_PERIOD);
    g->turn_mod4 = (int16_t)(g->turn % 4);
    begin_hidden(g);
    picture_draw_map(g);
    land_grow_crops(g);
    picture_animate_tiles(g);
    picture_draw(g);

    for (int i = 1, count = g->object_count; i <= count; i++) {
        turn_object(g, i);
    }

    render_show_page(&g->renderer, g->renderer.draw_page);
    wait_speed(g);

    if (g->turn > STILL_TURNS && g->view_x < LAST_VIEW_X) {
        g->view_x++;
    }
}

/* The fleet lands on the last island: the game plays itself, until a key or for a while. Then the story begins. */
static void show_landing(game_t *g)
{
    enum {
        TURNS = 350,
        STORY_ROUNDS = 90
    };

    begin_landing(g);
    begin_hidden(g);
    scene_draw_story(g, 216, 3);
    picture_draw_map(g);
    picture_draw(g);
    reveal(g);
    bar_clear_messages(g);

    do {
        show_landing_turn(g);
    } while (!keys_waiting(&g->keys) && g->turn <= TURNS);

    begin_hidden(g);
    render_fill(&g->renderer, 0, 0, SCREEN_W - 1, SCREEN_H - 1, 0);
    scene_draw_window(g, 40, 60, 280, 180);
    scene_draw_story(g, 120, 1);
    colors_set_scheme(&g->colors, 2);
    reveal(g);
    wait_key_rounds(g, STORY_ROUNDS);
    sound_stop_tune(g);
}

/* Intro, ISLE 1000:be7d */
static void intro(game_t *g)
{
    images_load_extra(&g->images, g->assets, EXTRA_TITLE);
    colors_set_screen(&g->colors);
    scene_credits(g);
    scene_clear(g);
    sound_play_tune(g, TUNE_TITLE);
    sound_play_track(g, TRACK_TITLE, true, true);
    scene_title(g);
    scene_sail(g, 4, 0, false);
    scene_clear(g);
    colors_set_game(&g->colors);
    show_landing(g);
}

/* ---- the program ---- */

/* lng_SetLanguage, ISLE 22df:003d */
static void set_language(game_t *g, language_t language)
{
    g->language = (int8_t)language;
    g->side_names[0][0] = 0;

    for (int i = 1; i <= PEOPLE_COUNT; i++) {
        const char *name = text_people(language, i);
        size_t length = strlen(name);

        g->side_names[i][0] = (uint8_t)length;
        memcpy(&g->side_names[i][1], name, length);
    }
}

static void start(game_t *g, const assets_t *assets, const game_options_t *options)
{
    memset(g, 0, sizeof *g);
    g->assets = assets;
    g->hooks = options->hooks;
    g->folder = options->folder;
    g->random_seed = options->seed;
    g->key_repeat = options->key_repeat;
    g->game_speed = 1;
    g->detail_level = 3;
    g->cheat_level = 2;
    keys_init(&g->keys);
    mouse_init(&g->mouse, host_has_mouse(), options->keyboard);
    render_init(&g->renderer);
    colors_init(&g->colors);
    sound_init(&g->sound, options->speaker ? DEVICE_SPEAKER : DEVICE_ADLIB);
    g->sound.effects_on = true;
    set_language(g, options->hebrew ? HEBREW : ENGLISH);
    results_load_scores(g);
}

int game_run(const assets_t *assets, const game_options_t *options)
{
    static game_t game;
    game_t *g = &game;
    char error[256];

    start(g, assets, options);

    if (!images_init(&g->images, assets, error, sizeof error)) {
        host_show_error(error);
        return 1;
    }

    if (!options->skip_intro) {
        intro(g);
    }

    if (g->hooks.at_game_start != NULL) {
        play_game(g, false);
    } else {
        main_menu(g);
    }

    images_free(&g->images);
    host_set_mouse_mode(HOST_MOUSE_OFF);
    return 0;
}
