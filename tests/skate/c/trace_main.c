/* skate_trace_main: play a compiled key script on the C game and write what tools/skate/pascal_trace writes.
 *
 *   skate_trace_main [--ahead] SCRIPT ASSETS OUT_DIR [SCORE_FILE]
 *
 * SCRIPT is a script as tools/skate/trace_format.py's compile_script makes it. Writes OUT_DIR/STATE.BIN, PIX.BIN and
 * CHIP.BIN in the form trace_format.py describes, and the game keeps its scores in OUT_DIR/HISCORES, which starts as
 * a copy of SCORE_FILE (none: an empty table).
 * With --ahead it also works out each update of a level ahead, and checks that it then draws just that. The files stay
 * the same.
 * Exit: 0 the script's end or the menu's "end" was reached, 1 error, 2 usage, 4 the game waited for ever,
 * 5 a look ahead was wrong, or there were too few. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "skate/game/ahead.h"
#include "skate/game/hud.h"
#include "skate/game/menu.h"
#include "skate/game/songs.h"
#include "skate/game/wait.h"
#include "skate/render/sheets.h"

enum {
    RECORD_SIZE = 15684,
    WAIT_QUEUE_SIZE = 64,
    MAX_FLAGS = 100,
    PLANE_PIXELS = SCREEN_W * SCREEN_H
};

typedef struct command {
    unsigned update;
    char name;
    long a, b, c;
} command_t;

typedef struct settings {
    unsigned long seed;
    int sound, mute, detail, intro, level, quiet;
    int flag_count;
    int flags[MAX_FLAGS];
} settings_t;

typedef struct runner {
    FILE *script, *state, *pixels, *chips;
    settings_t settings;
    unsigned update;
    command_t next;
    bool has_next;
    uint8_t answers[WAIT_QUEUE_SIZE]; /* to key waits */
    unsigned answer_read, answer_write;
    bool look_ahead;
    const picture_t *promised; /* what the next update of the level should draw */
    unsigned looks, level_updates;
} runner_t;

static runner_t runner;

typedef struct record {
    uint8_t bytes[RECORD_SIZE];
    size_t size;
} record_t;

static void fail(const char *message)
{
    fprintf(stderr, "skate_trace_main: %s\n", message);
    exit(1);
}

static void put(record_t *r, uint32_t value, int size)
{
    for (int i = 0; i < size; i++) {
        if (r->size >= RECORD_SIZE) {
            fail("the record is too long");
        }
        r->bytes[r->size++] = (uint8_t)(value >> (8 * i));
    }
}

static void put16(record_t *r, int value)
{
    put(r, (uint32_t)value, 2);
}

static void put8(record_t *r, int value)
{
    put(r, (uint32_t)value, 1);
}

/* 20f7:0c98 to 0d95 */
static void put_main(record_t *r, const game_t *g)
{
    for (int i = 0; i < PUFF_COUNT; i++) {
        put16(r, g->puffs[i].x);
        put16(r, g->puffs[i].y);
        put16(r, g->puffs[i].frame);
    }
    put16(r, g->puff_count);
    put16(r, g->player.y_prev_frame);
    put16(r, g->player.y_at_frame);
    for (int i = 0; i < HUD_SLOTS; i++) {
        put16(r, g->hud_slots[i]);
    }
    put8(r, g->hud_cursor);
    put8(r, 0);
    put(r, (uint32_t)g->score, 4);
    put8(r, g->landed);
    put8(r, g->freeze);
    put8(r, g->player.back_in_air);
    put8(r, g->player.front_in_air);
    put8(r, g->exit_open);
    put8(r, 0);
    for (int i = 1; i <= 3; i++) {
        put16(r, g->cycle_rgb[i]);
    }
    put16(r, g->cycle_channel);
    put16(r, g->hs_pos);
    put16(r, g->hs_i);
    put16(r, g->message_timer);
    put16(r, g->message_y);
    for (int i = 0; i < MESSAGE_SIZE; i++) {
        put8(r, g->message[i]);
    }
    put8(r, 0);
    for (int i = 1; i <= OBJECT_FLAGS; i++) {
        put8(r, g->object_flags[i]);
    }
    put16(r, g->next_level);
    put16(r, g->event);
}

