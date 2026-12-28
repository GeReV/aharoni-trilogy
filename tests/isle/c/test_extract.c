/* test_extract: what the extractor refuses, with made-up folders. The art itself is compared in
 * tests/isle/tools/test_extract.py, which needs the player's files. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "host/files.h"
#include "isle/extract/blocks.h"
#include "isle/extract/extract.h"
#include "tests/common/check.h"

#define ROOT "t_isle"
#define ASSETS ROOT "/assets"
#define MANIFEST ASSETS "/manifest.jsn"
#define NO_DATA ROOT "/nowhere"

static char error[512];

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

/* An assets folder with this manifest (NULL: none) and a file of the player's. */
static void make_assets(const char *manifest)
{
    CHECK(files_remove_tree(ROOT));
    CHECK(files_make_directory(ROOT));
    CHECK(files_make_directory(ASSETS));
    write_file(ASSETS "/mine.png", "mine");

    if (manifest != NULL) {
        write_file(MANIFEST, manifest);
    }
}

static void refuses(const char *manifest, bool force, const char *why)
{
    make_assets(manifest);
    CHECK(!extract_assets(NO_DATA, ASSETS, force, error, sizeof error));
    CHECK_STR_CONTAINS(error, why);
    CHECK_STR_CONTAINS(error, ASSETS);
    CHECK(has_text(ASSETS "/mine.png", "mine"));
    CHECK(manifest == NULL || has_text(MANIFEST, manifest));
    CHECK(files_kind(ASSETS ".new") == FILE_KIND_NONE);
    CHECK(files_kind(ASSETS ".old") == FILE_KIND_NONE);
}

static void the_manifest_tells_whose_folder_it_is(void)
{
    CHECK(files_remove_tree(ROOT));
    CHECK(assets_owner(ASSETS) == ASSETS_NONE);
    make_assets(NULL);
    CHECK(assets_owner(ASSETS) == ASSETS_NONE);
    make_assets("{\"game\": \"isle\"}");
    CHECK(assets_owner(ASSETS) == ASSETS_OURS);
    make_assets("{\"version\": 1}");
    CHECK(assets_owner(ASSETS) == ASSETS_OTHER);
    make_assets("{\"game\": \"skate\"}");
    CHECK(assets_owner(ASSETS) == ASSETS_OTHER);
    make_assets("{\"game\": 7}");
    CHECK(assets_owner(ASSETS) == ASSETS_OTHER);
    make_assets("[]");
    CHECK(assets_owner(ASSETS) == ASSETS_OTHER);
    make_assets("{broken");
    CHECK(assets_owner(ASSETS) == ASSETS_UNREADABLE);
    make_assets("");
    CHECK(assets_owner(ASSETS) == ASSETS_UNREADABLE);
}

static void folders_with_something_in_them_stay(void)
{
    refuses("{\"game\": \"isle\"}", false, "--force");
    refuses("{\"version\": 1}", false, "another game");
    refuses("{\"version\": 1}", true, "another game");
    refuses("{\"game\": \"skate\"}", true, "another game");
    refuses("{\"version\": 1}", true, "--assets");
    refuses("{broken", true, "manifest.jsn");
    refuses(NULL, true, "not an assets folder");
}

static void missing_data_changes_nothing(void)
{
    make_assets("{\"game\": \"isle\"}");
    CHECK(!extract_assets(NO_DATA, ASSETS "/", true, error, sizeof error));
    CHECK_STR_CONTAINS(error, "IMAGES.RSC");
    CHECK_STR_CONTAINS(error, NO_DATA);
    CHECK(has_text(ASSETS "/mine.png", "mine"));
}

static void a_folder_of_the_players_is_not_in_our_way(void)
{
    make_assets("{\"game\": \"isle\"}");
    CHECK(files_make_directory(ASSETS ".new"));
    write_file(ASSETS ".new/notes.txt", "keep");
    CHECK(!extract_assets(NO_DATA, ASSETS, true, error, sizeof error));
    CHECK_STR_CONTAINS(error, "in the way");
    CHECK(has_text(ASSETS ".new/notes.txt", "keep"));
}

