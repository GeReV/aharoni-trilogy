/* Saved games: their files, and the windows for them. It works in a folder that it is given; the original's own files are
 * read from a second one. */
#include <stdio.h>
#include <stdlib.h>

#include "host/files.h"
#include "isle/game/object_table.h"
#include "isle/game/options.h"
#include "isle/game/saves.h"
#include "isle/game/slots.h"
#include "tests/isle/c/small_game.h"

enum {
    MOST = 207 + 44 * MAX_OBJECTS,
    OBJECTS = 3,
    SIZE = 207 + 44 * OBJECTS,

    /* places in the file */
    AT_ISLAND = 21,
    AT_COUNT = 23,
    AT_OBJECTS = 25,
    AT_SIDES = AT_OBJECTS + 44 * OBJECTS,
    AT_PLAN = AT_SIDES + 88,
    AT_PLAYERS = AT_PLAN + 17,
    AT_SETTINGS = AT_PLAYERS + 26,

    /* and in an object's part */
    OWNER = 4,
    KIND = 5,
    ORDER = 6,
    MODE = 15,
    IMAGE = 16
};

static const char *folder;
static game_t before;

/* ---- files ---- */

static const char *slot_path(int slot, const char *ending)
{
    static char path[600];

    snprintf(path, sizeof path, "%s/slot%d.%s", folder, slot, ending);
    return path;
}

static void write_slot(int slot, const uint8_t *bytes, size_t size)
{
    FILE *f = fopen(slot_path(slot, "sav"), "wb");

    CHECK(f != NULL && fwrite(bytes, 1, size, f) == size && fclose(f) == 0);
}

static size_t read_file(const char *path, uint8_t *bytes, size_t size)
{
    FILE *f = fopen(path, "rb");
    size_t count = 0;

    if (f != NULL) {
        count = fread(bytes, 1, size, f);
        fclose(f);
    }

    return count;
}

static void clear_folder(void)
{
    for (int slot = 1; slot <= SAVE_SLOTS; slot++) {
        files_remove_tree(slot_path(slot, "sav"));
        files_remove_tree(slot_path(slot, "tmp"));
    }
}

/* ---- a game ---- */

static void start(bool with_mouse)
{
    small_game_start(with_mouse);
    g.folder = folder;
    g.cheat_level = 2;

    for (int i = 0; i < 256; i++) {
        small_assets.tiles.infos[i].terrain = 4;
    }

    for (int i = 0; i < ISLAND_COUNT; i++) {
        small_assets.islands[i].map.width = small_assets.islands[i].map.height = 40;
    }

    g.island = 3;
    g.map.width = g.map.height = 40;
}

/* With a home, a unit and a thing in the air that is nobody's. */
static void set_up_game(void)
{
    static const uint8_t name[] = {4, 'N', 'A', 'M', 'E', '#'};

    g.turn = 1234;
    building_new(&g, 200, 200, KIND_HOME, OWNER_PLAYER);
    unit_new(&g, 260, 200, 30, KIND_CAVALRY, ORDER_DEFEND, OWNER_COMPUTER);
    unit_new(&g, 300, 200, 30, KIND_CAVALRY, ORDER_NONE, OWNER_PLAYER);
    g.objects[3].kind = KIND_PARTICLE;
    g.objects[3].owner = OWNER_NOBODY;
    g.players[0].money = -70000;
    g.players[0].color = 2;
    g.players[1].race = 2;
    g.sides[1].home_x = 321;
    g.settings.level = 4;
    g.settings.score = 0x01020304;
    g.settings.song1 = 5;
    memcpy(g.settings.player_name, name, sizeof name);
    memcpy(g.plan.favorites, "\x13\x1A\x15\x16", FAVORITES);
}

static const uint8_t title[SAVE_TITLE_SIZE] = {5, 'F', 'I', 'R', 'S', 'T'};