/* 20f7:119c to 3d67 */
static void put_engine(record_t *r, const game_t *g)
{
    put16(r, g->scr_x);
    put16(r, g->scr_y);
    put16(r, g->map.height);
    put16(r, g->map.width);
    for (int i = 0; i < MAX_MAP_CELLS; i++) {
        put8(r, g->map.cells[i]);
    }
    for (int i = 0; i < MAX_TILES; i++) {
        const tile_attribute_t *a = &g->tile_attributes[i];
        put8(r, a->half[0]);
        put8(r, a->half[1]);
        put8(r, a->anim_base);
        put8(r, a->anim_count);
    }
    put8(r, g->tile_count);
    put8(r, 0);
    put16(r, g->frame_count);
    put8(r, g->result);
    put8(r, 0);
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        put(r, (uint32_t)g->hi.scores[i], 4);
    }
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        for (int j = 0; j < NAME_SIZE; j++) {
            put8(r, g->hi.names[i][j]);
        }
    }
    const player_t *p = &g->player;
    put16(r, p->x);
    put16(r, p->y);
    put16(r, p->y2);
    put16(r, p->vx);
    put16(r, p->vy);
    put16(r, p->pose);
    put16(r, p->overlay_sprite);
    put8(r, p->facing);
    put8(r, p->energy);
    put8(r, p->lives);
    put8(r, p->state);
    put16(r, g->weapon_cooldown);
    put16(r, g->weapon);
    put16(r, g->aim);
}

/* 20f7:4542 to 55ab */
static void put_actors(record_t *r, const game_t *g)
{
    put8(r, g->actor_top);
    put8(r, 0);
    for (int i = 1; i <= ACTOR_SLOTS; i++) {
        const actor_t *a = &g->actors[i];
        put16(r, a->x);
        put16(r, a->y);
        put16(r, a->vx);
        put16(r, a->vy);
        put16(r, a->aux1);
        put16(r, a->aux2);
        put16(r, a->sprite);
        put16(r, a->frame);
        put8(r, a->direction);
        put16(r, a->hp);
        put8(r, a->state);
        put8(r, a->vulnerability);
        put8(r, a->layer);
        put8(r, a->kind);
        put8(r, a->contact);
        put8(r, a->count);
        put8(r, a->value);
        put8(r, a->object);
        put8(r, a->unused);
    }
}

static void write_record(const game_t *g, game_place_t place)
{
    static record_t r;

    r.size = 0;
    put8(&r, place);
    put_main(&r, g);
    put_engine(&r, g);
    put_actors(&r, g);
    put8(&r, g->page);
    put8(&r, g->last_scan);
    put16(&r, g->last_slot);
    put8(&r, g->level);
    put(&r, g->random_seed, 4);
    put16(&r, g->sound.song_ticks);
    put16(&r, (uint16_t)g->sound.adlib.master);
    put8(&r, g->sound.on);
    put8(&r, g->detail);
    if (r.size != RECORD_SIZE) {
        fail("the record is too short");
    }
    if (fwrite(r.bytes, 1, r.size, runner.state) != r.size) {
        fail("cannot write STATE.BIN");
    }
}

static void dump_pages(const game_t *g)
{
    uint8_t palette[256 * 3];
    uint8_t shown = g->renderer.shown_page;

    for (int i = 0; i < 256; i++) {
        for (int c = 0; c < 3; c++) {
            palette[i * 3 + c] = g->colors.shown[i][c] & 0x3F; /* the DAC keeps six bits */
        }
    }
    if (fwrite(&shown, 1, 1, runner.pixels) != 1 ||
        fwrite(g->renderer.pages[0], 1, PLANE_PIXELS, runner.pixels) != PLANE_PIXELS ||
        fwrite(g->renderer.pages[1], 1, PLANE_PIXELS, runner.pixels) != PLANE_PIXELS ||
        fwrite(palette, 1, sizeof palette, runner.pixels) != sizeof palette) {
        fail("cannot write PIX.BIN");
    }
}

