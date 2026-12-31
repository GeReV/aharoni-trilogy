/* test_art_folder: which folder has a game's art, and what may be replaced. */
#include "common/art_folder.h"

#include <stdio.h>
#include <string.h>

#include "common/folder_swap.h"
#include "common/manifest.h"
#include "host/files.h"
#include "tests/common/check.h"

#define ROOT "t_art_folder"
#define PROGRAM ROOT "/a/b/" /* so that the two folders above it are the test's own */

static char error[2048];
static int extractions;
static bool extraction_works;

static bool is_ours(const char *folder);

static bool extract(const char *data, const char *fresh, char *text, size_t size)
{
    char path[600];
    FILE *file;

    extractions++;

    if (!extraction_works) {
        snprintf(text, size, "no art in %s", data);
        return false;
    }

    snprintf(path, sizeof path, "%s/" MANIFEST_NAME, fresh);
    file = fopen(path, "wb");

    if (file == NULL) {
        return false;
    }

    fputs("{\"game\": \"ours\"}", file);
    fclose(file);
    return true;
}

static const char *const data_names[] = {"FIRST.DAT", "SECOND.DAT", NULL};
static const art_source_t source = {"ours", data_names, {"made.tmp", "made by the test", is_ours}, extract};

static bool is_ours(const char *folder)
{
    return art_folder_owner(&source, folder) == ART_OURS;
}

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL);

    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static void make_art(const char *folder, const char *manifest)
{
    char path[200];

    files_make_directory(folder); /* it may be there */
    snprintf(path, sizeof path, "%s/" MANIFEST_NAME, folder);
    write_file(path, manifest);
}

static void begin(void)
{
    files_remove_tree(ROOT);
    CHECK(files_make_directory(ROOT) && files_make_directory(ROOT "/a") && files_make_directory(ROOT "/a/b"));
    extractions = 0;
    extraction_works = true;
    error[0] = '\0';
}

static bool finds(const char *folder)
{
    const char *found = art_folder_find(&source, PROGRAM, error, sizeof error);

    return found != NULL && strcmp(found, folder) == 0;
}

static void test_owner(void)
{
    begin();
    CHECK(art_folder_owner(&source, ROOT "/art") == ART_NONE);
    make_art(ROOT "/art", "{\"game\": \"ours\"}");
    CHECK(art_folder_owner(&source, ROOT "/art") == ART_OURS);
    make_art(ROOT "/art", "{\"game\": \"another\"}");
    CHECK(art_folder_owner(&source, ROOT "/art") == ART_OTHER);
    make_art(ROOT "/art", "{\"version\": 1}");
    CHECK(art_folder_owner(&source, ROOT "/art") == ART_OTHER);
    make_art(ROOT "/art", "{\"game\": ");
    CHECK(art_folder_owner(&source, ROOT "/art") == ART_UNREADABLE);
}

/* A game older than the name in the manifest takes those without one for its own. */
static void test_unnamed_art(void)
{
    begin();
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_NONE);
    make_art(ROOT "/art", "{\"version\": 1}");
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_OURS);
    CHECK(art_manifest_owner(ROOT "/art", "ours", false) == ART_OTHER);
    make_art(ROOT "/art", "{\"game\": \"ours\"}");
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_OURS);
    make_art(ROOT "/art", "{\"game\": \"another\"}");
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_OTHER);
    make_art(ROOT "/art", "{\"game\": 5}");
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_OTHER);
    make_art(ROOT "/art", "{\"game\": ");
    CHECK(art_manifest_owner(ROOT "/art", "ours", true) == ART_UNREADABLE);
}

/* Beside the program, then up to two folders above it. The current folder comes before all: test_app.py checks that, since
 * this test may run where somebody's own assets folder is. */
static void test_find_in_order(void)
{
    begin();
    make_art(ROOT "/assets", "{\"game\": \"ours\"}");
    CHECK(finds(PROGRAM "../../assets"));
    make_art(ROOT "/a/assets", "{\"game\": \"ours\"}");
    CHECK(finds(PROGRAM "../assets"));
    make_art(ROOT "/a/b/assets", "{\"game\": \"ours\"}");
    CHECK(finds(PROGRAM "assets"));
    CHECK(extractions == 0);
}

static void test_another_games_art_is_passed_over(void)
{
    begin();
    make_art(PROGRAM "assets", "{\"game\": \"another\"}");
    make_art(ROOT "/assets", "{\"game\": \"ours\"}");
    CHECK(finds(PROGRAM "../../assets"));

    make_art(ROOT "/assets", "{\"game\": \"another\"}");
    CHECK(art_folder_find(&source, PROGRAM, error, sizeof error) == NULL);
    CHECK(strstr(error, PROGRAM "assets has the art of another game.") == error);
    CHECK(strstr(error, "no FIRST.DAT in the current folder") != NULL && strstr(error, PROGRAM "\n") != NULL);
}