static void make_file(uint8_t bytes[MOST + 1])
{
    start(false);
    set_up_game();
    CHECK(g.object_count == OBJECTS);
    CHECK(saves_write(&g, 1, title));
    CHECK(read_file(slot_path(1, "sav"), bytes, MOST + 1) == SIZE);
}

/* ---- reading and writing ---- */

static void a_game_comes_back(void)
{
    static uint8_t bytes[MOST + 1], again[MOST + 1];
    uint8_t described[SAVE_TITLE_SIZE];

    clear_folder();
    make_file(bytes);
    CHECK(files_kind(slot_path(1, "tmp")) == FILE_KIND_NONE);
    CHECK(bytes[AT_ISLAND] == 3 && bytes[AT_COUNT] == OBJECTS && bytes[AT_OBJECTS + KIND] == KIND_HOME);
    CHECK(bytes[AT_SETTINGS + 6] == 4 && bytes[SIZE - 2] == (1234 & 0xFF) && bytes[SIZE - 1] == 1234 >> 8);
    start(false);
    CHECK(saves_describe(&g, 1, described) == SAVE_READ && memcmp(described, title, sizeof title) == 0);
    g.mark_kind = 1;
    uint32_t serial = g.next_serial;
    CHECK(saves_read(&g, 1) == SAVE_READ);
    CHECK(g.serials[1] > serial && g.serials[2] > g.serials[1]); /* nothing slides from the game before to this one */
    CHECK(g.island == 3 && g.turn == 1234 && g.object_count == OBJECTS && g.players[0].money == -70000);
    CHECK(g.objects[2].kind == KIND_CAVALRY && g.objects[2].order == ORDER_DEFEND && g.settings.score == 0x01020304);
    CHECK(g.mark_kind == 0 && g.side_names[0][0] == 4 && g.side_names[0][4] == 'E');
    CHECK(g.dragons[1].x == 321 && g.target.x == 321 && g.target.fixed && g.dragons[1].state == DRAGON_RISING);
    CHECK(saves_write(&g, 1, title)); /* over the old one */
    CHECK(read_file(slot_path(1, "sav"), again, sizeof again) == SIZE && memcmp(bytes, again, SIZE) == 0);
}

static void the_original_s_own_files(const char *from)
{
    static uint8_t bytes[MOST + 1], again[MOST + 1];

    for (int slot = 1; slot <= SAVE_SLOTS; slot++) {
        char path[600];
        uint8_t described[SAVE_TITLE_SIZE];

        snprintf(path, sizeof path, "%s/SLOT%d.SAV", from, slot);
        size_t size = read_file(path, bytes, sizeof bytes);

        CHECK(size > 207);
        clear_folder();
        write_slot(slot, bytes, size);
        start(false);
        CHECK(saves_describe(&g, slot, described) == SAVE_READ && saves_read(&g, slot) == SAVE_READ);
        CHECK(saves_write(&g, slot, described));
        CHECK(read_file(slot_path(slot, "sav"), again, sizeof again) == size && memcmp(bytes, again, size) == 0);
    }
}

/* ---- what is refused ---- */

static void expect_refused(const char *what, const uint8_t *bytes, size_t size)
{
    const void *now = &g, *then = &before;

    write_slot(1, bytes, size);
    memcpy(&before, &g, sizeof g);

    if (saves_read(&g, 1) != SAVE_BROKEN || memcmp(then, now, sizeof g) != 0) {
        fprintf(stderr, "refused: %s\n", what);
        CHECK(false);
    }
}

typedef struct change {
    const char *what;
    int at;
    int low, high; /* the two bytes there; high -1: only one */
} change_t;

