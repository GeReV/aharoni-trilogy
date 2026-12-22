#include "skate/game/game.h"

#include <stdlib.h>
#include <string.h>

#include "host/host.h"
#include "skate/game/ending.h"
#include "skate/game/intro.h"
#include "skate/game/level.h"
#include "skate/game/menu.h"
#include "skate/game/scores.h"

static game_t game;

void game_quit(game_t *g)
{
    (void)g;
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
    g->detail = 2;
    keys_init(&g->keys);
    menu_init_text(g);
    intro_init_objects(g);
    sound_init(&g->sound, options->songs, options->sound, options->chip_write, options->hooks.context);
    g->sound_at_ms = host_time_ms();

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
    sound_shutdown(&g->sound); /* eng_ShutdownAndExit */
}
