/* reach_tool: is every place that the original's skater reaches still in reach with faster movement? And does the
 * improved game stand up to random keys? See print_usage. Exit: 0 done, 1 error, 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "host/host.h"
#include "skate/game/game.h"
#include "skate/game/hud.h"
#include "skate/game/level.h"
#include "skate/game/motion.h"
#include "skate/game/songs.h"
#include "skate/game/terrain.h"
#include "skate/game/wait.h"

const host_program_t host_program = {"skate_reach_tool", "skate_reach_tool"};

enum {
    MAX_UPDATES = 26, /* of a try */
    LATE_UPDATES = 2, /* the original gets so many more, as it answers a key later */
    REST_UPDATES = 8, /* the board comes to rest: a wheel over an edge sinks a little with each */
    KEY_STEP_MS = 35, /* the keys come this much later from column to column, up to twice */
    MAX_COLUMNS = 640,
    MAX_ROWS = 64,
    LAST_LEVEL = 7
};

typedef enum end_kind {
    END_NOWHERE, /* it fell out of the level, or is still on its way */
    END_RIDES, /* on the ground all the time */
    END_STANDS,
    END_HANGS,
    END_DIES,
    END_LEAVES /* the level */
} end_kind_t;

typedef struct end {
    uint8_t kind; /* end_kind_t */
    bool tried;
    uint8_t updates; /* of the try, until then */
    int16_t x, y;
} end_t;

typedef struct action {
    const char *name;
    int8_t dir;
    bool rides, jumps, grabs;
} action_t;

static const action_t actions[] = {
    {"ride-right", 1, true, false, false},       {"ride-left", -1, true, false, false},
    {"jump-right", 1, true, true, false},        {"jump-left", -1, true, true, false},
    {"stand-jump-right", 1, false, true, false}, {"stand-jump-left", -1, false, true, false},
    {"grab-right", 1, true, true, true},         {"grab-left", -1, true, true, true},
    {"stand-grab-right", 1, false, true, true},  {"stand-grab-left", -1, false, true, true},
};

enum {
    ACTIONS = sizeof actions / sizeof actions[0]
};

static game_t *playing; /* game_run's */
static int level;
static int updates_wanted; /* 0: look at the places */
static uint32_t random_state;

/* ---- places ---- */

static game_t base, g; /* the level as it starts; a try */
static game_t rested[2]; /* the skater in one place, in the improved game and the original */
static end_t ends[2][ACTIONS][MAX_COLUMNS][MAX_ROWS];

/* Nothing that could hurt or move by itself: only what one stands on or runs into. */
static void clear_actors(game_t *game)
{
    for (int i = 1; i <= ACTOR_SLOTS; i++) {
        actor_t *a = &game->actors[i];

        if ((a->contact & (TER_GROUND | TER_WALL)) == 0 || a->kind != KIND_STATIC) {
            memset(a, 0, sizeof *a);
        }
    }
}

/* Returns false when the level is over. */
static bool update(void)
{
    level_begin_update(&g);
    g.in_level = true;
    wait_show_page(&g);
    g.in_level = false;
    return !level_finish_update(&g);
}

static void put_skater(int x, int y, int dir)
{
    player_t *p = &g.player;

    g = base;
    p->state = dir > 0 ? PS_RIDE_RIGHT : PS_RIDE_LEFT;
    p->facing = (int8_t)(8 * dir);
    p->x = (int16_t)x;
    p->y = p->y2 = p->y_at_frame = p->y_prev_frame = (int16_t)y;
    p->vx = p->vy = 0;
    p->pose = dir > 0 ? 8 : 0x19;
    keys_init(&g.keys);
}

static bool is_in_the_air(void)
{
    return g.player.state == PS_AIR_LEFT || g.player.state == PS_AIR_RIGHT;
}

static bool is_riding(void)
{
    return g.player.state == PS_RIDE_LEFT || g.player.state == PS_RIDE_RIGHT;
}