static const change_t changes[] = {
    {"island 0", AT_ISLAND, 0, 0},
    {"island 11", AT_ISLAND, 11, 0},
    {"too many objects", AT_COUNT, 0xF5, 1},
    {"fewer objects than there are", AT_COUNT, 2, 0},
    {"a negative count", AT_COUNT, 0xFF, 0xFF},
    {"kind 1", AT_OBJECTS + KIND, 1, -1},
    {"kind 39", AT_OBJECTS + KIND, 39, -1},
    {"a negative kind", AT_OBJECTS + KIND, 0xFF, -1},
    {"order 12", AT_OBJECTS + 44 + ORDER, 12, -1},
    {"mode 10", AT_OBJECTS + 44 + MODE, 10, -1},
    {"mode 18", AT_OBJECTS + 44 + MODE, 18, -1},
    {"a home of nobody", AT_OBJECTS + OWNER, OWNER_NOBODY, -1},
    {"owner 2", AT_OBJECTS + 88 + OWNER, 2, -1},
    {"a picture that is not there", AT_OBJECTS + 44 + IMAGE, 0xFF, 0x7F},
    {"a negative picture", AT_OBJECTS + 44 + IMAGE, 0xFE, 0xFF},
    {"favourite 18", AT_PLAN + 13, 18, -1},
    {"favourite 27", AT_PLAN + 16, 27, -1},
    {"flag 5", AT_PLAYERS, 5, -1},
    {"race 3", AT_PLAYERS + 13 + 12, 3, -1},
    {"level 0", AT_SETTINGS + 6, 0, 0},
    {"level 11", AT_SETTINGS + 6, 11, 0},
    {"difficulty 3", AT_SETTINGS + 16, 3, 0},
    {"song 6", AT_SETTINGS + 18, 6, 0},
    {"a negative song", AT_SETTINGS + 20, 0xFF, 0xFF},
    {"a people's flag", AT_SETTINGS + 25, 5, -1},
};

static void impossible_numbers_are_refused(void)
{
    static uint8_t good[MOST + 1], bad[MOST + 1];

    make_file(good);

    for (size_t i = 0; i < sizeof changes / sizeof changes[0]; i++) {
        const change_t *c = &changes[i];

        memcpy(bad, good, SIZE);
        bad[c->at] = (uint8_t)c->low;

        if (c->high >= 0) {
            bad[c->at + 1] = (uint8_t)c->high;
        }

        expect_refused(c->what, bad, SIZE);
    }

    expect_refused("one byte less", good, SIZE - 1);
    expect_refused("one byte more", good, SIZE + 1);
    expect_refused("only the title", good, SAVE_TITLE_SIZE);
    expect_refused("nothing", good, 0);
}

static void odd_numbers_are_not(void)
{
    static uint8_t bytes[MOST + 1];

    make_file(bytes);
    memset(&bytes[AT_PLAYERS + 2], 0x80, 4); /* money */
    memset(&bytes[AT_SETTINGS + 10], 0xFF, 4); /* years */
    memset(&bytes[AT_OBJECTS], 0xFF, 4); /* off the map */
    write_slot(1, bytes, SIZE);
    CHECK(saves_read(&g, 1) == SAVE_READ && g.settings.game_years == -1);
}

static void no_file_and_no_title(void)
{
    static const uint8_t bytes[30] = {21, 'A'};
    uint8_t described[SAVE_TITLE_SIZE];

    clear_folder();
    start(false);
    CHECK(saves_describe(&g, 1, described) == SAVE_MISSING && saves_read(&g, 1) == SAVE_MISSING);
    write_slot(1, bytes, 0);
    write_slot(2, bytes, 10);
    write_slot(3, bytes, sizeof bytes); /* a title longer than there is room for */
    CHECK(files_make_directory(slot_path(4, "sav")));

    for (int slot = 1; slot <= 4; slot++) {
        CHECK(saves_describe(&g, slot, described) == SAVE_BROKEN);
    }

    CHECK(!saves_write(&g, 4, title)); /* a folder stays */
    CHECK(files_kind(slot_path(4, "sav")) == FILE_KIND_DIRECTORY && files_kind(slot_path(4, "tmp")) == FILE_KIND_NONE);
}

/* ---- the windows ---- */

static void press(scan_code_t key, uint32_t delay_ms)
{
    headless_push(HOST_EVENT_KEY_DOWN, (uint8_t)key, delay_ms);
    headless_push(HOST_EVENT_KEY_UP, (uint8_t)key, delay_ms + 20);
}