static void an_interrupted_run_is_undone(void)
{
    make_assets("{\"game\": \"isle\"}");
    write_file(ASSETS "/" EXTRACT_MARKER, "");
    CHECK(rename(ASSETS, ASSETS ".old") == 0);
    CHECK(!extract_assets(NO_DATA, ASSETS, false, error, sizeof error));
    CHECK(has_text(ASSETS "/mine.png", "mine"));
    CHECK(files_kind(ASSETS "/" EXTRACT_MARKER) == FILE_KIND_NONE);
    CHECK(files_kind(ASSETS ".old") == FILE_KIND_NONE);
}

/* The game's own files, perhaps the player's only copy, are never taken for a part of the art. */
static void the_games_files_are_never_replaced(void)
{
    static const char *const places[] = {ASSETS "/IMAGES.RSC", ASSETS "/tera.rsc", ASSETS "/orig/GSMALL.FNT"};

    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        make_assets("{\"game\": \"isle\"}");
        CHECK(files_make_directory(ASSETS "/orig"));
        write_file(places[i], "data");
        CHECK(!extract_assets(NO_DATA, ASSETS, true, error, sizeof error));
        CHECK_STR_CONTAINS(error, "the game's own files");
        CHECK_STR_CONTAINS(error, ASSETS);
        CHECK(has_text(places[i], "data"));
    }
}

static void an_empty_folder_does_not_cost_the_edits(void)
{
    make_assets("{\"game\": \"isle\"}");
    write_file(ASSETS "/" EXTRACT_MARKER, "");
    CHECK(rename(ASSETS, ASSETS ".old") == 0);
    CHECK(files_make_directory(ASSETS));
    CHECK(!extract_assets(NO_DATA, ASSETS, false, error, sizeof error));
    CHECK_STR_CONTAINS(error, "--force");
    CHECK(has_text(ASSETS "/mine.png", "mine"));
}

static void names_the_file(bool read, const char *name)
{
    CHECK(!read);
    CHECK_STR_CONTAINS(error, name);
}

static void short_files_are_an_error(void)
{
    static uint8_t bytes[100];
    static raw_sprite_t sprites[MAX_SHEET_SPRITES];
    game_data_t data;
    raw_tiles_t tiles;
    raw_island_t island;
    const uint8_t *glyphs;

    memset(&data, 0, sizeof data);

    for (int i = 0; i < DATA_FILE_COUNT; i++) {
        data.files[i].bytes = bytes;
        data.files[i].size = sizeof bytes;
    }

    names_the_file(blocks_sheet(&data, SHEET_MAP, sprites, error, sizeof error), "IMAGES.RSC");
    names_the_file(blocks_sheet(&data, SHEET_BAR, sprites, error, sizeof error), "IMAGE2.RSC");
    names_the_file(blocks_tiles(&data, &tiles, error, sizeof error), "TERA.RSC");
    names_the_file(blocks_font(&data, &glyphs, error, sizeof error), "GSMALL.FNT");
    names_the_file(blocks_island(&data, 0, &island, error, sizeof error), "EARTH.RSC");
    names_the_file(blocks_island(&data, 9, &island, error, sizeof error), "EARTH.RSC");
}

/* The places of the files are known, so a block is read to its end, whatever it says. */
static void damaged_pictures_are_an_error(void)
{
    static uint8_t bytes[0x14F30];
    static raw_sprite_t sprites[MAX_SHEET_SPRITES];
    game_data_t data;

    memset(&data, 0, sizeof data);
    data.files[DATA_FILE_IMAGES].bytes = bytes;
    data.files[DATA_FILE_IMAGES].size = sizeof bytes;
    names_the_file(blocks_sheet(&data, SHEET_MAP, sprites, error, sizeof error), "impossible size");

    bytes[3] = bytes[4] = 1; /* 256x1, then nothing but 0 */
    names_the_file(blocks_sheet(&data, SHEET_UNITS, sprites, error, sizeof error), "impossible size");
}

int main(void)
{
    the_manifest_tells_whose_folder_it_is();
    folders_with_something_in_them_stay();
    missing_data_changes_nothing();
    a_folder_of_the_players_is_not_in_our_way();
    an_interrupted_run_is_undone();
    the_games_files_are_never_replaced();
    an_empty_folder_does_not_cost_the_edits();
    short_files_are_an_error();
    damaged_pictures_are_an_error();
    CHECK(files_remove_tree(ROOT));
    return check_result();
}