static int updates_done;

static end_t end_here(end_kind_t kind)
{
    end_t end;

    end.kind = (uint8_t)kind;
    end.tried = true;
    end.x = g.player.x;
    end.y = g.player.y;
    end.updates = (uint8_t)updates_done;
    return end;
}

static bool flew;
static end_t first_end; /* where the skater first landed, grabbed a ledge or died */

/* The board rolls on after a landing: only the pictures show where that was. */
static void look_for_end(void)
{
    if (first_end.tried) {
        return;
    }

    flew |= is_in_the_air();

    if (g.player.state == PS_KILLED) {
        first_end = end_here(END_DIES);
    } else if (g.player.state == PS_HANG) {
        first_end = end_here(END_HANGS);
    } else if (is_riding() && flew) {
        first_end = end_here(END_STANDS);
    }
}

/* A ride without a flight ends where the skater is after all the updates. */
static end_t follow(const action_t *action)
{
    int updates = MAX_UPDATES + (g.original ? LATE_UPDATES : 0);

    flew = false;
    memset(&first_end, 0, sizeof first_end);

    for (updates_done = 0; updates_done < updates && !first_end.tried; updates_done++) {
        bool goes_on = update();

        look_for_end();

        if (flew) {
            headless_push(HOST_EVENT_KEY_UP, SC_Z, 0);
        }

        if (!goes_on && !first_end.tried) {
            return end_here(g.result == RES_NEXT_LEVEL ? END_LEAVES : END_NOWHERE);
        }

        if (g.level == 4 && g.player.x >= 4512) { /* the flight to level 5 comes next */
            return end_here(END_LEAVES);
        }
    }

    if (first_end.tried) {
        if (g.player.state == PS_KILLED) { /* by what it landed on */
            first_end.kind = END_DIES;
        }

        return first_end;
    }

    return end_here(is_riding() && action->rides && !action->jumps ? END_RIDES : END_NOWHERE);
}

static void drop_events(void)
{
    host_event_t event;

    headless_advance(1000);

    while (host_poll_event(&event)) {
    }
}

static void rest(int x, int y, int dir, bool original)
{
    put_skater(x, y, dir);
    g.original = original;
    g.quick.playing = true;

    for (int i = 0; i < REST_UPDATES; i++) {
        (void)update();
    }

    rested[original] = g;
}

static end_t try_action(const action_t *action, bool original, uint32_t delay)
{
    g = rested[original];
    g.sound_at_ms = host_time_ms();
    (void)update(); /* the clocks start again */
    (void)update();

    if (action->rides) {
        headless_push(HOST_EVENT_KEY_DOWN, action->dir > 0 ? SC_RIGHT : SC_LEFT, delay);
    }

    if (action->grabs) {
        headless_push(HOST_EVENT_KEY_DOWN, SC_X, delay);
    }

    if (action->jumps) {
        headless_push(HOST_EVENT_KEY_DOWN, SC_Z, delay);
    }

    end_t end = follow(action);

    drop_events();
    return end;
}

/* Does the skater come to rest here? */
static bool can_stand(int x, int y, int dir)
{
    put_skater(x, y, dir);
    g.original = true;

    if (!collision_column_is_free(&g, x, y - 48, y, y - 8)) {
        return false;
    }

    for (int i = 0; i < 2; i++) {
        if (!update() || !is_riding() || g.player.back_in_air) {
            return false;
        }
    }

    return g.player.x == x && abs(g.player.y - y) <= 1;
}

static bool same_end(const end_t *a, const end_t *b)
{
    if (level == 3 && a->kind == END_LEAVES && b->kind == END_STANDS) {
        return true; /* a jump may pass over this exit, which is only on the ground; one can ride back */
    }

    if (a->kind != b->kind) { /* out of time? */
        return (b->kind == END_NOWHERE || b->kind == END_RIDES) && a->updates >= MAX_UPDATES - 1;
    }

    if (a->kind == END_STANDS || a->kind == END_HANGS) {
        return a->x == b->x && a->y == b->y;
    }

    /* A ride goes on for as long as it is given, by 8 pixels an update; a death may show a little later. */
    return a->kind != END_RIDES || abs(a->x - b->x) <= (LATE_UPDATES + 1) * 8;
}

