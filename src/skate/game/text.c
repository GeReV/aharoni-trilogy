#include "skate/game/text.h"

#include <string.h>

enum {
    FIRST_GLYPH = 0x20,
    LAST_GLYPH = 0x9A
};

static void draw(game_t *g, int x, int y, const uint8_t *characters, size_t length)
{
    const font_t *font = &g->assets->fonts[g->font];

    for (size_t i = 1; i <= length; i++) {
        uint8_t c = characters[i - 1];
        int right = (int)i * font->width + x;
        if (c >= FIRST_GLYPH && c <= LAST_GLYPH && right <= SCREEN_W) {
            render_put(&g->renderer, &font->glyphs[c - FIRST_GLYPH], right - font->width, y);
        }
    }
}

void text_draw(game_t *g, int x, int y, const uint8_t *string)
{
    draw(g, x, y, string + 1, string[0]);
}

void text_draw_c(game_t *g, int x, int y, const char *text)
{
    draw(g, x, y, (const uint8_t *)text, strlen(text));
}

void text_set(uint8_t *string, size_t size, const char *text)
{
    size_t length = strlen(text);
    if (length > size - 1) {
        length = size - 1;
    }
    string[0] = (uint8_t)length;
    for (size_t i = 0; i < length; i++) {
        string[i + 1] = (uint8_t)text[i];
    }
}
