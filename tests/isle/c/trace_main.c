/* isle_trace_main: plays a compiled script on the C game and writes what tools/isle/pascal_trace writes. See print_usage.
 * It follows tools/isle/pascal_ref/KBD.PAS and TRACE.INC step by step.
 * Exit: 0 the script's end or the menu's was reached, 1 error, 2 usage, 4 the game waited for ever, 5 a look ahead was
 * wrong, or there were too few. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "isle/game/ahead.h"
#include "isle/game/object_table.h"
#include "isle/game/play.h"
#include "isle/game/tables.h"
#include "tests/isle/c/trace_record.h"

enum {
    MAX_ANSWERS = 256,
    MAX_UNANSWERED = 60,
    PATH_SIZE = 1024,
    TICKS_PER_STEP = 10, /* of the timer */
    SLOTS = 5
};

typedef struct script_settings {
    long seed, speaker, hebrew, mouse, detail, fast, intro, island, race, flag, still, peaceful;
} script_settings_t;

typedef struct command {
    long step;
    char letter;
    long a, b, c, d;
} command_t;

typedef struct runner {
    FILE *script, *state, *pixels, *calls, *chips;
    const char *folder;
    script_settings_t settings;
    songs_t songs;
    long step;
    command_t next;
    bool has_next;
    command_t answers[MAX_ANSWERS]; /* W, C and X */
    int answer_read, answer_write, unanswered;
    unsigned outside_lookups; /* of the game, which must stay 0 */
    bool look_ahead;
    bool improved, repaired;
    bool has_promise;
    unsigned turns, promises;
    int clicked; /* the button of an answer, which goes up at the next step; -1: none */
} runner_t;

static runner_t runner;

static void print_usage(FILE *out)
{
    fputs("usage: isle_trace_main [--ahead] [--improved] [--repaired] SCRIPT ASSETS OUT_DIR [FILES_FOLDER]\n"
          "  --ahead       also work out each turn ahead, and check that it comes so\n"
          "  --improved    play the improved game, with smooth motion but without repairs\n"
          "  --repaired    the same with the repairs, so the rules are no longer the original's\n"
          "  SCRIPT        as compile_script in tools/isle/trace_format.py makes it\n"
          "  ASSETS        the folder with the extracted art\n"
          "  OUT_DIR       a folder for STATE.BIN, PIX.BIN, CALLS.BIN, CHIP.BIN, SCORE.DAT and SLOT?.SAV\n"
          "  FILES_FOLDER  SCORE.DAT and SLOT?.SAV to start with (default: none)\n",
          out);
}

static void fail(const char *message)
{
    fprintf(stderr, "isle_trace_main: %s (step %ld)\n", message, runner.step);
    exit(1);
}

/* ---- files ---- */

static FILE *open_result(const char *name)
{
    char path[PATH_SIZE];

    snprintf(path, sizeof path, "%s/%s", runner.folder, name);

    FILE *f = fopen(path, "wb");

    if (f == NULL) {
        fail("cannot write into OUT_DIR");
    }

    return f;
}

static void write_bytes(FILE *f, const void *bytes, size_t size)
{
    if (fwrite(bytes, 1, size, f) != size) {
        fail("cannot write a trace file");
    }
}

/* False if there is none to copy. */
static bool copy_file(const char *from, const char *to)
{
    static uint8_t bytes[1 << 17];
    FILE *in = fopen(from, "rb");

    if (in == NULL) {
        return false;
    }

    size_t size = fread(bytes, 1, sizeof bytes, in);

    fclose(in);

    FILE *out = fopen(to, "wb");

    if (out == NULL) {
        fail("cannot write into OUT_DIR");
    }

    write_bytes(out, bytes, size);
    fclose(out);
    return true;
}

