/* test_scores: the file "hiscores", read and written as the original does. Run with an empty folder. */
#include <stdio.h>
#include <string.h>

#include "skate/game/scores.h"
#include "tests/common/check.h"

enum {
    FILE_SIZE = 140
};

static char folder[400];

static const char *path_of(const char *name)
{
    static char path[512];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    return path;
}

static void write_file(const char *name, const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path_of(name), "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        fwrite(bytes, 1, size, f);
        fclose(f);
    }
}

static bool is_empty(const score_table_t *t)
{
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        if (t->scores[i] != 0 || t->names[i][0] != 10 || memcmp(&t->names[i][1], "          ", 10) != 0) {
            return false;
        }
    }
    return true;
}

static void test_layout(void)
{
    uint8_t bytes[FILE_SIZE];
    for (int i = 0; i < SCORE_ENTRIES; i++) {
        uint32_t score = 1000u * (uint32_t)(10 - i) + 0x01020300u;
        for (int b = 0; b < 4; b++) {
            bytes[i * 14 + b] = (uint8_t)(score >> (8 * b));
        }
        memcpy(&bytes[i * 14 + 4], "ABCDEFGHIJ", 10);
        bytes[i * 14 + 4] = (uint8_t)('0' + i);
    }
    write_file("hiscores", bytes, sizeof bytes);
    score_table_t t;
    CHECK(scores_load(&t, path_of("hiscores")));
    CHECK(t.scores[1] == 0x01020300 + 10000 && t.scores[10] == 0x01020300 + 1000);
    CHECK(t.names[1][0] == 10 && memcmp(&t.names[1][1], "0BCDEFGHIJ", 10) == 0 && t.names[10][1] == '9');

    CHECK(scores_save(&t, path_of("again")));
    FILE *f = fopen(path_of("again"), "rb");
    uint8_t back[FILE_SIZE + 1];
    size_t got = f != NULL ? fread(back, 1, sizeof back, f) : 0;
    if (f != NULL) {
        fclose(f);
    }
    CHECK(got == FILE_SIZE && memcmp(back, bytes, FILE_SIZE) == 0);
}

static void test_broken_files(void)
{
    score_table_t t;
    remove(path_of("none"));
    CHECK(!scores_load(&t, path_of("none")) && is_empty(&t));
    uint8_t bytes[FILE_SIZE];
    memset(bytes, 7, sizeof bytes);
    write_file("short", bytes, FILE_SIZE - 1);
    CHECK(!scores_load(&t, path_of("short")) && is_empty(&t));
    write_file("zero", bytes, 0);
    CHECK(!scores_load(&t, path_of("zero")) && is_empty(&t));

    memset(bytes, 0xFF, sizeof bytes);
    write_file("ff", bytes, FILE_SIZE);
    CHECK(scores_load(&t, path_of("ff")));
    CHECK(t.scores[5] == -1 && t.names[5][0] == 10 && t.names[5][10] == 0xFF);
    uint8_t text[SCORE_TEXT_SIZE];
    scores_text(text, t.scores[5]);
    CHECK(text[0] == 7 && memcmp(&text[1], "     -1", 7) == 0);
    scores_text(text, INT32_MIN);
    CHECK(text[0] == 10 && memcmp(&text[1], "-214748364", 10) == 0); /* Str into a String[10] */

    char missing[512];
    snprintf(missing, sizeof missing, "%s/no/such/folder/hiscores", folder);
    CHECK(!scores_save(&t, missing));
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_scores EMPTY_FOLDER\n");
        return 2;
    }
    snprintf(folder, sizeof folder, "%s", argv[1]);
    test_layout();
    test_broken_files();
    return check_result();
}
