#include "skate/game/text.h"

#include <string.h>

void text_draw(game_t *g, int x, int y, const uint8_t *string)
{
    render_characters(&g->renderer, &g->assets->fonts[g->font], x, y, string + 1, string[0]);
}

void text_draw_c(game_t *g, int x, int y, const char *text)
{
    render_characters(&g->renderer, &g->assets->fonts[g->font], x, y, (const uint8_t *)text, strlen(text));
}

void text_record(const game_t *g, picture_t *p, int x, int y, const uint8_t *string)
{
    picture_add_text(p, &g->assets->fonts[g->font], x, y, string + 1, string[0]);
}

void text_record_c(const game_t *g, picture_t *p, int x, int y, const char *text)
{
    picture_add_text(p, &g->assets->fonts[g->font], x, y, (const uint8_t *)text, strlen(text));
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