/* The game's names for its files are lower case, the original's upper case. number: 0 the scores, 1 to 5 a slot. */
static void file_names(int number, char game_name[16], char trace_name[16])
{
    if (number == 0) {
        snprintf(game_name, 16, "score.dat");
        snprintf(trace_name, 16, "SCORE.DAT");
    } else {
        snprintf(game_name, 16, "slot%d.sav", number);
        snprintf(trace_name, 16, "SLOT%d.SAV", number);
    }
}

static void put_start_files(const char *from)
{
    for (int i = 0; i <= SLOTS; i++) {
        char game_name[16], trace_name[16], source[PATH_SIZE], target[PATH_SIZE];

        file_names(i, game_name, trace_name);
        snprintf(target, sizeof target, "%s/%s", runner.folder, game_name);
        remove(target);

        if (from != NULL) {
            snprintf(source, sizeof source, "%s/%s", from, trace_name);
            copy_file(source, target);
        }
    }
}

static void finish(void)
{
    if (runner.look_ahead && runner.turns > 200 && runner.promises * 100 < runner.turns * 90) {
        fprintf(stderr, "isle_trace_main: only %u of %u turns were looked ahead to\n", runner.promises, runner.turns);
        exit(5);
    }

    if (runner.outside_lookups > 0) {
        fail("the game looked outside of its tables");
    }

    if (fclose(runner.state) != 0 || fclose(runner.pixels) != 0 || fclose(runner.calls) != 0 ||
        fclose(runner.chips) != 0) {
        fail("cannot finish the trace's files");
    }

    for (int i = 0; i <= SLOTS; i++) {
        char game_name[16], trace_name[16], source[PATH_SIZE], target[PATH_SIZE];

        file_names(i, game_name, trace_name);
        snprintf(source, sizeof source, "%s/%s", runner.folder, game_name);
        snprintf(target, sizeof target, "%s/%s", runner.folder, trace_name);
        rename(source, target); /* there may be none */
    }

    exit(0);
}

/* ---- what is written down ---- */

static void write_record(const game_t *g, game_place_t place)
{
    static uint8_t bytes[TRACE_RECORD_SIZE];

    if (trace_record_make(g, place, bytes) != TRACE_RECORD_SIZE) {
        fail("the record has a wrong size");
    }

    write_bytes(runner.state, bytes, sizeof bytes);
}

static void dump_pages(const game_t *g)
{
    write_bytes(runner.pixels, &g->renderer.shown_page, 1);
    write_bytes(runner.pixels, g->renderer.pages[0], sizeof g->renderer.pages[0]);
    write_bytes(runner.pixels, g->renderer.pages[1], sizeof g->renderer.pages[1]);
    write_bytes(runner.pixels, g->colors.parts, sizeof g->colors.parts);
}

static void write_call(game_t *g, sound_call_t call, int a, int b, int c, void *context)
{
    uint8_t bytes[8];

    (void)g;
    (void)context;

    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)(runner.step >> (8 * i));
    }

    bytes[4] = (uint8_t)call;
    bytes[5] = (uint8_t)a;
    bytes[6] = (uint8_t)b;
    bytes[7] = (uint8_t)c;
    write_bytes(runner.calls, bytes, sizeof bytes);
}

static void write_chip(void *context, uint32_t tick, driver_chip_t chip, uint8_t reg, uint16_t value)
{
    uint8_t bytes[8];

    (void)context;

    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)(tick >> (8 * i));
    }

    bytes[4] = (uint8_t)chip;
    bytes[5] = reg;
    bytes[6] = (uint8_t)value;
    bytes[7] = (uint8_t)(value >> 8);
    write_bytes(runner.chips, bytes, sizeof bytes);
}

/* ---- the script ---- */

static bool read_number(long *number)
{
    char word[32];
    char *end = NULL;

    if (fscanf(runner.script, "%31s", word) != 1) {
        return false;
    }

    *number = strtol(word, &end, 10);

    if (*end != '\0') {
        fail("the script has a word that is not a number");
    }

    return true;
}

