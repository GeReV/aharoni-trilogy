#include "isle/game/text_input.h"

#include <string.h>

#include "isle/game/wait.h"
#include "isle/game/window.h"

enum {
    LETTER_W = 8,
    LETTER_H = 8,
    FIELD_EDGE = 0x91,
    FIELD_COLOR = 0xBC,
    CURSOR = '@', /* the font has a star there */
    CHAR_ENTER = 13,
    CHAR_ESC = 27
};

typedef struct field {
    int x, y; /* of the first letter */
    int length;
    uint8_t *text; /* the first letter is text[1] */
} field_t;

static void draw_letter(game_t *g, const field_t *f, int at, int letter)
{
    char text[2];

    text[0] = (char)letter;
    text[1] = '\0';
    window_text(g, f->x + (at - 1) * LETTER_W, f->y, text);
}

static void clear_letters(game_t *g, const field_t *f, int first, int last)
{
    render_fill(&g->renderer, f->x + (first - 1) * LETTER_W, f->y, f->x + last * LETTER_W - 1, f->y + LETTER_H - 1,
                FIELD_COLOR);
}

static void draw_all(game_t *g, const field_t *f)
{
    for (int i = 1; i <= f->text[0]; i++) {
        draw_letter(g, f, i, f->text[i]);
    }
}

/* Fills the text with spaces up to the field's length. Returns where typing begins. */
static int begin(const game_t *g, field_t *f)
{
    int length = f->text[0], missing = f->length - length;

    if (missing < 0) {
        missing = 0;
    }

    f->text[0] = (uint8_t)(length + missing);

    if (g->language != HEBREW) {
        memset(f->text + 1 + length, ' ', (size_t)missing);
        return length + 1;
    }

    memmove(f->text + 1 + missing, f->text + 1, (size_t)length);
    memset(f->text + 1, ' ', (size_t)missing);
    return missing;
}

/* Takes the spaces off again; a text of nothing else keeps one. */
static void finish(const game_t *g, field_t *f)
{
    uint8_t *text = f->text;

    if (g->language != HEBREW) {
        while (text[0] > 1 && text[text[0]] == ' ') {
            text[0]--;
        }

        return;
    }

    while (text[0] > 1 && text[1] == ' ') {
        text[0]--;
        memmove(text + 1, text + 2, text[0]);
    }
}

/* Backspace and Delete in Hebrew: what is to the left moves to the right. */
static int erase_hebrew(game_t *g, field_t *f, int at, uint8_t key)
{
    if (key == SC_BACKSPACE && at >= f->length) {
        return at;
    }

    if (key == SC_BACKSPACE) {
        at++;
    }

    memmove(f->text + 2, f->text + 1, (size_t)(at - 1));
    f->text[1] = ' ';
    clear_letters(g, f, 1, at);
    draw_all(g, f);
    return at;
}

static int erase_english(game_t *g, field_t *f, int at, uint8_t key)
{
    if (key == SC_BACKSPACE && at <= 1) {
        return at;
    }

    if (key == SC_BACKSPACE) {
        at--;
    }

    memmove(f->text + at, f->text + at + 1, (size_t)(f->length - at));
    f->text[f->length] = ' ';
    clear_letters(g, f, at, f->length);
    /* and the column behind the field, as in the original */
    render_fill(&g->renderer, f->x + f->length * LETTER_W, f->y, f->x + f->length * LETTER_W, f->y + LETTER_H - 1,
                FIELD_COLOR);
    draw_all(g, f);
    return at;
}

/* Does what a key asks for. Returns the new place of the cursor, which may be one beyond either end. */
static int type(game_t *g, field_t *f, int at, uint8_t key, int letter)
{
    bool hebrew = g->language == HEBREW;

    if (key == SC_LEFT) {
        return at - 1;
    }

    if (key == SC_RIGHT) {
        return at + 1;
    }

    if (letter >= ' ') {
        f->text[at] = (uint8_t)letter;
        clear_letters(g, f, at, at);
        draw_letter(g, f, at, letter);
        return hebrew ? at - 1 : at + 1;
    }

    if (key != SC_BACKSPACE && key != SC_DELETE) {
        return at;
    }

    return hebrew ? erase_hebrew(g, f, at, key) : erase_english(g, f, at, key);
}

void text_input(game_t *g, int x, int y, int length, uint8_t *text)
{
    field_t field;
    int right = x + length * LETTER_W, at, letter;

    field.x = x + 3;
    field.y = y + 3;
    field.length = length;
    field.text = text;
    render_fill(&g->renderer, x, y, right + 5, y + 13, FIELD_EDGE);
    render_fill(&g->renderer, x + 1, y + 1, right + 4, y + 12, FIELD_COLOR);
    at = begin(g, &field);
    draw_all(g, &field);

    do {
        if (at > length) {
            at = length;
        }

        if (at < 1) {
            at = 1;
        }

        do {
            draw_letter(g, &field, at, CURSOR);
            draw_letter(g, &field, at, text[at]);
            wait_choice(g);
        } while (!keys_waiting(&g->keys));

        clear_letters(g, &field, at, at);
        draw_letter(g, &field, at, text[at]);

        uint8_t key = keys_read(&g->keys);

        letter = g->language == HEBREW ? hebrew_keys[key - 1] : english_keys[key - 1];
        at = type(g, &field, at, key, letter);
    } while (letter != CHAR_ESC && letter != CHAR_ENTER);

    if (letter == CHAR_ESC) {
        text[0] = 0;
    } else {
        finish(g, &field);
    }
}
