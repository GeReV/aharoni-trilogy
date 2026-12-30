#include "common/notice.h"

#include <stddef.h>
#include <stdio.h>

enum {
    GLYPH_W = 5,
    GLYPH_H = 7,
    SCALE = 2,
    LETTER_W = (GLYPH_W + 1) * SCALE,
    SPACE_W = 3 * SCALE,
    TOP = 24,
    ROW_PIXELS = 320
};

/* The letters and digits of the texts so far. Each row is 5 bits, the left one highest. */
typedef struct glyph {
    char letter;
    uint8_t rows[GLYPH_H];
} glyph_t;

static const glyph_t glyphs[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}}, {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}}, {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}}, {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
};

void notice_set(notice_t *n, const char *text, uint32_t now)
{
    snprintf(n->text, sizeof n->text, "%s", text);
    n->start_ms = now;
}

bool notice_is_shown(const notice_t *n, uint32_t now)
{
    return n->text[0] != '\0' && now - n->start_ms < NOTICE_MS;
}

static void fill(uint8_t *pixels, int x, int y, int size, uint8_t color)
{
    for (int row = y; row < y + size; row++) {
        for (int col = x; col < x + size; col++) {
            if (col >= 0 && col < ROW_PIXELS) {
                pixels[row * ROW_PIXELS + col] = color;
            }
        }
    }
}

static void draw_glyph(uint8_t *pixels, const glyph_t *glyph, int x, uint8_t color, bool edge)
{
    for (int row = 0; row < GLYPH_H; row++) {
        for (int col = 0; col < GLYPH_W; col++) {
            if ((glyph->rows[row] >> (GLYPH_W - 1 - col) & 1) == 0) {
                continue;
            }
            int left = x + col * SCALE;
            int top = TOP + row * SCALE;
            if (edge) {
                fill(pixels, left - 1, top - 1, SCALE + 2, color);
            } else {
                fill(pixels, left, top, SCALE, color);
            }
        }
    }
}

static void draw_text(uint8_t *pixels, const char *text, int x, uint8_t color, bool edge)
{
    for (; *text != '\0'; text++) {
        if (*text == ' ') {
            x += SPACE_W;
            continue;
        }
        for (size_t i = 0; i < sizeof glyphs / sizeof glyphs[0]; i++) {
            if (glyphs[i].letter == *text) {
                draw_glyph(pixels, &glyphs[i], x, color, edge);
            }
        }
        x += LETTER_W;
    }
}

void notice_paint(const notice_t *n, uint8_t *pixels, int center_x, uint8_t color, uint8_t edge_color)
{
    int width = -SCALE; /* no gap after the last letter */

    for (const char *c = n->text; *c != '\0'; c++) {
        width += *c == ' ' ? SPACE_W : LETTER_W;
    }

    draw_text(pixels, n->text, center_x - width / 2, edge_color, true);
    draw_text(pixels, n->text, center_x - width / 2, color, false);
}
