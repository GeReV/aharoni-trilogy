/* The table of best scores and its file. It works in a folder that it is given. */
#include <stdio.h>
#include <stdlib.h>

#include "isle/game/scenes.h"
#include "isle/game/scores.h"
#include "tests/isle/c/small_game.h"

static char path[600];

static void write_file(const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "wb");

    CHECK(f != NULL && fwrite(bytes, 1, size, f) == size && fclose(f) == 0);
}

static size_t read_file(uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "rb");
    size_t count = 0;

    if (f != NULL) {
        count = fread(bytes, 1, size, f);
        fclose(f);
    }

    return count;
}

static void make_table(uint8_t bytes[SCORE_FILE_SIZE])
{
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        uint8_t *entry = &bytes[(size_t)i * 17];

        memset(entry, 0, 17);
        entry[0] = (uint8_t)(10 - i);
        entry[1] = 1;
        entry[4] = 2;
        entry[5] = 'A';
        entry[6] = (uint8_t)('A' + i);
        entry[9] = '#'; /* left over */
    }
}

static void it_reads_and_writes_the_same(void)
{
    uint8_t bytes[SCORE_FILE_SIZE], again[SCORE_FILE_SIZE + 1];
    score_table_t table;

    make_table(bytes);
    write_file(bytes, sizeof bytes);
    CHECK(SCORE_FILE_SIZE == 170 && scores_load(&table, path, ENGLISH) == SCORES_READ);
    CHECK(table.entries[0].points == 266 && table.entries[9].points == 257 && table.entries[9].name[2] == 'J');
    remove(path);
    CHECK(scores_save(&table, path) && read_file(again, sizeof again) == 170 && memcmp(bytes, again, 170) == 0);
}

static void without_a_file_it_is_new(void)
{
    score_table_t table;

    remove(path);
    memset(&table, 9, sizeof table);
    CHECK(scores_load(&table, path, ENGLISH) == SCORES_MISSING);
    CHECK(table.entries[0].points == 0 && table.entries[9].name[0] == strlen(text_message(ENGLISH, 15)));
    CHECK(scores_load(&table, path, HEBREW) == SCORES_MISSING);
    CHECK(table.entries[9].name[0] == strlen(text_message(HEBREW, 15)));
}

static void other_files_are_foreign(void)
{
    static const size_t sizes[] = {0, 140, 169, 171};
    uint8_t bytes[171] = {1, 2, 3};
    score_table_t table;

    for (size_t i = 0; i < 4; i++) {
        write_file(bytes, sizes[i]);
        CHECK(scores_load(&table, path, ENGLISH) == SCORES_FOREIGN && table.entries[0].points == 0);
    }

    CHECK(scores_load(&table, ".", ENGLISH) != SCORES_READ); /* a folder */
}

static void it_cannot_be_written(void)
{
    score_table_t table = {{{0}}};

    CHECK(!scores_save(&table, "no/such/folder/score.dat"));
}

static void start(void)
{
    uint8_t bytes[SCORE_FILE_SIZE];

    small_game_start(false);
    make_table(bytes);
    write_file(bytes, sizeof bytes);
    scores_load(&g.scores, path, ENGLISH);
    memset(g.settings.player_name, ' ', sizeof g.settings.player_name); /* as typing leaves it */
}

static void a_result_finds_its_line(void)
{
    static const uint8_t name[NAME_SIZE] = {3, 'N', 'E', 'W'};

    start();
    CHECK(!scores_add(&g, 257, name) && !scores_add(&g, 0, name));
    CHECK(scores_add(&g, 263, name));
    CHECK(g.scores.entries[2].points == 264 && g.scores.entries[3].points == 263 && g.scores.entries[4].points == 263);
    CHECK(g.scores.entries[4].name[0] == 3 && g.scores.entries[4].name[3] == 'W' && g.scores.entries[4].name[5] == '#');
    CHECK(g.scores.entries[3].name[2] == 'D' && g.scores.entries[5].points == 262 && g.scores.entries[9].points == 258);
}

/* Defect 3. */
static void the_best_of_all_is_lost(void)
{
    static const uint8_t name[NAME_SIZE] = {13, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M'};

    start();
    g.enemy_people = 3;
    g.pointer_x = 0x0201;
    g.pointer_y = 0x0403;
    g.any_reserve = 1;
    CHECK(scores_add(&g, 0x01020304, name));
    CHECK(g.scores.entries[1].points == 266 && g.scores.entries[9].points == 258);
    CHECK(g.scores.entries[0].points == 0 && g.scores.entries[0].name[0] == 0);
    CHECK(g.scores.entries[0].name[7] == 1 && g.scores.entries[0].name[9] == 1 && g.scores.entries[0].name[12] == 4);
    CHECK(g.enemy_people == 0x0403 && g.dragons_met == 3 && g.unused[0] == 2 && g.unused[1] == 1);
    CHECK(g.unused[2] == 12 && g.unused[3] == 'A' && g.any_reserve == 'G' && g.enemy_builds == 'H');
    CHECK(g.pointer_x == ('I' | 'J' << 8) && g.pointer_y == ('K' | 'L' << 8));

    CHECK(scores_add(&g, 0x01020303, name)); /* the variables now hold a better one: this one is seen */
    CHECK(g.scores.entries[0].points == 0x01020303 && g.scores.entries[0].name[0] == 12);
}

static void impossible_names_are_drawn(void)
{
    start();
    g.scores.entries[0].name[0] = 171;
    g.scores.entries[5].name[0] = 255;
    g.scores.entries[9].name[0] = 255;
    g.scores.entries[9].points = INT32_MIN;
    headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 5000);
    scene_history(&g);
    CHECK(headless_present_count() > 10);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_scores FOLDER\n");
        return 2;
    }

    snprintf(path, sizeof path, "%s/isle_test_scores.dat", argv[1]);
    it_reads_and_writes_the_same();
    without_a_file_it_is_new();
    other_files_are_foreign();
    it_cannot_be_written();
    a_result_finds_its_line();
    the_best_of_all_is_lost();
    impossible_names_are_drawn();
    remove(path);
    return check_result();
}
