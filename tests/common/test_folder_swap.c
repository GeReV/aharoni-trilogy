/* test_folder_swap: the player's old folder, with their edits, is never lost. */
#include <stdio.h>
#include <string.h>

#include "common/folder_swap.h"
#include "host/files.h"
#include "tests/common/check.h"

#define ROOT "t_folder_swap"
#define ART ROOT "/art"
#define MARKER "made.tmp"

static char error[1024]; /* a path that is too long fits */

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL);

    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static bool has_text(const char *path, const char *text)
{
    char found[64] = {0};
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(found, 1, sizeof found - 1, file);
    fclose(file);
    return size == strlen(text) && memcmp(found, text, size) == 0;
}

static bool is_there(const char *path)
{
    return files_kind(path) != FILE_KIND_NONE;
}

static bool has_art(const char *folder)
{
    char path[FOLDER_SWAP_MAX_PATH + 16];

    snprintf(path, sizeof path, "%s/art.txt", folder);
    return files_kind(path) == FILE_KIND_FILE;
}

static const folder_swap_rules_t rules = {MARKER, "made by the test", has_art};

static void make_folder(const char *folder, const char *file, const char *text)
{
    char path[200];

    CHECK(files_make_directory(folder));
    snprintf(path, sizeof path, "%s/%s", folder, file);
    write_file(path, text);
}

static folder_swap_t fresh_start(void)
{
    folder_swap_t swap;

    CHECK(files_remove_tree(ROOT));
    CHECK(files_make_directory(ROOT));
    error[0] = '\0';
    CHECK(folder_swap_init(&swap, &rules, ART, error, sizeof error));
    return swap;
}

static void check_only_the_art_is_left(void)
{
    CHECK(!is_there(ART ".new"));
    CHECK(!is_there(ART ".old"));
    CHECK(!is_there(ART "/" MARKER));
}

static void a_new_folder_takes_the_place(void)
{
    folder_swap_t swap = fresh_start();

    CHECK(folder_swap_begin(&swap, error, sizeof error));
    CHECK(strcmp(swap.fresh, ART ".new") == 0);
    CHECK(is_there(ART ".new/" MARKER));
    write_file(ART ".new/art.txt", "new");
    CHECK(folder_swap_end(&swap, error, sizeof error));
    CHECK(has_text(ART "/art.txt", "new"));
    check_only_the_art_is_left();
}

static void a_new_folder_replaces_the_old_one(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART, "art.txt", "old");
    CHECK(folder_swap_begin(&swap, error, sizeof error));
    CHECK(has_text(ART "/art.txt", "old"));
    write_file(ART ".new/art.txt", "new");
    CHECK(folder_swap_end(&swap, error, sizeof error));
    CHECK(has_text(ART "/art.txt", "new"));
    check_only_the_art_is_left();
}

static void giving_up_leaves_the_old_folder(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART, "art.txt", "old");
    CHECK(folder_swap_begin(&swap, error, sizeof error));
    write_file(ART ".new/half.txt", "half");
    folder_swap_cancel(&swap);
    CHECK(has_text(ART "/art.txt", "old"));
    check_only_the_art_is_left();
}

/* The new folder is gone, so it cannot be renamed: by then the old one has been moved aside. */
static void the_old_folder_returns_when_the_last_step_fails(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART, "art.txt", "old");
    CHECK(folder_swap_begin(&swap, error, sizeof error));
    CHECK(files_remove_tree(ART ".new"));
    CHECK(!folder_swap_end(&swap, error, sizeof error));
    CHECK_STR_CONTAINS(error, "cannot rename " ART ".new");
    CHECK(has_text(ART "/art.txt", "old"));
    check_only_the_art_is_left();
}

static void an_interrupted_swap_is_undone(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART ".old", "art.txt", "old");
    write_file(ART ".old/" MARKER, "");
    CHECK(files_make_directory(ART)); /* an empty folder is no reason to lose the old one */
    CHECK(folder_swap_restore(&swap, error, sizeof error));
    CHECK(has_text(ART "/art.txt", "old"));
    check_only_the_art_is_left();
}

static void restoring_leaves_what_is_not_ours(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART ".old", "art.txt", "a copy the player made");
    CHECK(folder_swap_restore(&swap, error, sizeof error));
    CHECK(!is_there(ART));

    write_file(ART ".old/" MARKER, "");
    CHECK(remove(ART ".old/art.txt") == 0); /* ours, but no art */
    CHECK(folder_swap_restore(&swap, error, sizeof error));
    CHECK(!is_there(ART));

    make_folder(ART, "art.txt", "in place");
    write_file(ART ".old/art.txt", "old");
    CHECK(folder_swap_restore(&swap, error, sizeof error));
    CHECK(has_text(ART "/art.txt", "in place"));
}

static void folders_of_the_player_stay(void)
{
    static const char *const names[] = {ART ".new", ART ".old"};
    char path[200];

    for (int i = 0; i < 2; i++) {
        folder_swap_t swap = fresh_start();
        make_folder(ART, "art.txt", "old");
        make_folder(names[i], "mine.txt", "mine");
        snprintf(path, sizeof path, "%s/mine.txt", names[i]);
        CHECK(!folder_swap_begin(&swap, error, sizeof error));
        CHECK_STR_CONTAINS(error, "is in the way");
        CHECK_STR_CONTAINS(error, names[i]);
        CHECK(has_text(path, "mine"));
        CHECK(has_text(ART "/art.txt", "old"));
    }
}

static void our_leftovers_go(void)
{
    folder_swap_t swap = fresh_start();

    make_folder(ART ".new", MARKER, "");
    write_file(ART ".new/junk", "junk");
    make_folder(ART ".old", MARKER, "");
    CHECK(folder_swap_begin(&swap, error, sizeof error));
    CHECK(!is_there(ART ".new/junk"));
    CHECK(!is_there(ART ".old"));
}

static void names_are_checked(void)
{
    char path[FOLDER_SWAP_MAX_PATH + 1];
    folder_swap_t swap;

    CHECK(folder_swap_init(&swap, &rules, "a/b//", error, sizeof error));
    CHECK(strcmp(swap.folder, "a/b") == 0 && strcmp(swap.old, "a/b.old") == 0);
    CHECK(folder_swap_init(&swap, &rules, "/", error, sizeof error));
    CHECK(strcmp(swap.folder, "/") == 0);

    memset(path, 'x', sizeof path);
    path[FOLDER_SWAP_MAX_PATH - sizeof ".new"] = '\0';
    CHECK(folder_swap_init(&swap, &rules, path, error, sizeof error));
    CHECK(strlen(swap.fresh) == FOLDER_SWAP_MAX_PATH - 1);
    path[FOLDER_SWAP_MAX_PATH - sizeof ".new"] = 'x';
    path[FOLDER_SWAP_MAX_PATH - sizeof ".new" + 1] = '\0';
    CHECK(!folder_swap_init(&swap, &rules, path, error, sizeof error));
    CHECK_STR_CONTAINS(error, "the path is too long");
}

int main(void)
{
    a_new_folder_takes_the_place();
    a_new_folder_replaces_the_old_one();
    giving_up_leaves_the_old_folder();
    the_old_folder_returns_when_the_last_step_fails();
    an_interrupted_swap_is_undone();
    restoring_leaves_what_is_not_ours();
    folders_of_the_player_stay();
    our_leftovers_go();
    names_are_checked();
    CHECK(files_remove_tree(ROOT));
    return check_result();
}