static void need_number(long *number)
{
    if (!read_number(number)) {
        fail("the script ends too soon");
    }
}

static void read_settings(void)
{
    script_settings_t *s = &runner.settings;
    long *all[] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

    all[0] = &s->seed;
    all[1] = &s->speaker;
    all[2] = &s->hebrew;
    all[3] = &s->mouse;
    all[4] = &s->detail;
    all[5] = &s->fast;
    all[6] = &s->intro;
    all[7] = &s->island;
    all[8] = &s->race;
    all[9] = &s->flag;
    all[10] = &s->still;
    all[11] = &s->peaceful;

    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        need_number(all[i]);
    }
}

static void fetch(void)
{
    char word[4];

    runner.has_next = read_number(&runner.next.step);

    if (!runner.has_next) {
        return;
    }

    if (fscanf(runner.script, "%3s", word) != 1 || word[1] != '\0') {
        fail("the script has a command that is not one letter");
    }

    runner.next.letter = word[0];
    need_number(&runner.next.a);
    need_number(&runner.next.b);
    need_number(&runner.next.c);
    need_number(&runner.next.d);
}

/* ---- commands ---- */

/* As far from the right and lower edges as the Pascal's script keeps it. ShiftMouse */
static void shift_mouse(mouse_t *m, int dx, int dy)
{
    int x = m->x + dx, y = m->y + dy;

    mouse_put(m, x > 620 ? 620 : x, y > 192 ? 192 : y);
}

/* The keyboard's and the mouse's own. InputCommands */
static void input_commands(game_t *g)
{
    while (runner.has_next && runner.next.step == runner.step && strchr("DUMBRWCX", runner.next.letter) != NULL) {
        const command_t *c = &runner.next;

        switch (c->letter) {
        case 'D':
            keys_press(&g->keys, (uint8_t)c->a);
            break;
        case 'U':
            keys_release(&g->keys, (uint8_t)c->a);
            break;
        case 'M':
            shift_mouse(&g->mouse, (int)c->a, (int)c->b);
            break;
        case 'B':
            mouse_press(&g->mouse, c->a == 0 ? MOUSE_LEFT : MOUSE_RIGHT);
            break;
        case 'R':
            mouse_release(&g->mouse, c->a == 0 ? MOUSE_LEFT : MOUSE_RIGHT);
            break;
        default:
            if (runner.answer_write >= MAX_ANSWERS) {
                fail("too many answers");
            }

            runner.answers[runner.answer_write++] = *c;
            break;
        }

        fetch();
    }
}

static object_t *object_of(game_t *g, long number)
{
    if (number < 0 || number > MAX_OBJECTS) {
        fail("there is no such object");
    }

    return &g->objects[number];
}

static void set_value(game_t *g, const command_t *c)
{
    switch (c->a) {
    case 1:
        g->players[c->b & 1].money = (int32_t)c->c * DOLLAR;
        break;
    case 2:
        g->settings.level = (int16_t)c->b;
        break;
    case 3:
        g->turn = (int16_t)c->b;
        break;
    case 4:
        g->plan.next_attack = (int16_t)c->b;
        break;
    case 5:
        g->settings.island_years = (int16_t)c->b;
        break;
    case 6:
        g->settings.fights_won = (int16_t)c->b;
        g->settings.fights_lost = (int16_t)c->c;
        break;
    case 7:
        object_of(g, c->b)->x = (int16_t)c->c;
        object_of(g, c->b)->y = (int16_t)c->d;
        break;
    case 8:
        object_of(g, c->b)->hp = (int16_t)c->c;
        break;
    case 9:
        object_of(g, c->b)->strength = (int16_t)c->c;
        break;
    case 10:
        g->dragons[c->b & 1].x = (int16_t)c->c;
        g->dragons[c->b & 1].y = (int16_t)c->d;
        break;
    case 11:
        g->settings.score = (int32_t)c->b;
        break;
    case 12:
        g->sound.music_on = c->b != 0;
        break;
    default:
        fail("the script sets something unknown");
    }
}

