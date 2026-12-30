#include "isle/game/window.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "isle/game/ahead.h"
#include "isle/game/choice.h"
#include "isle/game/island_start.h"
#include "isle/game/tables.h"
#include "isle/game/wait.h"

enum {
    LETTER_W = 8,
    WINDOW_COLOR = 0x2D,
    SCROLL_EDGE_W = 8,
    SCROLL_EDGE_H = 16,
    IMAGE_SCROLL_EDGE = 4, /* two that take turns, and two torn ones */
    IMAGE_ROLL_TOP = 8,
    IMAGE_ROLL_MIDDLE = 10,
    IMAGE_ROLL_BOTTOM = 12,
    ROLL_STEP = 6,
    COLUMNS = SCREEN_W / 4,
    REVEAL_PASSES = 4, /* in one step */
    GAUGE_H = 8,
    CAPTION_W = 94,
    DIALOG_DELAY_MS = 200
};

/* ---- text ---- */

void window_text(game_t *g, int x, int y, const char *text)
{
    render_text(&g->renderer, &g->assets->font, x, y, text);
}

void window_text_aligned(game_t *g, int x, int y, const char *text, text_align_t align)
{
    int length = (int)strlen(text);

    if (g->language == HEBREW) {
        align = (text_align_t)(ALIGN_END - align);
    }

    if (align == ALIGN_MIDDLE) {
        x -= length * (LETTER_W / 2);
    } else if (align == ALIGN_END) {
        x += g->line_width - length * LETTER_W;
    }

    window_text(g, x, y, text);
}

void window_pascal_text(game_t *g, int x, int y, const uint8_t *text, text_align_t align)
{
    char copy[256];
    int length = text[0];

    for (int i = 0; i < length; i++) {
        copy[i] = (char)(text[i + 1] == 0 ? 1 : text[i + 1]); /* not drawn either, but no end */
    }

    copy[length] = '\0';
    window_text_aligned(g, x, y, copy, align);
}

/* ---- the scroll ---- */

/* One of the scroll's edge: every third is torn. */
static const image_view_t *edge_picture(game_t *g, int odd)
{
    int image = IMAGE_SCROLL_EDGE + odd;

    if (game_random(g, 3) == 0) {
        image += 2;
    }

    return &g->images.map[image].view;
}

void window_open(game_t *g, int x1, int y1, int x2, int y2)
{
    renderer_t *r = &g->renderer;
    int odd = 0;

    ahead_leave(g);
    render_set_draw_page(r, (uint8_t)(1 - r->shown_page));
    render_fill(r, x1, y1, x2 + 4, y2, WINDOW_COLOR);
    g->window.x1 = (int16_t)x1;
    g->window.y1 = (int16_t)y1;
    g->window.x2 = (int16_t)x2;
    g->window.y2 = (int16_t)y2;

    for (int y = y1; y < y2; y += SCROLL_EDGE_H) {
        render_put(r, edge_picture(g, odd), x1 - SCROLL_EDGE_W, y);
        render_put_mirrored(r, edge_picture(g, odd), x2 + 1, y);
        odd = 1 - odd;
    }
}

/* A roll of the scroll, at the height of its middle part. */
static void draw_roll(game_t *g, int ends, int y, int middle_y, int odd)
{
    renderer_t *r = &g->renderer;
    const image_view_t *end = &g->images.map[ends + odd].view, *middle = &g->images.map[IMAGE_ROLL_MIDDLE + odd].view;
    int left = g->window.x1 - 10, right = g->window.x2 - 9;

    render_put(r, end, left, y);
    render_put_mirrored(r, end, right, y);

    for (int x = left + 20; x < right; x += 16) {
        render_put(r, middle, x, middle_y);
    }
}

void window_unroll(game_t *g)
{
    renderer_t *r = &g->renderer;
    int width = g->window.x2 - g->window.x1 + 1, middle = (g->window.y2 - g->window.y1 + 1) / 2, odd = 0;
    int half = g->fast_scrolls != 0 ? middle - 12 : 0;

    render_set_draw_page(r, r->shown_page);

    while (middle > half) {
        half = half + ROLL_STEP > middle ? middle : half + ROLL_STEP;

        int top = g->window.y1 + middle - half, bottom = top + half * 2;

        render_copy_rect(r, (uint8_t)(1 - r->draw_page), r->draw_page, (g->window.x1 / 4 - 3) * 4, top,
                         (width / 4 + 7) * 4, half * 2);
        draw_roll(g, IMAGE_ROLL_TOP, top - 18, top - 16, odd);
        draw_roll(g, IMAGE_ROLL_BOTTOM, bottom - 1, bottom + 1, odd);
        odd = 1 - odd;
        wait_ms(g, UNROLL_STEP_MS);
    }
}

typedef struct column {
    int speed, bottom; /* in quarters of a row */
} column_t;

/* False when it was all there already. */
static bool reveal_more(renderer_t *r, column_t columns[COLUMNS])
{
    bool more = false;

    for (int i = 0; i < COLUMNS; i++) {
        column_t *c = &columns[i];

        if (c->bottom <= 0) {
            continue;
        }

        int y = c->bottom > c->speed ? c->bottom - c->speed : 0, height = c->speed % 4 != 0 ? c->speed + 4 : c->speed;

        render_copy_rect(r, (uint8_t)(1 - r->draw_page), r->draw_page, i * 4, y / 4, 4, height / 4);
        c->bottom -= c->speed;
        more = true;
    }

    return more;
}

void window_reveal_page(game_t *g)
{
    column_t columns[COLUMNS];
    bool more = true;

    for (int i = 0; i < COLUMNS; i++) {
        columns[i].bottom = SCREEN_H * 4;
        columns[i].speed = game_random(g, 6) + 4;
    }

    while (more) {
        for (int i = 0; more && i < REVEAL_PASSES; i++) {
            more = reveal_more(&g->renderer, columns);
        }

        wait_ms(g, REVEAL_STEP_MS);
    }
}

