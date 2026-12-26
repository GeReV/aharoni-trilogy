/* The SDL host's part for programs with their own sound driver. SDL's sound thread asks for samples, and the driver's
 * ticks run between them. */
#include <SDL3/SDL.h>
#include <stdio.h>

#include "host/chips.h"
#include "host/host.h"

enum {
    RATE = 48000,
    CHUNK_SAMPLES = 256
};

static SDL_AudioStream *stream;
/* Shared with SDL's sound thread: only touched with the stream locked. */
static chips_t *chips;
static host_sound_driver_t driver;

/* SDL calls this on its own thread, with the stream locked. */
static void SDLCALL render_more(void *context, SDL_AudioStream *to, int needed_bytes, int total_bytes)
{
    (void)context;
    (void)total_bytes;
    int left = (needed_bytes + (int)sizeof(int16_t) - 1) / (int)sizeof(int16_t);

    while (left > 0) {
        int16_t samples[CHUNK_SAMPLES];
        int count = left < CHUNK_SAMPLES ? left : CHUNK_SAMPLES;

        chips_render(chips, &driver, samples, count);
        SDL_PutAudioStreamData(to, samples, count * (int)sizeof samples[0]);
        left -= count;
    }
}

static void close_stream(void)
{
    if (stream != NULL) {
        SDL_DestroyAudioStream(stream); /* waits for render_more to end */
        stream = NULL;
    }

    SDL_QuitSubSystem(SDL_INIT_AUDIO); /* counted: harmless when it did not start */
}

static bool open_stream(void)
{
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 1, RATE};

    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512"); /* about 10 ms, for a short delay */

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        return false;
    }

    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render_more, NULL);

    if (stream == NULL || !SDL_ResumeAudioStreamDevice(stream)) {
        close_stream();
        return false;
    }

    return true;
}

void host_start_sound_driver(const host_sound_driver_t *new_driver)
{
    host_stop_sound_driver();
    chips = chips_new(RATE);

    if (chips == NULL) {
        fprintf(stderr, "%s: no sound: out of memory\n", host_program.command);
        return;
    }

    driver = *new_driver;

    if (open_stream()) {
        return;
    }

    fprintf(stderr, "%s: no sound: %s\n", host_program.command, SDL_GetError());

    /* SDL's silent device keeps the time, for whatever follows the music. */
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    (void)open_stream();
}

void host_stop_sound_driver(void)
{
    if (stream != NULL) {
        close_stream();
    }

    chips_free(chips);
    chips = NULL;
}

void host_lock_sound(void)
{
    if (stream != NULL) {
        SDL_LockAudioStream(stream);
    }
}

void host_unlock_sound(void)
{
    if (stream != NULL) {
        SDL_UnlockAudioStream(stream);
    }
}

bool host_has_chip(host_chip_t chip)
{
    (void)chip;
    return true;
}

void host_write_chip(host_chip_t chip, uint8_t reg, uint16_t value)
{
    if (chips != NULL) {
        chips_write(chips, chip, reg, value);
    }
}