/* Perhaps a slip in our own manifest, which the loader will report. */
static void test_an_unreadable_manifest_is_taken(void)
{
    begin();
    make_art(PROGRAM "assets", "{\"game\": ");
    CHECK(finds(PROGRAM "assets") && extractions == 0);
}

static void test_find_extracts(void)
{
    char data[512], art[512];

    begin();
    CHECK(files_make_directory(ROOT "/a/orig"));
    write_file(ROOT "/a/orig/first.dat", "x"); /* in lower case */
    CHECK(art_folder_find_data(&source, PROGRAM, data, sizeof data, art, sizeof art));
    CHECK(strcmp(data, PROGRAM "../orig/") == 0 && strcmp(art, PROGRAM "../assets") == 0);

    extraction_works = false;
    CHECK(art_folder_find(&source, PROGRAM, error, sizeof error) == NULL && strstr(error, "no art in ") == error);
    CHECK(files_kind(ROOT "/a/assets") == FILE_KIND_NONE && files_kind(ROOT "/a/assets.new") == FILE_KIND_NONE);
    extraction_works = true;
    CHECK(finds(PROGRAM "../assets") && extractions == 2);
    CHECK(finds(PROGRAM "../assets") && extractions == 2);
}

/* Then only the current folder is searched. */
static void test_the_programs_folder_is_unknown(void)
{
    begin();
    make_art(PROGRAM "assets", "{\"game\": \"ours\"}");
    CHECK(art_folder_find(&source, "", error, sizeof error) == NULL);
    CHECK(strstr(error, "There is no assets folder of this game") == error);
}

static void test_a_path_that_is_too_long(void)
{
    char program[700];

    begin();
    memset(program, 'x', sizeof program);
    program[sizeof program - 2] = '/';
    program[sizeof program - 1] = '\0';
    CHECK(art_folder_find(&source, program, error, sizeof error) == NULL && error[0] != '\0');
}

static void test_folder_for(void)
{
    static const char *const cases[][2] = {
        {"games/orig", "games/assets"},
        {"games/ORIG/", "games/assets"},
        {"orig", "assets"},
        {"games", "games/assets"},
        {"games//", "games/assets"},
        {"/", "/assets"},
        {"C:\\GAME\\orig", "C:\\GAME\\assets"},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char art[100];

        art_folder_for(cases[i][0], art, sizeof art);
        CHECK(strcmp(art, cases[i][1]) == 0);
    }
}

static bool extracts(bool force)
{
    return art_folder_extract(&source, "data", ROOT "/art", force, error, sizeof error);
}

static void test_what_is_replaced(void)
{
    begin();
    CHECK(extracts(false));
    CHECK(!extracts(false) && strstr(error, "--force") != NULL);
    CHECK(extracts(true) && extractions == 2);

    write_file(ROOT "/art/SECOND.DAT", "the only copy");
    CHECK(!extracts(true) && strstr(error, "SECOND.DAT") != NULL &&
          files_kind(ROOT "/art/SECOND.DAT") == FILE_KIND_FILE);

    make_art(ROOT "/art", "{\"game\": \"another\"}");
    CHECK(!extracts(true) && strstr(error, "another game") != NULL);
    make_art(ROOT "/art", "{");
    CHECK(!extracts(true) && strstr(error, "cannot be read") != NULL);

    files_remove_tree(ROOT "/art");
    CHECK(files_make_directory(ROOT "/art"));
    CHECK(extracts(false)); /* an empty folder */
    files_remove_tree(ROOT "/art");
    CHECK(files_make_directory(ROOT "/art"));
    write_file(ROOT "/art/letter.txt", "x");
    CHECK(!extracts(true) && strstr(error, "is not an assets folder") != NULL);
    files_remove_tree(ROOT "/art");
    write_file(ROOT "/art", "x");
    CHECK(!extracts(true) && strstr(error, "is not a folder") != NULL);
    CHECK(extractions == 3);
}

static void test_a_failure_keeps_the_old_art(void)
{
    begin();
    CHECK(extracts(false));
    write_file(ROOT "/art/edited.txt", "x");
    extraction_works = false;
    CHECK(!extracts(true) && strcmp(error, "no art in data") == 0);
    CHECK(files_kind(ROOT "/art/edited.txt") == FILE_KIND_FILE && files_kind(ROOT "/art.new") == FILE_KIND_NONE);
}

int main(void)
{
    test_owner();
    test_unnamed_art();
    test_find_in_order();
    test_another_games_art_is_passed_over();
    test_an_unreadable_manifest_is_taken();
    test_find_extracts();
    test_the_programs_folder_is_unknown();
    test_a_path_that_is_too_long();
    test_folder_for();
    test_what_is_replaced();
    test_a_failure_keeps_the_old_art();
    files_remove_tree(ROOT);
    return check_result();
}
