#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "host/host.h"
#include "host/sdl/mouse_sdl.h"
#include "host/sdl/picture_sdl.h"
#include "host/sdl/scaling.h"
#include "host/sdl/scan_codes.h"
#include "host/sdl/sound_sdl.h"
#include "host/sdl/window_keys.h"

enum {
    IMAGE_W = 320,
    TITLE_BAR = 40,        /* at least its height, in the units of a window's size */
    TITLE_BAR_AT_100 = 32 /* its height under Windows, where it grows with the display's scaling */
};

static SDL_Window *window;
static SDL_Renderer *sdl_renderer;
static int image_h = 200;

static int asked_factor; /* --scale; 0: not given */
static bool starts_full_screen;

static window_keys_t window_keys;
static host_event_t waiting[2]; /* what the last key gave the game */
static int waiting_count, waiting_taken;

static bool has_picture;   /* one was shown */
static bool needs_drawing; /* the window lost it, or has another size */

bool host_take_option(int argc, char **argv, int *i)
{
    if (strcmp(argv[*i], "--fullscreen") == 0) {
        starts_full_screen = true;
        return true;
    }

    if (strcmp(argv[*i], "--scale") == 0 && *i + 1 < argc && scaling_parse(argv[*i + 1], &asked_factor)) {
        (*i)++;
        return true;
    }

    return false;
}

const char *host_option_help(void)
{
    return "  --scale N        a window N times the game's size, 1 to 20\n"
           "  --fullscreen     start on the full screen\n"
           "  F11 or Alt+Enter switches the full screen, F12 the size of the window.\n";
}

/* How many real pixels one unit of a window's size has: 2 on a Mac's display, 1 under Windows. */
static float display_density(SDL_DisplayID display)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(display);

    return mode != NULL && mode->pixel_density > 0.0f ? mode->pixel_density : 1.0f;
}

static int title_bar(SDL_DisplayID display)
{
    return SDL_max(TITLE_BAR, (int)SDL_ceilf(TITLE_BAR_AT_100 * SDL_GetDisplayContentScale(display)));
}

static int largest_factor(SDL_DisplayID display)
{
    float density = display_density(display);
    SDL_Rect usable;

    if (!SDL_GetDisplayUsableBounds(display, &usable)) {
        return 1;
    }

    return scaling_largest((int)((float)usable.w * density), (int)((float)(usable.h - title_bar(display)) * density));
}

/* In a window's units, for a picture factor times its size in real pixels. */
static void window_size(int factor, float density, int *w, int *h)
{
    *w = (int)SDL_ceilf((float)(SHOWN_W * factor) / density);
    *h = (int)SDL_ceilf((float)(SHOWN_H * factor) / density);
}

static bool is_full_screen(void)
{
    return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}

static void switch_full_screen(void)
{
    SDL_SetWindowFullscreen(window, !is_full_screen());
    needs_drawing = true;
}

/* The middle of the display, for a window of this size with its title bar, which is above the place it is given. */
static SDL_Point middle_place(SDL_DisplayID display, int w, int h)
{
    SDL_Point place = {SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED};
    SDL_Rect usable;

    if (SDL_GetDisplayUsableBounds(display, &usable)) {
        int bar = title_bar(display);

        place.x = usable.x + SDL_max(usable.w - w, 0) / 2;
        place.y = usable.y + bar + SDL_max(usable.h - bar - h, 0) / 2;
    }

    return place;
}

/* A window that does not fit where it is, with its title bar, goes to the middle. */
static void keep_on_display(SDL_DisplayID display, int w, int h)
{
    SDL_Rect usable;
    int x, y;

    if (!SDL_GetDisplayUsableBounds(display, &usable) || !SDL_GetWindowPosition(window, &x, &y)) {
        return;
    }

    if (x < usable.x || y < usable.y + title_bar(display) || x + w > usable.x + usable.w ||
        y + h > usable.y + usable.h) {
        SDL_Point place = middle_place(display, w, h);

        SDL_SetWindowPosition(window, place.x, place.y);
    }
}

static void take_next_size(void)
{
    SDL_DisplayID display = SDL_GetDisplayForWindow(window);
    int w, h;

    if (is_full_screen() || !SDL_GetWindowSizeInPixels(window, &w, &h)) {
        return;
    }

    int factor = scaling_next(scaling_fit(w, h, image_h).factor, largest_factor(display));

    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0) {
        SDL_RestoreWindow(window);
        SDL_SyncWindow(window);
    }

    window_size(factor, display_density(display), &w, &h);
    SDL_SetWindowSize(window, w, h);
    keep_on_display(display, w, h);
    needs_drawing = true;
}

/* With its place from the start: a window that starts on the full screen goes there later. */
static SDL_Window *create_window(const char *title, SDL_Point place, int w, int h, SDL_WindowFlags flags)
{
    SDL_PropertiesID properties = SDL_CreateProperties();

    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, place.x);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, place.y);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, (Sint64)flags);

    SDL_Window *created = SDL_CreateWindowWithProperties(properties);

    SDL_DestroyProperties(properties);
    return created;
}

static bool open_window(const char *title)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return false;
    }

    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    float density = display_density(display);
    int factor = scaling_start(asked_factor, SDL_GetDisplayContentScale(display) * density, largest_factor(display));
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    int w, h;

    if (starts_full_screen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    window_size(factor, density, &w, &h);
    window = create_window(title, middle_place(display, w, h), w, h, flags);

    if (window == NULL) {
        return false;
    }

    mouse_sdl_open(window, image_h);
    mouse_sdl_set_full_screen(starts_full_screen);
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
    mouse_sdl_close();
    has_picture = false;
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

static void show_picture(void)
{
    needs_drawing = false;
    picture_sdl_draw();
    SDL_RenderPresent(sdl_renderer);
}

void host_present(const uint8_t *pixels, const uint8_t rgb[256][3])
{
    picture_sdl_set(pixels, rgb);
    has_picture = true;
    show_picture();
}

/* What happens to the window, which is not the game's business. */
static void take_window_event(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        mouse_sdl_set_full_screen(true);
        break;
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        mouse_sdl_set_full_screen(false);
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        needs_drawing = true;
        break;
    default:
        break;
    }
}

static void take_key(const SDL_KeyboardEvent *key)
{
    waiting_taken = 0;

    switch (window_keys_take(&window_keys, key->scancode, key->down, (key->mod & SDL_KMOD_ALT) != 0, waiting,
                             &waiting_count)) {
    case WINDOW_FULL_SCREEN:
        switch_full_screen();
        break;
    case WINDOW_NEXT_SIZE:
        take_next_size();
        break;
    case WINDOW_NOTHING:
        break;
    }
}

bool host_poll_event(host_event_t *event)
{
    SDL_Event sdl_event;

    while (waiting_taken == waiting_count && SDL_PollEvent(&sdl_event)) {
        if (sdl_event.type == SDL_EVENT_QUIT) {
            event->type = HOST_EVENT_QUIT;
            event->scan_code = 0;
            return true;
        }

        if (mouse_sdl_take(&sdl_event, event)) {
            return true;
        }

        if (sdl_event.type != SDL_EVENT_KEY_DOWN && sdl_event.type != SDL_EVENT_KEY_UP) {
            take_window_event(&sdl_event);
        } else if (!sdl_event.key.repeat) {
            take_key(&sdl_event.key);
        }
    }

    if (waiting_taken < waiting_count) {
        *event = waiting[waiting_taken++];
        return true;
    }

    /* The game may stand still and show nothing new for long. */
    if (needs_drawing && has_picture) {
        show_picture();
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
