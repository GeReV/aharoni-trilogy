#include "skate/game/level.h"

#include <string.h>

#include "common/random.h"
#include "skate/game/actor.h"
#include "skate/game/actors.h"
#include "skate/game/contacts.h"
#include "skate/game/flight.h"
#include "skate/game/hud.h"
#include "skate/game/items.h"
#include "skate/game/level_data.h"
#include "skate/game/menu.h"
#include "skate/game/player.h"
#include "skate/game/quick.h"
#include "skate/game/scene.h"
#include "skate/game/spawn.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"
#include "skate/game/weapon.h"

enum {
    FADE_FIRST = 1,
    FADE_LAST = 236,
    START_LIVES = 5
};

const long level_song_offsets[LEVEL_COUNT] = {142061, 0, 18808, 23861, 29574, 57829, 78462, 94635};

/* logical 'לחץ <ESC> כדי לחזור לתפריט', press <ESC> to return to the menu */
static const char training_text[] = "\x88\x89\x98\x94\x9A\x8C \x98\x85\x86\x87\x8C \x89\x83\x8B <ESC> \x95\x87\x8C";

void level_load_graphics(game_t *g, uint8_t level)
{
    sprite_table_load(&g->sprites, g->assets, (sprite_set_t)(SPRITES_LEVEL0 + level));
    game_load_map(g, level);
}

void level_init(game_t *g, uint8_t from_level, uint8_t level, bool fresh)
{
    g->actor_top = 30;
    g->player.overlay_sprite = 0;
    g->weapon_cooldown = 0;
    g->exit_open = false;
    if (fresh) {
        sound_load_bank(&g->sound, 0, level_song_offsets[level]);
        sound_play_song(&g->sound, 0, 0, true);
    }
    level_data_place(g, from_level, level);
}

/* scr_FollowPlayer, SKATE 1000:219c */
static void follow_player(game_t *g)
{
    const player_t *p = &g->player;

    if (g->freeze) {
        return;
    }
    int foot_y = player_pose_camera_y[p->pose] + p->y;
    int column = p->x / 8;
    if (column - g->scr_x > 22) {
        g->scr_x++;
    }
    if (column - g->scr_x < 16) {
        g->scr_x--;
    }
    if (foot_y - g->scr_y > 128) {
        g->scr_y = (int16_t)(g->scr_y + 2);
    }
    if (foot_y - 62 - g->scr_y < 64) {
        g->scr_y = (int16_t)(g->scr_y - 2);
    }
    if (column - g->scr_x > 30) {
        g->scr_x = (int16_t)(column - 30);
    }
    if (column - g->scr_x < 8) {
        g->scr_x = (int16_t)(column - 8);
    }
    if (foot_y - g->scr_y > 160) {
        g->scr_y = (int16_t)(foot_y - 160);
    }
    if (foot_y - 62 - g->scr_y < 32) {
        g->scr_y = (int16_t)(foot_y - 62 - 32);
    }
    if (g->scr_x < 0) {
        g->scr_x = 0;
    }
    if (g->scr_x + 40 > g->map.width * 2) {
        g->scr_x = (int16_t)(g->map.width * 2 - 40);
    }
    if (g->scr_y < 0) {
        g->scr_y = 0;
    }
    if (g->scr_y + 192 > g->map.height * 16) {
        g->scr_y = (int16_t)(g->map.height * 16 - 192);
    }
}

static void next_level(game_t *g, uint16_t level)
{
    g->result = RES_NEXT_LEVEL;
    g->next_level = level;
}

/* The ways out of a level; true when the level ends at once. */
static bool check_exits(game_t *g)
{
    const player_t *p = &g->player;
    bool riding = p->state == PS_RIDE_RIGHT || p->state == PS_RIDE_LEFT;

    if ((g->level == 1 || g->level == 2) && g->exit_open) {
        next_level(g, (uint16_t)(g->level + 1));
    } else if (g->level == 3 && player_in_rect(g, 1540, 335, 1572, 335)) {
        next_level(g, 4);
    } else if (g->level == 4 && p->x >= 4520 && p->y == 447 && riding) {
        flight_pick_up(g);
        flight_to_level5(g);
        next_level(g, 5);
        return true;
    } else if (g->level == 5 && p->x >= 2544 && !g->object_flags[25]) {
        next_level(g, 6);
        return true;
    } else if (g->level == 6 && p->x >= 1168 && p->y <= 255 && p->y >= 191) {
        next_level(g, 7);
        return true;
    }
    return false;
}

/* The next slot with something in it, by step 1 or -1, round from 6 to 0. */
static void step_cursor(game_t *g, int step)
{
    int k = g->hud_cursor;

    do {
        k += step;
        if (k < 0) {
            k = HUD_ITEM_SLOTS;
        } else if (k > HUD_ITEM_SLOTS) {
            k = 0;
        }
    } while (g->hud_slots[k] <= 0);
    hud_move_cursor(g, k);
}

/* game_CycleDetail, SKATE 1000:51e7 */
static void cycle_detail(game_t *g)
{
    menu_cycle_detail(g);
    scene_show_message(g, g->menu_text[4], 40); /* game_DetailLabel[game_Detail] */
}