uint8_t window_run(game_t *g)
{
    window_unroll(g);
    keys_flush(&g->keys);
    wait_ms(g, DIALOG_DELAY_MS);
    return choice_wait(g, (uint8_t)(1 - g->renderer.draw_page));
}

/* ---- pictures ---- */

static void draw_centered(game_t *g, int x, int y, const image_view_t *view)
{
    render_put(&g->renderer, view, x - view->width / 2, y - view->height / 2);
}

void window_picture(game_t *g, int x, int y, int image)
{
    if (image < 0 || image >= IMAGE_COUNT) {
        return; /* only a damaged saved game or an edited island has such a number */
    }

    draw_centered(g, x, y, &g->images.map[image].view);
}

void window_extra(game_t *g, int x, int y, int image)
{
    draw_centered(g, x, y, &g->images.extra[image].view);
}

int window_picture_of_building(const game_t *g, int image, int player)
{
    if (image == IMAGE_STATUE) {
        return IMAGE_STATUE + 4;
    }

    if (image == IMAGE_HOME && g->players[player].level == 1) {
        return IMAGE_HOME_1;
    }

    if (image == IMAGE_HOME && g->players[player].level == 2) {
        return IMAGE_HOME_2;
    }

    return image;
}

void window_portrait(game_t *g, int x, int y, int image, int player)
{
    render_round_box(&g->renderer, x, y, 35, 34);
    window_picture(g, x + 17, y + 16, window_picture_of_building(g, image, player));
}

/* ---- buttons ---- */

void window_button(game_t *g, int x1, int y1, int x2, int y2, button_style_t style, uint8_t key)
{
    renderer_t *r = &g->renderer;

    if (style != BUTTON_OFF) {
        choice_add(g, x1 - 1, y1 - 1, x2 + 1, y2 + 1, key);
    }

    if (style == BUTTON_AREA) {
        return;
    }

    render_fill(r, x1 + 1, y1 + 1, x2, y2, 0x8E);
    render_fill(r, x1, y1, x2 - 1, y2 - 1, 0xE2);
    render_fill(r, x1 + 1, y1 + 1, x2 - 1, y2 - 1, style == BUTTON_ON ? 0xB8 : 0x64);
}

void window_buy_button(game_t *g, int x, int y, object_kind_t kind, uint8_t key, button_style_t style)
{
    char price[16];

    window_button(g, x, y, x + 70, y + 32, style, key);
    window_picture(g, x + 18, y + 16, window_picture_of_building(g, picture_of(kind), OWNER_PLAYER));
    snprintf(price, sizeof price, "%3d$", price_of(kind));
    window_text(g, x + 30, y + 12, price);
}

void window_text_button(game_t *g, int x, int y, button_style_t style, uint8_t key, const char *text)
{
    window_wide_button(g, x, y, (int)strlen(text) * LETTER_W, style, key, text);
}

void window_wide_button(game_t *g, int x, int y, int width, button_style_t style, uint8_t key, const char *text)
{
    window_button(g, x, y, x + width + 5, y + LETTER_W + 3, style, key);
    window_text_aligned(g, x + width / 2 + 3, y + 2, text, ALIGN_MIDDLE);
}

/* ---- gauges and captions ---- */

/* The 6-byte numbers have 40 bits, and each result is rounded to them. */
int window_gauge_length(int value, int most, int width)
{
    const uint64_t limit = (uint64_t)1 << 40;
    uint64_t divided, divisor = (uint64_t)(most > 0 ? most : 1) * 2, part;
    int shift = 0, dropped = 0;

    if (value <= 0 || most <= 0) {
        return 0;
    }

    if (value >= most) {
        return width;
    }

    for (divided = (uint64_t)value * 2; divided / divisor < limit / 2; divided *= 2) {
        shift++;
    }

    part = (divided + divisor / 2) / divisor * (uint64_t)width; /* the quotient, 2^shift times too large */

    while (part >> dropped >= limit) {
        dropped++;
    }

    if (dropped > 0) {
        part = (part + ((uint64_t)1 << (dropped - 1))) >> dropped << dropped;
    }

    assert(shift > 0); /* value is less than most */
    return (int)((part + ((uint64_t)1 << (shift - 1))) >> shift);
}

void window_gauge(game_t *g, int value, int most, int x, int y, int width)
{
    renderer_t *r = &g->renderer;
    int length = window_gauge_length(value, most, width);

    render_fill(r, x, y, x + length - 1, y + GAUGE_H - 1, 0x7C);
    render_fill(r, x, y + 1, x + length - 1, y + GAUGE_H - 2, 0xA0);
    render_fill(r, x, y + 2, x + length - 1, y + GAUGE_H - 3, 0xC4);
    render_fill(r, x + length, y, x + width - 1, y + GAUGE_H - 1, 0x10);
}

void window_caption(game_t *g, int x, int y, int player, const char *text)
{
    int name = player == OWNER_PLAYER ? 0 : island_enemy_people(g), flag_x = x, text_x = x + 38;
    const sprite_t *flag = &g->images.map[IMAGE_FLAG + g->players[player].color];

    if (g->language == HEBREW) {
        flag_x = x + CAPTION_W + 2;
        text_x = x;
    }

    g->line_width = CAPTION_W;
    window_pascal_text(g, text_x, y + 2, g->side_names[name], ALIGN_START);
    render_put(&g->renderer, &flag->view, flag_x, y);
    window_text_aligned(g, text_x, y + 12, text, ALIGN_START);
}
