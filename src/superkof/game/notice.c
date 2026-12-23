#include "superkof/game/notice.h"

#include <string.h>

#include "host/host.h"

enum {
    COLOR_EDGE = 0,
    COLOR_LETTER = 15
};

void notice_show(game_t *g, const char *text)
{
    notice_set(&g->notice, text, host_time_ms());
}

void notice_draw(const game_t *g, uint8_t *pixels)
{
    if (notice_is_shown(&g->notice, host_time_ms())) {
        notice_paint(&g->notice, pixels, PLAYFIELD_X + PLAYFIELD_W / 2, COLOR_LETTER, COLOR_EDGE);
    }
}

void notice_present(const game_t *g, const uint8_t *pixels)
{
    static uint8_t picture[SCREEN_W * SCREEN_H];

    if (!notice_is_shown(&g->notice, host_time_ms())) {
        host_present(pixels, g->assets->palette.rgb);
        return;
    }
    memcpy(picture, pixels, sizeof picture);
    notice_draw(g, picture);
    host_present(picture, g->assets->palette.rgb);
}
