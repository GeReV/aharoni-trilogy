/* The SDL host runs a sound driver in real time, on SDL's silent "dummy" device. It runs itself again as "test_driver_sdl
 * no-device". */
#include <SDL3/SDL.h>
#include <stdlib.h>

#include "host/host.h"
#include "tests/common/check.h"

const host_program_t host_program = {"test_driver_sdl", "test_driver_sdl"};

static int ticks; /* with the sound locked */

static unsigned rate(void *context)
{
    (void)context;
    return 96;
}

static void tick(void *context)
{
    (void)context;
    ticks++;
    host_write_chip(HOST_CHIP_OPL2, 0xA0, (uint16_t)ticks);
}

static const host_sound_driver_t driver = {rate, tick, NULL};

static int ticks_now(void)
{
    host_lock_sound();
    int now = ticks;
    host_unlock_sound();
    return now;
}

/* Is the driver's rate right for a second, give or take a sixth? */
static bool ticks_in_time(void)
{
    Uint64 begin = SDL_GetTicks();
    int before = ticks_now();

    SDL_Delay(1000);

    int passed = ticks_now() - before;
    int expected = (int)((SDL_GetTicks() - begin) * 96 / 1000);

    if (abs(passed - expected) <= 16) {
        return true;
    }

    fprintf(stderr, "%d ticks, not %d\n", passed, expected);
    return false;
}

/* The silent device falls behind on a busy machine, so one good second of three will do. A wrong rate has none. */
static void test_ticks_in_real_time(void)
{
    host_start_sound_driver(&driver);
    SDL_Delay(200); /* the device starts */
    CHECK(ticks_in_time() || ticks_in_time() || ticks_in_time());
}

static void test_lock(void)
{
    host_lock_sound();
    host_lock_sound();
    int before = ticks;
    SDL_Delay(100);
    CHECK(ticks == before);
    host_unlock_sound();
    SDL_Delay(100);
    CHECK(ticks == before);
    host_unlock_sound();
    SDL_Delay(200);
    CHECK(ticks_now() > before);
}

static void test_stop(void)
{
    host_stop_sound_driver();
    int before = ticks;
    SDL_Delay(100);
    CHECK(ticks == before);
    host_stop_sound_driver();
    host_lock_sound(); /* harmless without a driver */
    host_write_chip(HOST_CHIP_OPL2, 1, 0);
    host_unlock_sound();
    host_start_sound_driver(&driver);
    SDL_Delay(300);
    CHECK(ticks_now() > before);
    host_stop_sound_driver();
}

/* In a program of its own, whose messages the caller reads. */
static int without_device(void)
{
    SDL_setenv_unsafe("SDL_AUDIO_DRIVER", "no_such_driver", 1);

    for (int i = 0; i < 2; i++) {
        host_start_sound_driver(&driver);
        SDL_Delay(300);
        host_stop_sound_driver();
    }

    return ticks > 20 ? 0 : 5;
}

static void test_no_device(const char *program)
{
    char command[1000];
    char text[1000];

    snprintf(command, sizeof command, "\"%s\" no-device 2> driver_messages.txt", program);
    CHECK(system(command) == 0); /* NOLINT(cert-env33-c): the test runs itself */
    FILE *file = fopen("driver_messages.txt", "r");
    CHECK(file != NULL);

    if (file != NULL) {
        size_t size = fread(text, 1, sizeof text - 1, file);
        text[size] = '\0';
        (void)fclose(file);
        (void)remove("driver_messages.txt");
        static const char message[] = "test_driver_sdl: no sound: ";
        const char *first = strstr(text, message);
        CHECK(first != NULL && strstr(first + sizeof message - 1, message) == NULL);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "no-device") == 0) {
        return without_device();
    }

    SDL_setenv_unsafe("SDL_AUDIO_DRIVER", "dummy", 1);
    test_ticks_in_real_time();
    test_lock();
    test_stop();
    SDL_Quit();
    test_no_device(argv[0]);
    return check_result();
}
