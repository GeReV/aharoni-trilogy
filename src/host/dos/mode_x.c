#include "host/dos/mode_x.h"

#include <conio.h>
#include <string.h>

enum {
    MISC_OUTPUT = 0x3C2, /* ports */
    SEQUENCER = 0x3C4,
    CRTC = 0x3D4,

    SELECT_PLANES = 0x02, /* of the sequencer; the planes' bits in the high byte */
    ALL_PLANES = 0x0F02,
    START_HIGH = 0x0C, /* of the CRTC: where the picture begins */
    PROTECT = 0x11,    /* its bit 7 protects the timing */

    PLANES = 4,
    PAGES = 2,
    ROW_BYTES = MODE_X_W / PLANES,
    PAGE_BYTES = ROW_BYTES * MODE_X_H /* 4B00h: its low byte is 0, so turning pages takes a single write */
};

static uint8_t *const video = (uint8_t *)0xA0000;

static uint8_t held[PAGES][MODE_X_H][MODE_X_W]; /* what is on the pages: video memory is slow */
static int shown_page;

/* As vga_SetModeX, 1ab3:0000 in the original whose picture this is */
void mode_x_set(void)
{
    static const uint16_t timing[] = {0x0D06, 0x3E07, 0x4109, 0xEA10, 0xAC11, 0xDF12, 0x0014, 0xE715, 0x0616, 0xE317};

    outpw(SEQUENCER, 0x0604); /* four planes, each written by itself */
    outpw(SEQUENCER, 0x0100); /* stop while the clock changes */
    outp(MISC_OUTPUT, 0xE3);  /* 480 lines, 60 pictures a second */
    outpw(SEQUENCER, 0x0300);
    outp(CRTC, PROTECT);
    outp(CRTC + 1, inp(CRTC + 1) & 0x7F);
    for (size_t i = 0; i < sizeof timing / sizeof timing[0]; i++) {
        outpw(CRTC, timing[i]);
    }

    outpw(SEQUENCER, ALL_PLANES);
    memset(video, 0, (size_t)PAGES * PAGE_BYTES);
    memset(held, 0, sizeof held);
    shown_page = 0;
}

/* Every fourth pixel, gathered into whole words: a word costs a VGA card about as much as a byte. */
static void copy_plane_of_row(uint8_t *to, const uint8_t *row)
{
    uint32_t *words = (uint32_t *)to;

    for (int x = 0; x < MODE_X_W; x += 4 * PLANES) {
        *words++ = row[x] | (uint32_t)row[x + 4] << 8 | (uint32_t)row[x + 8] << 16 | (uint32_t)row[x + 12] << 24;
    }
}

void mode_x_draw(const uint8_t *pixels)
{
    static bool differs[MODE_X_H];
    int page = 1 - shown_page;
    uint8_t *to = video + page * PAGE_BYTES;

    for (int y = 0; y < MODE_X_H; y++) {
        const uint8_t *row = pixels + y * MODE_X_W;
        differs[y] = memcmp(held[page][y], row, MODE_X_W) != 0;
        if (differs[y]) {
            memcpy(held[page][y], row, MODE_X_W);
        }
    }

    for (int plane = 0; plane < PLANES; plane++) {
        outpw(SEQUENCER, SELECT_PLANES | (0x100 << plane));
        for (int y = 0; y < MODE_X_H; y++) {
            if (differs[y]) {
                copy_plane_of_row(to + y * ROW_BYTES, held[page][y] + plane);
            }
        }
    }
}

bool mode_x_shows(const uint8_t *pixels)
{
    return memcmp(held[shown_page], pixels, sizeof held[0]) == 0;
}

/* As vga_SetDisplayStart, 1ab3:004f */
void mode_x_turn(void)
{
    shown_page = 1 - shown_page;
    outpw(CRTC, START_HIGH | ((shown_page * PAGE_BYTES) & 0xFF00));
}
