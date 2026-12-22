#include "skate/game/menu.h"

#include "common/random.h"
#include "skate/game/scores.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    SONG_BANK_MENU = 0x267CC,
    MENU_X = 82
};

/* menu_Y, SKATE 20f7:017a */
static const int menu_y[MENU_LINES + 1] = {0, 54, 68, 96, 110, 138, 166};

/* menu_Text, SKATE 20f7:0126 */
static const char *const initial_text[MENU_LINES + 1] = {
    "",
    "  \x97\x87\x99\x8E\x84 \x9A\x8C\x87\x9A\x84",      /* logical 'התחלת המשחק', start the game */
    "   \x8D\x89\x90\x85\x8E\x80 \x84\x83\x99",         /* logical 'שדה אמונים', training ground */
    "\x9A\x8C\x92\x94\x85\x8E \x84\x97\x89\x86\x85\x8E", /* logical 'מוזיקה מופעלת', music on */
    " \x89\x8C\x8E\x89\x91\x97\x8E \x88\x85\x98\x94",    /* logical 'פרוט מקסימלי', maximal detail */
    "  \x84\x8C\x89\x84\x9A\x84 \x8C\x8B\x89\x84",       /* logical 'היכל התהילה', hall of fame */
    "      \x8D \x85 \x89 \x91",                         /* logical 'ס י ו ם', end */
};

static const char sound_off_text[] = "    \x9A\x85\x8C\x85\x97 \x80\x8C\x8C"; /* logical 'ללא קולות', without sounds */

/* game_DetailLabel, SKATE 20f7:03f6 */
static const char *const detail_labels[3] = {
    " \x89\x8C\x8E\x89\x90\x89\x8E \x88\x85\x98\x94", /* logical 'פרוט מינימלי', minimal detail */
    "  \x89\x90\x85\x90\x89\x81 \x88\x85\x98\x94", /* logical 'פרוט בינוני', medium detail */
    " \x89\x8C\x8E\x89\x91\x97\x8E \x88\x85\x98\x94", /* logical 'פרוט מקסימלי', maximal detail */
};

void menu_init_text(game_t *g)
{
    for (int i = 1; i <= MENU_LINES; i++) {
        text_set(g->menu_text[i], MENU_TEXT_SIZE, initial_text[i]);
    }
}

/* menu_DrawSprite, SKATE 196c:0000 */
static void put_sprite(game_t *g, int x, int y, int sprite)
{
    const sprite_t *s = game_sprite(g, sprite);
    if (s != NULL) {
        render_put(&g->renderer, &s->view, x, y);
    }
}

/* menu_ScatterSprite, SKATE 196c:0042 */
static void scatter_sprite(game_t *g, int sprite)
{
    int y = random_below(&g->random_seed, 128) + 64;
    int x = random_below(&g->random_seed, 320);

    if (sprite > 132) {
        x = random_below(&g->random_seed, 50);
        if (random_below(&g->random_seed, 2) == 0) {
            x = 319 - x;
        }
    }
    const sprite_t *s = game_sprite(g, sprite);
    if (s != NULL) {
        render_sprite_behind(&g->renderer, s, x, y, 2, 2, game_camera(g));
    }
}

/* menu_DrawBackdrop, SKATE 196c:00c7 */
static void draw_backdrop(game_t *g)
{
    g->scr_x = 0;
    g->scr_y = 0;
    g->page = (uint8_t)(1 - g->page);
    render_set_draw_page(&g->renderer, g->page);
    colors_set_background(&g->colors, 0, 0, 0);
    render_fill(&g->renderer, 0, 0, 319, 191, 1);
    sprite_table_load(&g->sprites, g->assets, SPRITES_MENU);

    put_sprite(g, 20, 176, 127);
    put_sprite(g, 236, 176, 127);
    put_sprite(g, 20, 32, 125);
    put_sprite(g, 236, 32, 125);
    for (int i = 1; i <= 8; i++) {
        put_sprite(g, 36, i * 16 + 32, 126);
        put_sprite(g, 252, i * 16 + 32, 126);
    }
    put_sprite(g, 0, 0, 128);
    put_sprite(g, 304, 0, 130);
    for (int i = 1; i <= 9; i++) {
        put_sprite(g, i * 32 - 16, 0, 129);
    }
    for (int i = 0; i <= g->detail + 2; i++) {
        scatter_sprite(g, random_below(&g->random_seed, 3) + 133);
    }
    for (int i = 0; i <= g->detail * 30 + 20; i++) {
        int a = random_below(&g->random_seed, 2);
        int b = random_below(&g->random_seed, 2);
        scatter_sprite(g, 132 - a * b);
    }
    sprite_table_load(&g->sprites, g->assets, SPRITES_NONE);
    render_show_page(&g->renderer, g->page);
}