static void add_object(game_t *g, const command_t *c)
{
    object_kind_t kind = (object_kind_t)c->a;

    if (kind >= KIND_HOME) {
        building_new(g, (int)c->c, (int)c->d, kind, (int)c->b);
    } else {
        unit_new(g, (int)c->c, (int)c->d, picture_of(kind), kind, ORDER_NONE, (int)c->b);
    }
}

static void game_command(game_t *g, const command_t *c)
{
    switch (c->letter) {
    case 'N':
        add_object(g, c);
        break;
    case 'S':
        set_value(g, c);
        break;
    case 'P':
        dump_pages(g);
        break;
    case 'E':
        finish();
        break;
    default:
        fail("the script has an unknown command");
    }
}

/* At a choice, when nothing waits: the script's next answer, or Esc. Answer */
static void answer(game_t *g)
{
    const mouse_t *m = &g->mouse;

    if (runner.clicked >= 0) {
        runner.clicked = -1; /* this step was its release */
        return;
    }

    if (keys_waiting(&g->keys) || m->down[0] || m->down[1] || m->presses[0] != 0 || m->presses[1] != 0) {
        return;
    }

    if (runner.answer_read == runner.answer_write) {
        if (++runner.unanswered > MAX_UNANSWERED) {
            fail("no answer left");
        }

        keys_press(&g->keys, SC_ESC);
        return;
    }

    const command_t *c = &runner.answers[runner.answer_read++];

    runner.unanswered = 0;

    if (c->letter == 'W') {
        keys_press(&g->keys, (uint8_t)c->a);
    } else if (c->letter == 'C') {
        mouse_put(&g->mouse, (int)c->a, (int)c->b);
        mouse_press(&g->mouse, MOUSE_LEFT);
        runner.clicked = MOUSE_LEFT;
    } else {
        mouse_press(&g->mouse, MOUSE_RIGHT);
        runner.clicked = MOUSE_RIGHT;
    }
}

/* ---- the game's hooks ---- */

static void set_preferences(game_t *g)
{
    g->detail_level = (uint8_t)runner.settings.detail;
    g->fast_scrolls = (int8_t)runner.settings.fast;
}

/* ---- looking ahead ---- */

static view_t promise;

static bool same_places(const view_t *a, const view_t *b)
{
    if (a->camera.x != b->camera.x || a->camera.y != b->camera.y || a->order_count != b->order_count ||
        memcmp(a->order, b->order, (size_t)a->order_count * sizeof a->order[0]) != 0) {
        return false;
    }

    for (int i = 0; i < a->order_count; i++) {
        const object_t *first = &a->objects[a->order[i]], *second = &b->objects[a->order[i]];

        if (first->x != second->x || first->y != second->y ||
            first->image + first->frame != second->image + second->frame) {
            return false;
        }
    }

    return true;
}

/* A turn begins: it must look as it was promised. */
static void before_input(game_t *g, void *context)
{
    static view_t view;
    static renderer_t canvas[2];

    (void)context;

    if (g->sound.tune != 0) {
        fail("a scene has left its tune"); /* which F7 would start on the island */
    }

    if (!runner.has_promise) {
        return;
    }

    runner.has_promise = false;
    view_record(g, &view);
    view_draw(&promise, g->assets, &g->images, &canvas[0]);
    view_draw(&view, g->assets, &g->images, &canvas[1]);

    if (!same_places(&promise, &view) ||
        memcmp(canvas[0].pages[0], canvas[1].pages[0], sizeof canvas[0].pages[0]) != 0) {
        fprintf(stderr, "isle_trace_main: the look ahead to step %ld was wrong\n", runner.step);
        exit(5);
    }
}

