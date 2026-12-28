#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "host/sdl/picture_sdl.h"
#include "host/sdl/scaling.h"
#include "host/sdl/scan_codes.h"
#include "host/sdl/sound_sdl.h"

enum {
    IMAGE_W = 320
};

static SDL_Window *window;
static SDL_Renderer *sdl_renderer;
static int image_h = 200;

/* Three times the image size, more on displays the user has scaled up, less where that does not fit. */
static float window_scale(void)
{
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    float scale = 3.0f * SDL_max(SDL_GetDisplayContentScale(display), 1.0f);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(display, &usable)) {
        float fit = 0.9f * SDL_min((float)usable.w / SHOWN_W, (float)usable.h / SHOWN_H);
        scale = SDL_max(SDL_min(scale, fit), 1.0f);
    }
    return scale;
}

static bool open_window(const char *title)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return false;
    }
    float scale = window_scale();
    window = SDL_CreateWindow(title, (int)(SHOWN_W * scale), (int)(SHOWN_H * scale),
                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (window == NULL) {
        return false;
    }
    sdl_renderer = SDL_CreateRenderer(window, NULL);
    return sdl_renderer != NULL && picture_sdl_open(sdl_renderer, image_h);
}

void host_set_picture_size(int width, int height)
{
    assert(width == IMAGE_W && (height == 200 || height == 240));
    (void)width;
    image_h = height;
}

bool host_init(const char *title, char *error, size_t error_size)
{
    if (!open_window(title)) {
        snprintf(error, error_size, "cannot open a window: %s", SDL_GetError());
        host_shutdown();
        return false;
    }
    return true;
}

void host_shutdown(void)
{
    sound_sdl_close();
    picture_sdl_close();
    if (sdl_renderer != NULL) {
        SDL_DestroyRenderer(sdl_renderer);
        sdl_renderer = NULL;
    }
    if (window != NULL) {
        SDL_DestroyWindow(window);
        window = NULL;
    }
    SDL_Quit();
}

unsigned host_set_frame_rate(unsigned fps)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    unsigned refresh = mode != NULL ? (unsigned)(mode->refresh_rate + 0.5f) : 0;

    if (fps <= refresh && SDL_SetRenderVSync(sdl_renderer, 1)) {
        return refresh;
    }
    SDL_SetRenderVSync(sdl_renderer, SDL_RENDERER_VSYNC_DISABLED);
    return 0;
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    picture_sdl_set(pixels, rgb);
    picture_sdl_draw();
    SDL_RenderPresent(sdl_renderer);
}

bool host_poll_event(host_event_t *event)
{
    SDL_Event sdl_event;
    while (SDL_PollEvent(&sdl_event)) {
        if (sdl_event.type == SDL_EVENT_QUIT) {
            event->type = HOST_EVENT_QUIT;
            event->scan_code = 0;
            return true;
        }
        if ((sdl_event.type != SDL_EVENT_KEY_DOWN && sdl_event.type != SDL_EVENT_KEY_UP) || sdl_event.key.repeat) {
            continue;
        }
        uint8_t scan_code = scan_code_from_sdl(sdl_event.key.scancode);
        if (scan_code != 0) {
            event->type = sdl_event.key.down ? HOST_EVENT_KEY_DOWN : HOST_EVENT_KEY_UP;
            event->scan_code = scan_code;
            return true;
        }
    }
    return false;
}

uint32_t host_time_ms(void)
{
    return (uint32_t)SDL_GetTicks();
}

void host_sleep_ms(unsigned ms)
{
    SDL_Delay(ms);
}

const char *host_program_directory(void)
{
    const char *directory = SDL_GetBasePath(); /* SDL keeps and owns it */
    return directory != NULL ? directory : "";
}

void host_show_loading(void)
{
}

void host_show_error(const char *message)
{
    const char *driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    fprintf(stderr, "%s: %s\n", host_program.command, message);
    if (driver == NULL || strcmp(driver, "dummy") != 0) { /* no box when running without a screen */
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, host_program.title, message, window);
    }
}
