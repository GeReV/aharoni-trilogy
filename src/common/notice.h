/* notice.h: a short sign over the picture, for what a game has no words for. */
#ifndef COMMON_NOTICE_H
#define COMMON_NOTICE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    NOTICE_MS = 1500,
    NOTICE_TEXT_SIZE = 24
};

typedef struct notice {
    char text[NOTICE_TEXT_SIZE]; /* empty: none yet */
    uint32_t start_ms;
} notice_t;

/* Shows a text for NOTICE_MS instead of an older one. It may have the letters in notice.c, some digits and spaces. */
void notice_set(notice_t *n, const char *text, uint32_t now);
bool notice_is_shown(const notice_t *n, uint32_t now);

/* Draws the text into rows of 320 pixels, its middle at center_x, its letters from row 24 down. */
void notice_paint(const notice_t *n, uint8_t *pixels, int center_x, uint8_t color, uint8_t edge_color);

#endif