static void write_chip(void *context, uint32_t tick, chip_write_t write)
{
    uint8_t bytes[8];
    (void)context;
    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)(tick >> (8 * i));
    }
    bytes[4] = write.chip;
    bytes[5] = write.reg;
    bytes[6] = (uint8_t)write.value;
    bytes[7] = (uint8_t)(write.value >> 8);
    if (fwrite(bytes, 1, sizeof bytes, runner.chips) != sizeof bytes) {
        fail("cannot write CHIP.BIN");
    }
}

static void close_all(void)
{
    if (fclose(runner.state) != 0 || fclose(runner.pixels) != 0 || fclose(runner.chips) != 0) {
        fail("cannot finish the trace's files");
    }

    if (runner.look_ahead && runner.level_updates > 200 && runner.looks * 100 < runner.level_updates * 90) {
        fprintf(stderr, "skate_trace_main: only %u of %u updates were looked ahead to\n", runner.looks,
                runner.level_updates);
        exit(5);
    }
}

/* The next word of the script; false at its end. */
static bool read_word(char *word, size_t size)
{
    size_t n = 0;
    int c = fgetc(runner.script);

    while (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
        c = fgetc(runner.script);
    }
    while (c != EOF && c != ' ' && c != '\n' && c != '\r' && c != '\t') {
        if (n + 1 >= size) {
            fail("the script has a word too long");
        }
        word[n++] = (char)c;
        c = fgetc(runner.script);
    }
    word[n] = '\0';
    return n > 0;
}

static long read_number(void)
{
    char word[32];
    char *end = NULL;

    if (!read_word(word, sizeof word)) {
        fail("the script ends too soon");
    }
    long value = strtol(word, &end, 10);
    if (*end != '\0') {
        fail("the script has a word that is not a number");
    }
    return value;
}

static void fetch(void)
{
    char word[32];

    runner.has_next = read_word(word, sizeof word);
    if (!runner.has_next) {
        return;
    }
    char *end = NULL;
    unsigned long update = strtoul(word, &end, 10);
    if (*end != '\0') {
        fail("the script has a word that is not a number");
    }
    runner.next.update = (unsigned)update;
    if (!read_word(word, sizeof word) || word[1] != '\0') {
        fail("the script has a command that is not one letter");
    }
    runner.next.name = word[0];
    runner.next.a = read_number();
    runner.next.b = read_number();
    runner.next.c = read_number();
}

/* D, U and W: the keyboard's own commands, at the update they are for. */
static void key_commands(game_t *g)
{
    while (runner.has_next && runner.next.update == runner.update && strchr("DUW", runner.next.name) != NULL) {
        uint8_t scan = (uint8_t)runner.next.a;
        switch (runner.next.name) {
        case 'D':
            keys_press(&g->keys, scan);
            break;
        case 'U':
            keys_release(&g->keys, scan);
            break;
        default:
            runner.answers[runner.answer_write] = scan;
            runner.answer_write = (runner.answer_write + 1) % WAIT_QUEUE_SIZE;
            break;
        }
        fetch();
    }
}

/* S: a value set straight away */
static void set(game_t *g, const command_t *c)
{
    if ((c->a == 5 && (c->b < 1 || c->b > ACTOR_SLOTS)) || (c->a == 6 && (c->b < 1 || c->b > OBJECT_FLAGS))) {
        fprintf(stderr, "skate_trace_main: S %ld %ld at update %u is out of range\n", c->a, c->b, c->update);
        exit(1);
    }
    switch (c->a) {
    case 1:
        hud_set_energy(g, (int)c->b);
        break;
    case 2:
        g->player.lives = (int8_t)c->b;
        hud_draw_lives(g);
        break;
    case 3:
        hud_set_score(g, (int32_t)c->b);
        break;
    case 4:
        g->weapon = (int16_t)c->b;
        break;
    case 5:
        g->actors[c->b].hp = (int16_t)c->c;
        break;
    case 6:
        g->object_flags[c->b] = c->c != 0;
        break;
    case 7:
        (void)hud_add_item(g, (int)c->b, (int)c->c);
        break;
    default:
        fprintf(stderr, "skate_trace_main: S %ld at update %u is unknown\n", c->a, c->update);
        exit(1);
    }
}

