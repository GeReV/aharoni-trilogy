#include "skate/game/game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/host.h"
#include "skate/game/ahead.h"
#include "skate/game/ending.h"
#include "skate/game/intro.h"
#include "skate/game/level.h"
#include "skate/game/menu.h"
#include "skate/game/motion.h"
#include "skate/game/scores.h"

static game_t game;

typedef struct map_size {
    int width, height, tiles;
} map_size_t;

/* The original's: levels 0 to 7, then the intro. */
static const map_size_t map_sizes[MAP_COUNT] = {
    {57, 17, 42},   {179, 22, 163}, {59, 23, 26}, {100, 100, 242}, {292, 34, 180},
    {161, 62, 129}, {77, 129, 119}, {40, 34, 17}, {20, 47, 6},
};

bool game_check_assets(const assets_t *assets, char *error, size_t error_size)
{
    for (int i = 0; i < MAP_COUNT; i++) {
        const map_size_t *size = &map_sizes[i];
        const tile_map_t *map = &assets->maps[i];
        char name[16] = "the intro";

        if (i != MAP_INTRO) {
            snprintf(name, sizeof name, "level %d", i);
        }

        if (map->width != size->width || map->height != size->height) {
            snprintf(error, error_size, "The map of %s must be %d tiles wide and %d high, not %d by %d.", name,
                     size->width, size->height, map->width, map->height);
            return false;
        }

        if (assets->tile_sets[i].count < size->tiles) {
            snprintf(error, error_size, "The map of %s must have at least %d tiles, not %d.", name, size->tiles,
                     assets->tile_sets[i].count);
            return false;
        }
    }

    return true;
}

/* ---- the sound driver on the host ---- */

static void write_to_host(void *context, uint32_t tick, chip_write_t write)
{
    static const host_chip_t chips[] = {HOST_CHIP_OPL2, HOST_CHIP_SPEAKER_DIVISOR, HOST_CHIP_SPEAKER_GATE};

    (void)context;
    (void)tick;
    host_write_chip(chips[write.chip], write.reg, write.value);
}

static unsigned driver_rate(void *context)
{
    return sound_ticks_per_second(context);
}

static void driver_tick(void *context)
{
    sound_tick(context);
}

/* The tests give a chip_write of their own, and the traces run the ticks themselves. */
static void init_sound(game_t *g, const game_options_t *options)
{
    if (options->chip_write != NULL || g->hooks.before_update != NULL) {
        sound_init(&g->sound, options->songs, options->sound, options->chip_write, options->hooks.context);
        return;
    }

    host_sound_driver_t driver = {driver_rate, driver_tick, NULL};

    driver.context = &g->sound;
    sound_init(&g->sound, options->songs, options->sound, write_to_host, NULL);
    host_start_sound_driver(&driver);
}

/* No tick runs after this: the songs may be freed. */
static void stop_sound(game_t *g)
{
    sound_shutdown(&g->sound);
    host_stop_sound_driver();
}

void game_quit(game_t *g)
{
    ahead_leave(g);
    stop_sound(g);
    host_shutdown();
    exit(0);
}

const sprite_t *game_sprite(const game_t *g, int sprite)
{
    if (sprite < 0 || sprite >= SPRITE_SLOTS) {
        return NULL;
    }
    return g->sprites.slots[sprite];
}

uint32_t game_new_serial(game_t *g)
{
    if (g->next_serial < FIRST_SERIAL) {
        g->next_serial = FIRST_SERIAL;
    }

    return g->next_serial++;
}

void game_flip_page(game_t *g)
{
    g->page = (uint8_t)(1 - g->page);
    render_set_draw_page(&g->renderer, g->page);
}

void game_put_sprite(game_t *g, int x, int y, int width, int height, int sprite)
{
    const sprite_t *s = game_sprite(g, sprite);
    if (s == NULL) {
        return;
    }
    image_view_t view = s->view; /* an edited picture smaller than the original's is not stretched */
    if (width < view.width) {
        view.width = width;
    }
    if (height < view.height) {
        view.height = height;
    }
    render_put(&g->renderer, &view, x, y);
}

camera_t game_camera(const game_t *g)
{
    camera_t camera;
    camera.x = g->scr_x * 8;
    camera.y = g->scr_y;
    return camera;
}

void game_load_map(game_t *g, int map)
{
    const tile_set_t *set = &g->assets->tile_sets[map];
    const tile_map_t *cells = &g->assets->maps[map];

    g->tile_set = set;
    g->tile_count = (uint8_t)set->count;
    memcpy(g->tile_attributes, set->attributes, (size_t)set->count * sizeof set->attributes[0]);
    g->map.width = cells->width;
    g->map.height = cells->height;
    memcpy(g->map.cells, cells->cells, (size_t)cells->width * (size_t)cells->height);
}

/* eng_InitGame, SKATE 1c62:0e27 */
static void init_game(game_t *g)
{
    g->sound.on = true;
    sound_start(&g->sound);
    render_init(&g->renderer);
    colors_init(&g->colors);
    g->last_tick = 0;
    g->page = 0;
    sprite_table_load(&g->sprites, g->assets, SPRITES_NONE);
    g->font = 0;
    render_panel(&g->renderer, &g->assets->panel); /* eng_DrawStatusPanel */
    scores_load(&g->hi, g->scores_path);
}

void game_run(const assets_t *assets, const game_options_t *options)
{
    game_t *g = &game;

    memset(g, 0, sizeof *g);
    g->assets = assets;
    g->hooks = options->hooks;
    g->scores_path = options->scores_path;
    g->key_repeat = options->key_repeat;
    g->quiet = options->quiet;
    g->random_seed = options->seed;
    g->original = options->original;
    g->smooth = options->smooth;
    motion_set_frame_rate(g, options->fps != 0 ? options->fps : DEFAULT_FPS);
    g->detail = 2;
    keys_init(&g->keys);
    menu_init_text(g);
    intro_init_objects(g);
    init_sound(g, options);

    init_game(g);
    if (g->hooks.after_init != NULL) {
        g->hooks.after_init(g, g->hooks.context);
    }
    if (!options->skip_intro) {
        intro_play(g);
    }
    do {
        menu_main(g);
        switch (g->result) {
        case RES_PLAY:
            game_play(g, true);
            if (g->result == RES_WON) {
                ending_the_end(g);
            }
            ending_record_score(g);
            break;
        case RES_TRAINING:
            game_play(g, false);
            break;
        case RES_HISCORES:
            menu_show_hiscores(g);
            break;
        default:
            break;
        }
    } while (g->result != RES_EXIT);
    stop_sound(g); /* eng_ShutdownAndExit */
}
