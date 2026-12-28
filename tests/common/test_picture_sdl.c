/* What src/host/sdl/picture_sdl.c draws, read back from SDL's software renderer. No window. */
#include <SDL3/SDL.h>
#include <stdlib.h>

#include "host/sdl/picture_sdl.h"
#include "host/sdl/scaling.h"
#include "tests/common/check.h"

enum {
    PICTURE_W = 320,
    MAX_LINES = 240,
    ROUNDING = 2, /* of 255, that blending may be off */
    CLEAR = 10    /* two colours further apart than this: a blend of them is neither */
};

static uint8_t pixels[MAX_LINES * PICTURE_W];
static uint8_t rgb[256][3];

/* Neighbouring pixels never have the same colour. */
static void make_picture(void)
{
    for (int y = 0; y < MAX_LINES; y++) {
        for (int x = 0; x < PICTURE_W; x++) {
            pixels[y * PICTURE_W + x] = (uint8_t)(x * 7 + y * 13);
        }
    }

    for (int i = 0; i < 256; i++) {
        rgb[i][0] = (uint8_t)i;
        rgb[i][1] = (uint8_t)(255 - i);
        rgb[i][2] = (uint8_t)(i ^ 85);
    }
}

static const uint8_t *line_color(int x, int line)
{
    return rgb[pixels[line * PICTURE_W + x]];
}

static uint32_t screen_pixel(const SDL_Surface *screen, int x, int y)
{
    const uint8_t *row = (const uint8_t *)screen->pixels + (size_t)y * (size_t)screen->pitch;

    return ((const uint32_t *)(const void *)row)[x] & 0xFFFFFF;
}

static uint32_t packed(const uint8_t color[3])
{
    return (uint32_t)color[0] << 16 | (uint32_t)color[1] << 8 | color[2];
}

/* Draws the picture into a new screen of this size, which the caller destroys. It is not black at first. */
static SDL_Surface *draw(int w, int h, int lines)
{
    SDL_Surface *screen = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);

    if (screen == NULL || renderer == NULL) {
        fprintf(stderr, "no renderer: %s\n", SDL_GetError());
        exit(1);
    }

    SDL_FillSurfaceRect(screen, NULL, 0x123456);
    CHECK(picture_sdl_open(renderer, lines));
    picture_sdl_set(pixels, (const uint8_t(*)[3])rgb);
    picture_sdl_draw();
    picture_sdl_draw(); /* the same again */
    SDL_RenderPresent(renderer);
    picture_sdl_close();
    SDL_DestroyRenderer(renderer);
    return screen;
}

static bool is_inside(const picture_fit_t *fit, int x, int y)
{
    return x >= fit->x && x < fit->x + fit->w && y >= fit->y && y < fit->y + fit->h;
}

/* Every pixel is an equal block, with black around the picture. */
static void check_exact(int w, int h, int lines)
{
    SDL_Surface *screen = draw(w, h, lines);
    picture_fit_t fit = scaling_fit(w, h, lines);
    int wrong = 0;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint32_t expected = 0;

            if (is_inside(&fit, x, y)) {
                expected = packed(line_color((x - fit.x) / fit.factor, (y - fit.y) / fit.row_factor));
            }

            wrong += screen_pixel(screen, x, y) != expected;
        }
    }

    if (wrong != 0) {
        fprintf(stderr, "%dx%d, %d lines: %d pixels are wrong\n", w, h, lines, wrong);
    }

    CHECK(wrong == 0);
    SDL_DestroySurface(screen);
}

static bool is_between(int value, int a, int b)
{
    int low = a < b ? a : b, high = a < b ? b : a;

    return value >= low - ROUNDING && value <= high + ROUNDING;
}

/* Rows that are no whole number of pixels high: exact across, and each pixel shows its line, or a blend of it with the
 * neighbour that is nearer. The middle of a line is the line itself. */
static void check_blended_rows(int w, int h, int lines)
{
    SDL_Surface *screen = draw(w, h, lines);
    picture_fit_t fit = scaling_fit(w, h, lines);
    double row_h = (double)fit.h / lines;
    int uneven = 0, wrong = 0, wrong_middles = 0, unblended = 0;

    for (int y = 0; y < fit.h; y++) {
        double place = (y + 0.5) / row_h;
        int line = (int)place;
        int other = place - line < 0.5 ? line - 1 : line + 1;
        bool is_middle = y == (int)((line + 0.5) * row_h);
        double edge = (other < line ? line : other) * row_h - y; /* where in this pixel the two lines meet */
        bool is_shared = other >= 0 && other < lines && edge > 0.3 && edge < 0.7;

        other = other < 0 ? 0 : other > lines - 1 ? lines - 1 : other;

        for (int x = 0; x < fit.w; x++) {
            uint32_t seen = screen_pixel(screen, fit.x + x, fit.y + y);

            uneven += seen != screen_pixel(screen, fit.x + x / fit.factor * fit.factor, fit.y + y);

            for (int part = 0; part < 3; part++) {
                int value = (int)(seen >> (16 - 8 * part) & 0xFF);
                int own = line_color(x / fit.factor, line)[part];
                int next = line_color(x / fit.factor, other)[part];

                wrong += !is_between(value, own, next);
                wrong_middles += is_middle && !is_between(value, own, own);
                unblended += is_shared && abs(own - next) > CLEAR && is_between(value, own, own);
            }
        }
    }

    if (uneven + wrong + wrong_middles + unblended != 0) {
        fprintf(stderr, "%dx%d, %d lines: %d uneven, %d wrong, %d wrong in the middle, %d not blended\n", w, h, lines,
                uneven, wrong, wrong_middles, unblended);
    }

    CHECK(uneven == 0);
    CHECK(wrong == 0);
    CHECK(wrong_middles == 0);
    CHECK(unblended == 0);
    SDL_DestroySurface(screen);
}

/* Smaller than 1x: something is drawn. */
static void check_small_output(void)
{
    SDL_Surface *screen = draw(200, 150, 240);

    CHECK(screen_pixel(screen, 100, 75) != 0x123456);
    SDL_DestroySurface(screen);
}

int main(void)
{
    make_picture();
    check_exact(640, 480, 240);
    check_exact(960, 720, 240);
    check_exact(1366, 768, 240);
    check_exact(1600, 1200, 200);
    check_blended_rows(640, 480, 200);
    check_blended_rows(960, 720, 200);
    check_blended_rows(1000, 800, 200);
    check_small_output();
    return check_result();
}