static const char *last_message(void)
{
    static char text[MESSAGE_WIDTH + 1];
    const uint8_t *line = g.message_lines[(g.message_top + MESSAGE_LINES - 1) % MESSAGE_LINES];

    memcpy(text, line + 1, line[0]);
    text[line[0]] = '\0';
    return text;
}

static void a_slot_is_saved_and_loaded_by_keys(void)
{
    static const char typed[] = "ab";
    uint8_t described[SAVE_TITLE_SIZE];

    clear_folder();
    start(false);
    set_up_game();
    press(SC_DOWN, 3000);
    press(SC_ENTER, 3500); /* the second slot */
    press(SC_A, 8000);
    press(SC_B, 8300);
    press(SC_ENTER, 8600);
    slots_save(&g);
    CHECK(saves_describe(&g, 2, described) == SAVE_READ && described[0] == 2 && memcmp(described + 1, typed, 2) == 0);
    CHECK(files_kind(slot_path(1, "sav")) == FILE_KIND_NONE);
    g.turn = 0;
    press(SC_DOWN, 3000);
    press(SC_ENTER, 3500);
    CHECK(slots_load(&g, false) && g.turn == 1234);

    press(SC_ENTER, 3000); /* an empty one */
    g.turn = 7;
    CHECK(!slots_load(&g, false) && g.turn == 7);
}

static void a_broken_one_is_told(void)
{
    static uint8_t bytes[MOST + 1];

    clear_folder();
    make_file(bytes);
    bytes[AT_ISLAND] = 77;
    write_slot(1, bytes, SIZE);
    press(SC_ENTER, 3000);
    CHECK(!slots_load(&g, false) && strcmp(last_message(), text_message(ENGLISH, 18)) == 0);
    CHECK(!notice_is_shown(&g.notice, host_time_ms()));
    press(SC_ENTER, 3000);
    CHECK(!slots_load(&g, true) && notice_is_shown(&g.notice, host_time_ms()));
}

static void what_cannot_be_written_is_told(void)
{
    start(false);
    set_up_game();
    g.folder = "no/such/folder";
    press(SC_ENTER, 3000);
    press(SC_A, 8000);
    press(SC_ENTER, 8600);
    slots_save(&g);
    CHECK(strncmp(last_message(), text_message(ENGLISH, 17), 8) == 0);
}

/* Defect 16: loaded from an island's options, a game keeps the skin colours of the one before. */
static void loading_brings_the_skin_colors(void)
{
    for (int way = 0; way < 3; way++) { /* original, improved, and with the repairs */
        colors_t before_it, right;

        clear_folder();
        start(false);
        set_up_game();
        g.players[0].race = 1;
        CHECK(saves_write(&g, 1, title));

        start(false);
        g.modes.original = way == 0;
        g.modes.fixes = way != 1;
        colors_set_side(&g.colors, 0, 0);
        colors_set_side(&g.colors, 1, 0);
        before_it = right = g.colors;
        colors_set_side(&right, 0, 1);
        colors_set_side(&right, 1, 2);
        press(SC_ENTER, 3000); /* load */
        press(SC_ENTER, 9000); /* the first slot */
        options_run(&g);
        CHECK(g.turn == 1234);
        CHECK(memcmp(&g.colors, way == 2 ? &right : &before_it, sizeof right) == 0);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "usage: test_saves FOLDER [FOLDER_WITH_THE_ORIGINAL_S_FILES]\n");
        return 2;
    }

    folder = argv[1];
    files_make_directory(folder);
    a_game_comes_back();

    if (argc == 3) {
        the_original_s_own_files(argv[2]);
    }

    impossible_numbers_are_refused();
    odd_numbers_are_not();
    no_file_and_no_title();
    a_slot_is_saved_and_loaded_by_keys();
    loading_brings_the_skin_colors();
    a_broken_one_is_told();
    what_cannot_be_written_is_told();
    clear_folder();
    files_remove_tree(folder);
    return check_result();
}
