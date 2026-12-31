/* A new game from the main menu, with the made-up art of tests/isle/tools/make_fixture.py: the difficulty that the player
 * chooses. It works in a folder that it is given. */
#include <stdio.h>
#include <stdlib.h>

#include "host/files.h"
#include "host/headless/host_headless.h"
#include "isle/game/modes.h"
#include "isle/game/play.h"
#include "isle/game/results.h"
#include "isle/game/saves.h"
#include "tests/common/check.h"

enum {
    HARDEST = 2,
    MOST_CHOICES = 2000
};

/* The menu's first line, no name, the first flag and race, and the last difficulty. */
static const uint8_t begin[] = {SC_ENTER, SC_ENTER, SC_ENTER, SC_ENTER, SC_RIGHT, SC_RIGHT, SC_ENTER, 0};
/* The menu's last line. */
static const uint8_t end[] = {SC_DOWN, SC_DOWN, SC_DOWN, SC_ENTER, 0};

static const char *folder;
static const uint8_t *next_key;
static int expected, islands, choices;

static void answer(game_t *g, game_place_t place, void *context)
{
    (void)context;

    if (place != PLACE_CHOICE || keys_waiting(&g->keys)) {
        return;
    }

    if (++choices > MOST_CHOICES) {
        fprintf(stderr, "the game does not go on\n");
        exit(1);
    }

    uint8_t key = *next_key != 0 ? *next_key++ : SC_ESC;

    keys_press(&g->keys, key);
    keys_release(&g->keys, key);
}

static void press(game_t *g, uint8_t key)
{
    host_event_t event = {0};

    event.type = HOST_EVENT_KEY_DOWN;
    event.scan_code = key;
    CHECK(modes_take_key(g, &event));
}

/* The first turn on the island. */
static void look_at_island(game_t *g, void *context)
{
    static const uint8_t title[SAVE_TITLE_SIZE] = {1, 'T'};
    static const uint8_t switches[] = {SC_F5, SC_F5, SC_F9, SC_F9};

    (void)context;

    if (islands++ > 0) {
        return;
    }

    CHECK(headless_has_sound_driver() && g->sound.tune == 0); /* no scene's tune is left for F7 */
    CHECK(g->settings.difficulty == expected);
    CHECK(g->settings.enemy_bonus == 20 * expected); /* 64ths of a dollar more a turn for the computer */

    for (size_t i = 0; i < sizeof switches; i++) {
        press(g, switches[i]);
        CHECK(g->settings.difficulty == expected);
    }

    g->settings.island_years = 100;
    CHECK(results_bonuses(g).time == 5000 / (3 - expected));

    CHECK(saves_write(g, 1, title));
    g->settings.difficulty = 1;
    CHECK(saves_read(g, 1) == SAVE_READ && g->settings.difficulty == expected);

    g->island_result = RESULT_QUIT;
    next_key = end;
}

static void play(const assets_t *assets, bool original, bool no_fixes, int difficulty)
{
    game_options_t options = {0};

    options.seed = 1;
    options.folder = folder;
    options.keyboard = true;
    options.skip_intro = true;
    options.original = original;
    options.no_fixes = no_fixes;
    options.hooks.step = answer;
    options.hooks.before_input = look_at_island;
    next_key = begin;
    expected = difficulty;
    islands = choices = 0;
    CHECK(game_run(assets, &options) == 0);
    CHECK(islands == 1);
    CHECK(!headless_has_sound_driver() && headless_sound_lock_depth() == 0);
}

int main(int argc, char **argv)
{
    char error[512];

    if (argc != 2) {
        fprintf(stderr, "usage: test_new_game FOLDER\n");
        return 2;
    }

    folder = argv[1];
    files_make_directory(folder);

    assets_t *assets = assets_load("fixtures/valid", error, sizeof error);

    if (assets == NULL) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }

    host_set_picture_size(SCREEN_W, SCREEN_H);
    headless_set_time_limit(host_time_ms() + 3600000);
    play(assets, true, false, 0); /* defect 1: the answer is dropped */
    play(assets, false, true, 0);
    play(assets, false, false, HARDEST);
    assets_free(assets);
    files_remove_tree(folder);
    return check_result();
}