static void run_command(game_t *g, const command_t *c)
{
    switch (c->name) {
    case 'P':
        dump_pages(g);
        break;
    case 'G':
        g->player.x = (int16_t)c->a;
        g->player.y = (int16_t)c->b;
        g->player.y2 = (int16_t)c->b;
        g->player.state = PS_AIR_RIGHT;
        g->player.facing = 8;
        g->player.vy = 0;
        break;
    case 'S':
        set(g, c);
        break;
    case 'E':
        close_all();
        exit(0);
    default:
        fprintf(stderr, "skate_trace_main: command %c at update %u is unknown\n", c->name, c->update);
        exit(1);
    }
}

/* Did the update draw what was promised? */
static void check_promise(const game_t *g)
{
    static renderer_t canvas;

    if (runner.promised == NULL) {
        return;
    }

    if (g->in_level) {
        picture_draw(runner.promised, &canvas);
    }

    if (!g->in_level ||
        memcmp(canvas.pages[0], render_shown_pixels(&g->renderer), (size_t)SCREEN_W * PLAYFIELD_H) != 0) {
        fprintf(stderr, "skate_trace_main: the look ahead to update %u was wrong\n", runner.update);
        exit(5);
    }

    runner.promised = NULL;
}

static void look_ahead(const game_t *g)
{
    if (!g->in_level) {
        return;
    }

    runner.promised = ahead_picture(g);
    runner.level_updates++;
    runner.looks += runner.promised != NULL;
}

/* trace_Step */
static void before_update(game_t *g, game_place_t place, void *context)
{
    (void)context;
    check_promise(g);
    write_record(g, place);
    runner.update++;
    key_commands(g);
    for (int i = 0; i < 10; i++) {
        sound_tick(&g->sound);
    }
    while (runner.has_next && runner.next.update == runner.update) {
        command_t c = runner.next;
        fetch();
        run_command(g, &c);
        key_commands(g);
    }

    if (runner.look_ahead) {
        look_ahead(g);
    }
}

/* trace_Wait, then Kbd's answer from the queue */
static uint8_t before_key_wait(game_t *g, void *context)
{
    (void)context;
    dump_pages(g);
    if (runner.answer_read == runner.answer_write) {
        return SC_ENTER;
    }
    uint8_t scan = runner.answers[runner.answer_read];
    runner.answer_read = (runner.answer_read + 1) % WAIT_QUEUE_SIZE;
    return scan;
}

/* trace_Settings. And update 0's keys: Kbd takes them as the program starts, and nothing reads keys before. */
static void after_init(game_t *g, void *context)
{
    (void)context;
    key_commands(g);
    if (runner.settings.mute != 0) {
        menu_toggle_sound(g);
    }
    while (g->detail != runner.settings.detail) {
        menu_cycle_detail(g);
    }
}

/* The level to start on, and the objects already gone */
static void at_game_start(game_t *g, void *context)
{
    (void)context;
    g->level = (uint8_t)runner.settings.level;
    for (int i = 0; i < runner.settings.flag_count; i++) {
        g->object_flags[runner.settings.flags[i]] = false;
    }
}