static void read_key(game_t *g)
{
    g->last_scan = wait_key(g);
    switch (g->last_scan) {
    case SC_COMMA:
        step_cursor(g, -1);
        break;
    case SC_PERIOD:
        step_cursor(g, 1);
        break;
    case SC_ESC:
        g->result = g->keys.down[SC_CTRL] ? RES_LIFE_LOST : RES_GAME_OVER;
        break;
    case SC_ENTER:
        items_use(g, g->hud_cursor);
        break;
    case SC_F2:
        cycle_detail(g);
        break;
    case SC_F1:
        (void)wait_key(g); /* a pause, until a key */
        break;
    case SC_S:
        if (g->keys.down[SC_CTRL]) {
            menu_toggle_sound(g);
        }
        break;
    default:
        break;
    }
}

void level_begin_update(game_t *g)
{
    g->frame_count++;

    if (!quick_is_running(g)) {
        quick_hand_over(g);
        follow_player(g);
    }

    render_animate_tiles(&g->map, g->tile_set, g->scr_x / 2, g->scr_y / 16, g->frame_count);
    (void)scene_record(g);
    scene_finish(g);
}

bool level_finish_update(game_t *g)
{
    if (g->event != SND_NONE) {
        sound_play_effect(&g->sound, &g->random_seed, (sound_effect_t)g->event);
        g->event = SND_NONE;
    }
    if (check_exits(g)) {
        return true;
    }
    player_update(g);
    if (g->scr_y + 240 < g->player.y) {
        g->result = RES_LIFE_LOST;
        return true;
    }
    actors_update(g);
    if (random_below(&g->random_seed, 30) == 0) {
        spawn_random_enemy(g);
    }
    if (g->player.state != PS_KILLED) {
        contacts_check(g);
    }
    if (g->keys.down[SC_SPACE]) {
        weapon_choose_aim(g);
    }
    if (keys_pending(&g->keys)) { /* game_KeyPollAlways is always false */
        read_key(g);
    }
    return g->result != RES_NONE;
}

void level_play(game_t *g)
{
    g->freeze = false;
    g->frame_count = 0;
    g->scr_x = 0;
    g->scr_y = 0;
    g->puff_count = 0;
    g->event = SND_NONE;
    g->quick.moving = false;
    picture_reset(&g->pictures);
    follow_player(g);
    scene_render_and_show(g);
    wait_fade_in(g, FADE_FIRST, FADE_LAST);
    keys_flush(&g->keys);
    g->quick.playing = g->hooks.before_update == NULL; /* traces are of the original's rules */
    do {
        level_begin_update(g);
        g->in_level = true;
        wait_show_page(g);
        g->in_level = false;
    } while (!level_finish_update(g));
    g->quick.playing = false;
}

static void set_up_game(game_t *g)
{
    hud_set_score(g, 0);
    for (int i = 1; i <= OBJECT_FLAGS; i++) {
        g->object_flags[i] = true;
    }
    g->level = 1;
    if (g->hooks.at_game_start != NULL) {
        g->hooks.at_game_start(g, g->hooks.context);
    }
    memset(g->actors, 0, sizeof g->actors);
    hud_reset_slots(g);
    g->player.lives = START_LIVES;
    hud_draw_lives(g);
    g->weapon = 1;
    actor_clear(g, 1, 30);
    hud_set_energy(g, MAX_ENERGY);
    g->message_timer = 0;
}

static void train(game_t *g)
{
    bool fresh = true;

    do {
        text_set(g->message, sizeof g->message, training_text);
        g->message_timer = -1;
        g->message_y = 40;
        g->level = 0;
        level_load_graphics(g, 0);
        actor_clear(g, 31, ACTOR_SLOTS);
        level_init(g, 0, 0, fresh);
        g->result = RES_NONE;
        level_play(g);
        wait_fade_out(g, FADE_FIRST, FADE_LAST);
        fresh = false;
    } while (g->result != RES_GAME_OVER);
}

void game_play(game_t *g, bool full_game)
{
    uint8_t from_level = 0;
    bool fresh = true;

    set_up_game(g);
    if (!full_game) {
        train(g);
        return;
    }
    do {
        level_load_graphics(g, g->level);
        actor_clear(g, 31, ACTOR_SLOTS);
        level_init(g, from_level, g->level, fresh);
        g->result = RES_NONE;
        level_play(g);
        if (g->result == RES_NEXT_LEVEL || g->result == RES_WON) {
            sound_fade_out(&g->sound);
        }
        wait_fade_out(g, FADE_FIRST, FADE_LAST);
        if (g->result == RES_NEXT_LEVEL) {
            from_level = g->level;
            g->level = (uint8_t)g->next_level;
            fresh = true;
        } else if (g->result == RES_LIFE_LOST) {
            fresh = false;
            g->player.lives--;
            hud_draw_lives(g);
            if (g->player.lives == 0) {
                g->result = RES_GAME_OVER;
            }
            hud_set_energy(g, MAX_ENERGY);
        }
    } while (g->result != RES_WON && g->result != RES_GAME_OVER);
}