static void try_place(int column, int row, int y)
{
    int x = column * 8;
    uint32_t delay = (uint32_t)(column % 3) * KEY_STEP_MS;

    for (int dir = -1; dir <= 1; dir += 2) {
        if (!can_stand(x, y, dir)) {
            continue;
        }

        rest(x, y, dir, true);
        rest(x, y, dir, false);

        for (int i = 0; i < ACTIONS; i++) {
            if (actions[i].dir == dir) {
                ends[0][i][column][row] = try_action(&actions[i], true, delay);
                ends[1][i][column][row] = try_action(&actions[i], false, delay);
            }
        }
    }
}

static void print_result(void)
{
    static const char *const names[] = {"nowhere", "rides", "stands", "hangs", "dies", "leaves"};
    int tried = 0;
    int differing = 0;

    for (int i = 0; i < ACTIONS; i++) {
        for (int column = 0; column < MAX_COLUMNS; column++) {
            for (int row = 0; row < MAX_ROWS; row++) {
                const end_t *a = &ends[0][i][column][row];
                const end_t *b = &ends[1][i][column][row];

                tried += a->tried;

                if (!a->tried || same_end(a, b)) {
                    continue;
                }

                differing++;
                printf("differs: %s from column %d row %d: %s %d %d, now %s %d %d\n", actions[i].name, column, row,
                       names[a->kind], a->x, a->y, names[b->kind], b->x, b->y);
            }
        }
    }

    printf("level %d: %d tries, %d differ\n", level, tried, differing);
}

static void look_at_places(void)
{
    headless_on_present(look_for_end);
    base = *playing;
    memset(&base.hooks, 0, sizeof base.hooks);
    base.sound.write = NULL;
    base.quiet = true;
    motion_set_frame_rate(&base, 60);
    base.detail = 0;
    base.smooth = false;
    base.in_level = false;
    base.player.energy = MAX_ENERGY;
    clear_actors(&base);

    for (int column = 1; column < base.map.width * 2 - 1 && column < MAX_COLUMNS; column++) {
        for (int row = 3; row < base.map.height && row < MAX_ROWS; row++) {
            terrain_t t = terrain_at(&base, column * 8, row * TILE_SIZE);

            if ((t.kind & TER_GROUND) != 0) {
                try_place(column, row, row * TILE_SIZE + 14 - t.height);
            }
        }
    }

    print_result();
    exit(0);
}

/* ---- random keys ---- */

static unsigned random_number(unsigned below)
{
    random_state = random_state * 1103515245u + 12345u;
    return (random_state >> 16) % below;
}

static void push(uint8_t key, bool down, uint32_t delay)
{
    headless_push(down ? HOST_EVENT_KEY_DOWN : HOST_EVENT_KEY_UP, key, delay);
}

static void press_something(void)
{
    static const uint8_t keys[] = {SC_LEFT, SC_RIGHT, SC_LEFT,  SC_RIGHT, SC_UP, SC_DOWN,  SC_Z,
                                   SC_Z,    SC_X,     SC_SPACE, SC_ENTER, SC_F6, SC_COMMA, SC_PERIOD};
    static const uint8_t rare[] = {SC_F8, SC_F9, SC_F1, SC_F2};

    if (random_number(12) != 0) {
        uint8_t key = keys[random_number(sizeof keys)];
        push(key, !playing->keys.down[key], 0);
        return;
    }

    uint8_t key = rare[random_number(sizeof rare)];
    push(key, true, 0);
    push(key, false, 10);

    if (key == SC_F1) { /* and on */
        push(SC_S, true, 60);
        push(SC_S, false, 70);
    }
}