static void read_settings(void)
{
    settings_t *s = &runner.settings;
    s->seed = (unsigned long)read_number();
    s->sound = (int)read_number();
    s->mute = (int)read_number();
    s->detail = (int)read_number();
    s->intro = (int)read_number();
    s->level = (int)read_number();
    s->quiet = (int)read_number();
    s->flag_count = (int)read_number();
    if (s->flag_count < 0 || s->flag_count > MAX_FLAGS || (s->sound != SOUND_ADLIB && s->sound != SOUND_SPEAKER) ||
        s->detail < 0 || s->detail > 2 || s->level < 0 || s->level >= LEVEL_COUNT) {
        fail("the script's settings line is wrong");
    }
    for (int i = 0; i < s->flag_count; i++) {
        s->flags[i] = (int)read_number();
        if (s->flags[i] < 1 || s->flags[i] > OBJECT_FLAGS) {
            fail("a flag is not 1 to 100");
        }
    }
}

static FILE *open_out(const char *folder, const char *name, const char *mode)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, mode);
    if (f == NULL) {
        fprintf(stderr, "skate_trace_main: cannot write %s\n", path);
        exit(1);
    }
    return f;
}

static void copy_scores(const char *from, const char *folder)
{
    uint8_t bytes[4096];
    FILE *out = open_out(folder, "HISCORES", "wb");
    FILE *in = from != NULL ? fopen(from, "rb") : NULL;
    if (from != NULL && in == NULL) {
        fprintf(stderr, "skate_trace_main: cannot read %s\n", from);
        exit(1);
    }
    size_t got = in != NULL ? fread(bytes, 1, sizeof bytes, in) : 0;
    if (in != NULL) {
        fclose(in);
    }
    if (fwrite(bytes, 1, got, out) != got || fclose(out) != 0) {
        fail("cannot write HISCORES");
    }
}

static const char usage[] = "usage: skate_trace_main [--ahead] SCRIPT ASSETS OUT_DIR [SCORE_FILE]\n"
                            "  --ahead    also work out each update ahead, and check that it comes so\n"
                            "  SCRIPT     a key script compiled by tools/skate/trace_format.py\n"
                            "  ASSETS     the assets folder\n"
                            "  OUT_DIR    where STATE.BIN, PIX.BIN, CHIP.BIN and HISCORES go\n"
                            "  SCORE_FILE the hiscores file to start with (none: an empty table)\n";

int main(int argc, char **argv)
{
    if (argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        fputs(usage, stdout);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--ahead") == 0) {
        runner.look_ahead = true;
        argc--;
        argv++;
    }
    if (argc < 4 || argc > 5) {
        fputs(usage, stderr);
        return 2;
    }
    char error[1024];
    assets_t *assets = assets_load(argv[2], error, sizeof error);
    if (assets == NULL) {
        fprintf(stderr, "skate_trace_main: %s\n", error);
        return 1;
    }
    static songs_t songs;
    if (!songs_load(&songs, argv[2], error, sizeof error)) {
        fprintf(stderr, "skate_trace_main: %s\n", error);
        return 1;
    }
    runner.script = fopen(argv[1], "r");
    if (runner.script == NULL) {
        fprintf(stderr, "skate_trace_main: cannot read %s\n", argv[1]);
        return 1;
    }
    read_settings();
    copy_scores(argc == 5 ? argv[4] : NULL, argv[3]);
    runner.state = open_out(argv[3], "STATE.BIN", "wb");
    runner.pixels = open_out(argv[3], "PIX.BIN", "wb");
    runner.chips = open_out(argv[3], "CHIP.BIN", "wb");
    fetch();

    static char scores_path[1024];
    snprintf(scores_path, sizeof scores_path, "%s/HISCORES", argv[3]);
    game_options_t options;
    memset(&options, 0, sizeof options);
    options.seed = (uint32_t)runner.settings.seed;
    options.scores_path = scores_path;
    options.songs = &songs;
    options.sound = (sound_mode_t)runner.settings.sound;
    options.skip_intro = runner.settings.intro == 0;
    options.hooks.after_init = after_init;
    options.hooks.before_update = before_update;
    options.hooks.before_key_wait = before_key_wait;
    options.hooks.at_game_start = at_game_start;
    options.quiet = runner.settings.quiet != 0;
    options.chip_write = write_chip;
    headless_set_time_limit(host_time_ms() + 3600000);

    game_run(assets, &options);
    close_all();
    return 0;
}
