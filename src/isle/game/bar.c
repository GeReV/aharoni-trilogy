#include "isle/game/bar.h"

#include <stdio.h>
#include <string.h>

#include "isle/game/tables.h"
#include "isle/game/window.h"

enum {
    PICTURE_PURSE = 90,
    PICTURE_COIN = 91,
    PICTURE_BAR = 92,
    PILE_WORTH = 40,
    PILE_COINS = 3,
    TEXT_SIZE = 256
};

static void turn_page(game_t *g)
{
    render_set_draw_page(&g->renderer, (uint8_t)(1 - g->renderer.draw_page));
}

void bar_draw(game_t *g)
{
    render_put(&g->renderer, &g->images.extra[PICTURE_BAR].view, 0, VIEW_H);
}

/* ---- messages ---- */

void bar_clear_messages(game_t *g)
{
    for (int i = 0; i < MESSAGE_LINES; i++) {
        g->message_lines[i][0] = 0;
    }

    g->message_top = 0;
}

void bar_draw_messages(game_t *g)
{
    g->line_width = 200;

    for (int page = 0; page < 2; page++) {
        turn_page(g);
        render_fill(&g->renderer, 59, 204, 258, 235, 45);

        for (int i = 0; i < MESSAGE_LINES; i++) {
            window_pascal_text(g, 59, 204 + i * 8, g->message_lines[(g->message_top + i) % MESSAGE_LINES], ALIGN_START);
        }
    }
}

static uint8_t *top_line(game_t *g)
{
    return g->message_lines[g->message_top];
}

/* The line after the last is the first one. */
static void next_line(game_t *g)
{
    g->message_top = (int16_t)((g->message_top + 1) % MESSAGE_LINES);
}

static void add_character(uint8_t *line, uint8_t character)
{
    line[0]++;
    line[line[0]] = character;
}

/* A longer word than a line, which no message has, is cut; the original wrote on behind it. */
static void add_word(game_t *g, const char *word, size_t length)
{
    if (length > MESSAGE_WIDTH) {
        length = MESSAGE_WIDTH;
    }

    if (length + top_line(g)[0] > MESSAGE_WIDTH) {
        next_line(g);
        top_line(g)[0] = 0;
    }

    for (size_t i = 0; i < length; i++) {
        add_character(top_line(g), (uint8_t)word[i]);
    }
}

static void add_space(game_t *g)
{
    if (top_line(g)[0] == MESSAGE_WIDTH) {
        next_line(g);
        top_line(g)[0] = 0;
    }

    add_character(top_line(g), ' ');
}

void bar_add_message(game_t *g, const char *text)
{
    top_line(g)[0] = 0;

    while (*text != '\0') {
        size_t length = strcspn(text, " ");

        add_word(g, text, length);
        text += length;

        for (; *text == ' '; text++) {
            add_space(g);
        }
    }

    next_line(g);
    bar_draw_messages(g);
}

void bar_add_numbered_message(game_t *g, int message)
{
    bar_add_message(g, text_message((language_t)g->language, message));
}

void bar_add_kind_message(game_t *g, int kind, int message)
{
    language_t language = (language_t)g->language;
    const char *name = text_kind(language, kind), *text = text_message(language, message);
    char line[TEXT_SIZE];

    snprintf(line, sizeof line, "%s %s", language == HEBREW ? text : name, language == HEBREW ? name : text);
    bar_add_message(g, line);
}

/* ---- numbers ---- */

/* A pile of up to three coins for each $40. */
static void draw_piles(game_t *g, int dollars)
{
    const image_view_t *coin = &g->images.extra[PICTURE_COIN].view;

    for (int pile = 0; pile < COIN_PILES && dollars > 0; pile++, dollars -= PILE_WORTH) {
        int coins = dollars / PILE_WORTH + 1;

        for (int i = 0; i < coins && i < PILE_COINS; i++) {
            render_put(&g->renderer, coin, coin_columns[pile] * 3 + 292, coin_rows[pile] * 2 + 220 - i * 4);
        }
    }
}

void bar_show_money(game_t *g, int player)
{
    char number[16], text[16];

    g->money_shown = g->players[player].money / DOLLAR;
    snprintf(number, sizeof number, "%4ld", (long)g->money_shown);
    snprintf(text, sizeof text, "%.6s$", number); /* a String[6] */

    for (int page = 0; page < 2; page++) {
        turn_page(g);
        render_put(&g->renderer, &g->images.extra[PICTURE_PURSE].view, 279, 204);
        draw_piles(g, (int16_t)g->money_shown);
        window_text(g, 278, 205, text);
    }
}

void bar_show_year(game_t *g)
{
    char text[16];

    snprintf(text, sizeof text, "%4d", g->settings.game_years);
    text[5] = '\0'; /* a String[5] */

    for (int page = 0; page < 2; page++) {
        turn_page(g);
        render_fill(&g->renderer, 9, 213, 39, 219, 0);
        window_text(g, 8, 213, text);
    }
}
