#include "host/sdl/picture_sdl.h"

#include "host/sdl/scaling.h"

enum {
    PICTURE_W = 320
};

static SDL_Renderer *renderer;
static SDL_Texture *texture; /* the picture at 1x */
static SDL_Texture *tall;    /* the picture with rows higher than shown, see draw_blended; NULL until needed */
static int lines;

bool picture_sdl_open(SDL_Renderer *to, int picture_h)
{
    renderer = to;
    lines = picture_h;
    texture = SDL_CreateTexture(to, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, PICTURE_W, picture_h);
    return texture != NULL;
}

void picture_sdl_close(void)
{
    if (tall != NULL) {
        SDL_DestroyTexture(tall);
        tall = NULL;
    }

    if (texture != NULL) {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }
}

void picture_sdl_set(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    void *target;
    int pitch;

    if (!SDL_LockTexture(texture, NULL, &target, &pitch)) {
        return;
    }

    for (int y = 0; y < lines; y++) {
        uint32_t *row = (uint32_t *)(void *)((uint8_t *)target + (size_t)y * (size_t)pitch);

        for (int x = 0; x < PICTURE_W; x++) {
            const uint8_t *color = rgb[pixels[y * PICTURE_W + x]];

            row[x] = 0xFF000000u | (uint32_t)color[0] << 16 | (uint32_t)color[1] << 8 | color[2];
        }
    }

    SDL_UnlockTexture(texture);
}

/* Makes the texture for the higher rows, unless there is one of this size. */
static bool have_tall(int w, int h)
{
    if (tall != NULL && tall->w == w && tall->h == h) {
        return true;
    }

    if (tall != NULL) {
        SDL_DestroyTexture(tall);
    }

    tall = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    return tall != NULL;
}

/* Rows that are not a whole number of pixels high are drawn higher first, at a whole factor, and that is then made
 * smaller. So two rows mix only in the pixels that both reach. */
static void draw_blended(const picture_fit_t *fit, const SDL_FRect *place)
{
    if (have_tall(fit->w, fit->row_factor * lines) && SDL_SetRenderTarget(renderer, tall)) {
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_SetTextureScaleMode(tall, SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(renderer, tall, NULL, place);
        return;
    }

    /* a renderer that cannot do that: rows of uneven heights */
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    SDL_RenderTexture(renderer, texture, NULL, place);
}

void picture_sdl_draw(void)
{
    int w, h;

    if (!SDL_GetCurrentRenderOutputSize(renderer, &w, &h)) {
        return;
    }

    picture_fit_t fit = scaling_fit(w, h, lines);
    SDL_FRect place = {(float)fit.x, (float)fit.y, (float)fit.w, (float)fit.h};

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    if (fit.factor > 0 && fit.h != fit.row_factor * lines) {
        draw_blended(&fit, &place);
        return;
    }

    SDL_SetTextureScaleMode(texture, fit.factor > 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_RenderTexture(renderer, texture, NULL, &place);
}