void menu_toggle_sound(game_t *g)
{
    if (g->sound.on) {
        text_set(g->menu_text[3], MENU_TEXT_SIZE, sound_off_text);
    } else {
        text_set(g->menu_text[3], MENU_TEXT_SIZE, initial_text[3]);
    }
    sound_set_on(&g->sound, !g->sound.on);
}

void menu_cycle_detail(game_t *g)
{
    if (g->detail == 2) {
        g->detail = 0;
    } else {
        g->detail++;
    }
    text_set(g->menu_text[4], MENU_TEXT_SIZE, detail_labels[g->detail]);
}

/* menu_DrawItem, SKATE 196c:033c */
static void draw_item(game_t *g, int item, uint8_t font)
{
    g->font = font;
    text_draw(g, MENU_X, menu_y[item], g->menu_text[item]);
}

static void draw_all(game_t *g)
{
    draw_backdrop(g);
    for (int i = 1; i <= MENU_LINES; i++) {
        draw_item(g, i, 1);
    }
}

/* What Enter or Space does on line selected. Returns true if the menu is to be drawn again. */
static bool choose(game_t *g, int selected)
{
    switch (selected) {
    case 1:
        g->result = RES_PLAY;
        break;
    case 2:
        g->result = RES_TRAINING;
        break;
    case 3:
        menu_toggle_sound(g);
        return true;
    case 4:
        menu_cycle_detail(g);
        return true;
    case 5:
        g->result = RES_HISCORES;
        break;
    default:
        g->result = RES_EXIT;
        break;
    }
    return false;
}

void menu_main(game_t *g)
{
    g->font = 2;
    g->font = 1;
    keys_flush(&g->keys);
    draw_all(g);
    int selected = 1;
    g->result = RES_NONE;
    wait_fade_in(g, 1, 236);
    sound_load_bank(&g->sound, 0, SONG_BANK_MENU);
    sound_play_song(&g->sound, 0, 0, true);
    bool redraw = false;

    while (g->result == RES_NONE) {
        if (redraw) {
            draw_all(g);
            redraw = false;
        }
        draw_item(g, selected, 2);
        g->last_scan = wait_key(g);
        draw_item(g, selected, 1);

        switch (g->last_scan) {
        case SC_ESC:
            selected = 6;
            break;
        case SC_UP:
        case SC_LEFT:
            selected = selected == 1 ? 6 : selected - 1;
            break;
        case SC_DOWN:
        case SC_RIGHT:
            selected = selected == 6 ? 1 : selected + 1;
            break;
        case SC_ENTER:
        case SC_SPACE:
            redraw = choose(g, selected);
            break;
        default:
            break;
        }
    }
    sound_fade_out(&g->sound);
    wait_fade_out(g, 1, 236);
    g->font = 0;
    g->font = 0;
}

void menu_show_hiscores(game_t *g)
{
    g->font = 1;
    keys_flush(&g->keys);
    draw_backdrop(g);
    for (int i = 1; i <= SCORE_ENTRIES; i++) {
        int y = 12 * i + 40;
        uint8_t text[SCORE_TEXT_SIZE];
        g->font = 0;
        text_draw(g, 168, y + 2, g->hi.names[i]);
        scores_text(text, g->hi.scores[i]);
        g->font = 1;
        text_draw(g, 72, y, text);
    }
    wait_fade_in(g, 1, 236);
    wait_key(g);
    wait_fade_out(g, 1, 236);
    g->font = 0;
}
