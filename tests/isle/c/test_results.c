/* What an island brought, and the table of best scores. It works in a folder that it is given. */
#include <stdio.h>

#include "host/files.h"
#include "isle/game/results.h"
#include "isle/game/scores.h"
#include "tests/isle/c/small_game.h"

static const char *folder;
static char path[600];

static void start(void)
{
    static const uint8_t name[] = {3, 'N', 'E', 'W'};

    small_game_start(false);
    g.folder = folder;
    memcpy(g.settings.player_name, name, sizeof name);
}

static long size_of_file(void)
{
    FILE *f = fopen(path, "rb");

    if (f == NULL) {
        return -1;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);

    fclose(f);
    return size;
}

static void write_table(size_t size)
{
    uint8_t bytes[SCORE_FILE_SIZE] = {0};

    for (int i = 0; i < SCORE_ENTRIES; i++) {
        bytes[(size_t)i * 17 + 1] = (uint8_t)(20 - i); /* 5120 to 2816 */
    }

    FILE *f = fopen(path, "wb");

    CHECK(f != NULL && fwrite(bytes, 1, size, f) == size && fclose(f) == 0);
}

static void a_score_is_kept(void)
{
    start();
    write_table(SCORE_FILE_SIZE);
    results_load_scores(&g);
    CHECK(!g.scores_locked && !notice_is_shown(&g.notice, host_time_ms()));
    g.settings.score = 5000;
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 20000);
    results_enter_score(&g);
    CHECK(g.scores.entries[1].points == 5000 && g.scores.entries[1].name[1] == 'N');
    results_load_scores(&g);
    CHECK(g.scores.entries[1].points == 5000);

    uint32_t before = host_time_ms();

    g.settings.score = 1; /* not among them: nothing is shown */
    results_enter_score(&g);
    CHECK(host_time_ms() == before);
}

/* The bonus is entered in full, but another program's file stays as it is. */
static void a_foreign_file_is_left_alone(void)
{
    start();
    write_table(100);
    results_load_scores(&g);
    CHECK(g.scores_locked && notice_is_shown(&g.notice, host_time_ms()));
    g.settings.score = 5000;
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 20000);
    results_enter_score(&g);
    CHECK(size_of_file() == 100);
}

static void what_cannot_be_written_is_told(void)
{
    start();
    g.folder = "no/such/folder";
    results_load_scores(&g);
    CHECK(!g.scores_locked);
    g.scores.entries[0].points = 9000;
    g.settings.score = 5000;
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 20000);
    results_enter_score(&g);
    CHECK(strcmp(g.notice.text, "SCORES NOT SAVED") == 0);
}

typedef struct bonus {
    int difficulty, years, won, lost, humanity;
    int32_t time, fight, human;
} bonus_t;

static void bonuses(void)
{
    static const bonus_t cases[] = {
        {0, 0, 0, 0, 0, 1666, 0, 0},          {0, 150, 3, 1, 0, 1666, 625, 0},
        {0, 151, 0, 5, -4, 1655, 0, 0},       {1, 1000, 1, 1, 2, 375, 625, 1000},
        {2, 750, 13, 0, 1, 1000, 2500, 1000}, {2, 750, 14, 0, 40, 1000, -2181, -25536}, /* 16-bit products */
        {0, 32767, 27, 1, 0, 7, 23, 0},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const bonus_t *b = &cases[i];
        bonuses_t got;

        start();
        g.settings.difficulty = (int16_t)b->difficulty;
        g.settings.island_years = (int16_t)b->years;
        g.settings.fights_won = (int16_t)b->won;
        g.settings.fights_lost = (int16_t)b->lost;
        g.settings.humanity = (int16_t)b->humanity;
        got = results_bonuses(&g.settings);
        CHECK(got.time == b->time && got.fight == b->fight && got.humanity == b->human);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_results FOLDER\n");
        return 2;
    }

    folder = argv[1];
    files_make_directory(folder);
    snprintf(path, sizeof path, "%s/score.dat", folder);
    a_score_is_kept();
    a_foreign_file_is_left_alone();
    what_cannot_be_written_is_told();
    bonuses();
    files_remove_tree(folder);
    return check_result();
}