static void play_randomly(void)
{
    static uint32_t next_ms;
    static int16_t last_frame;
    static int updates;
    uint32_t now = host_time_ms();

    playing->player.energy = MAX_ENERGY;
    playing->player.lives = 5;

    if (playing->frame_count != last_frame) {
        last_frame = playing->frame_count;
        updates++;
    }

    if (updates >= updates_wanted) {
        printf("level %d: %d updates\n", level, updates);
        exit(0);
    }

    if ((int32_t)(now - next_ms) >= 0) {
        next_ms = now + 20 + random_number(200);
        press_something();
    }
}

/* ---- the game around it ---- */

static void remember(game_t *game, void *context)
{
    (void)context;
    playing = game;
}

static void on_present(void)
{
    static uint32_t next_ms;
    uint32_t now = host_time_ms();

    if (playing == NULL) {
        return;
    }

    if (!playing->in_level) {
        if (now >= next_ms) { /* through the menu, hints and scenes */
            next_ms = now + 400;
            push(SC_ENTER, true, 0);
            push(SC_ENTER, false, 0);
        }
    } else if (playing->level != level) {
        if (playing->frame_count > 3) {
            playing->next_level = (uint16_t)level;
            playing->result = RES_NEXT_LEVEL;
        }
    } else if (updates_wanted > 0) {
        play_randomly();
    } else if (playing->frame_count > 3) {
        look_at_places();
    }
}

static void print_usage(FILE *out)
{
    fputs("usage: skate_reach_tool ASSETS LEVEL\n"
          "       skate_reach_tool --random ASSETS LEVEL UPDATES SEED\n"
          "       skate_reach_tool --help\n"
          "Without --random: from everywhere in the level where the skater can stand, tries to ride, jump and grab in\n"
          "the original and in the improved game, and prints each try that does not end the same: where the skater "
          "first\n"
          "lands, grabs a ledge or dies.\n"
          "  ASSETS   the assets folder\n"
          "  LEVEL    1 to 7\n"
          "  UPDATES  how long to play with random keys, more than 0\n"
          "  SEED     of the random keys\n",
          out);
}

static bool parse_number(const char *text, long least, long most, long *value)
{
    char *end;

    *value = strtol(text, &end, 10);
    return end != text && *end == '\0' && *value >= least && *value <= most;
}

int main(int argc, char **argv)
{
    static songs_t songs;
    char error[512];
    long number = 0;
    long updates = 0;
    long seed = 1;
    bool randomly = argc == 6 && strcmp(argv[1], "--random") == 0;

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    char **values = argv + (randomly ? 2 : 1);

    if ((!randomly && argc != 3) || !parse_number(values[1], 1, LAST_LEVEL, &number) ||
        (randomly && (!parse_number(values[2], 1, 1000000, &updates) || !parse_number(values[3], 0, 1000000, &seed)))) {
        print_usage(stderr);
        return 2;
    }

    const assets_t *assets = assets_load(values[0], error, sizeof error);

    if (assets == NULL || !songs_load(&songs, values[0], error, sizeof error)) {
        fprintf(stderr, "skate_reach_tool: %s\n", error);
        return 1;
    }

    level = (int)number;
    updates_wanted = (int)updates;
    random_state = (uint32_t)seed;
    host_set_picture_size(SCREEN_W, SCREEN_H);
    headless_on_present(on_present);
    headless_set_time_limit(4000000000u);

    game_options_t options;
    memset(&options, 0, sizeof options);
    options.seed = (uint32_t)seed;
    options.scores_path = "";
    options.songs = &songs;
    options.sound = SOUND_ADLIB;
    options.skip_intro = true;
    options.smooth = true;
    options.hooks.after_init = remember;
    game_run(assets, &options);
    fputs("skate_reach_tool: the game ended\n", stderr);
    return 1;
}