/* trace_Step */
static void step(game_t *g, game_place_t place, void *context)
{
    (void)context;
    runner.outside_lookups = g->outside_lookups;

    if (runner.step == 0) {
        set_preferences(g);
    }

    write_record(g, place);

    if (place == PLACE_CHOICE) {
        dump_pages(g);
    }

    for (int i = 0; i < TICKS_PER_STEP; i++) {
        driver_tick(g->sound.driver);
    }

    runner.step++;

    if (runner.clicked >= 0) {
        mouse_release(&g->mouse, (mouse_button_t)runner.clicked);
    }

    input_commands(g);

    while (runner.has_next && runner.next.step == runner.step) {
        command_t c = runner.next;

        fetch();
        game_command(g, &c);
        input_commands(g);
    }

    if (place == PLACE_CHOICE) {
        answer(g);
    }

    if (runner.look_ahead && g->in_turn) {
        runner.turns++;
        runner.has_promise = ahead_view(g, &promise);
        runner.promises += runner.has_promise ? 1 : 0;
    }
}

static void at_game_start(game_t *g, void *context)
{
    static const uint8_t name[] = {5, 'T', 'R', 'A', 'C', 'E'};

    (void)context;
    set_preferences(g);
    memcpy(g->settings.player_name, name, sizeof name);
    memcpy(g->side_names[0], name, sizeof name);
    g->players[0].color = (uint8_t)runner.settings.flag;
    g->players[0].race = (uint8_t)runner.settings.race;
    g->island = (int16_t)runner.settings.island;
}

static void set_options(game_options_t *options)
{
    const script_settings_t *s = &runner.settings;

    memset(options, 0, sizeof *options);
    options->seed = (uint32_t)s->seed;
    options->folder = runner.folder;
    options->speaker = s->speaker != 0;
    options->hebrew = s->hebrew != 0;
    options->skip_intro = s->intro == 0;
    options->original = !runner.improved;
    options->no_fixes = !runner.repaired;
    options->songs = &runner.songs;
    options->write_chip = write_chip;
    options->hooks.step = step;
    options->hooks.call = write_call;
    options->hooks.before_input = before_input;
    options->hooks.still = s->still != 0;
    options->hooks.peaceful = s->peaceful != 0;

    if (s->island != 0) {
        options->hooks.at_game_start = at_game_start;
    }
}

int main(int argc, char **argv)
{
    char error[512];
    game_options_t options;

    if (argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        print_usage(stdout);
        return 0;
    }

    for (; argc > 1 && strncmp(argv[1], "--", 2) == 0; argv++, argc--) {
        if (strcmp(argv[1], "--ahead") == 0) {
            runner.look_ahead = true;
        } else if (strcmp(argv[1], "--improved") == 0) {
            runner.improved = true;
        } else if (strcmp(argv[1], "--repaired") == 0) {
            runner.improved = runner.repaired = true;
        } else {
            print_usage(stderr);
            return 2;
        }
    }

    if (argc < 4 || argc > 5) {
        print_usage(stderr);
        return 2;
    }

    runner.folder = argv[3];
    runner.clicked = -1;
    runner.script = fopen(argv[1], "r");

    if (runner.script == NULL) {
        fail("cannot read SCRIPT");
    }

    read_settings();
    fetch();

    assets_t *assets = assets_load(argv[2], error, sizeof error);

    if (assets == NULL) {
        fail(error);
    }

    if (!songs_load(&runner.songs, argv[2], error, sizeof error)) {
        fail(error);
    }

    put_start_files(argc == 5 ? argv[4] : NULL);
    runner.state = open_result("STATE.BIN");
    runner.pixels = open_result("PIX.BIN");
    runner.calls = open_result("CALLS.BIN");
    runner.chips = open_result("CHIP.BIN");
    host_set_picture_size(SCREEN_W, SCREEN_H);
    headless_set_mouse(runner.settings.mouse != 0);
    set_options(&options);

    if (game_run(assets, &options) != 0) {
        fail("the game ended with an error");
    }

    finish();
    return 0;
}
