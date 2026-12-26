/* Under DOS the timer interrupt runs what is here, and sound.c, on a stack of its own: pass no pointers to locals. */
#include "skate/game/driver.h"

#include "host/host.h"

static void write_to_host(void *context, uint32_t tick, chip_write_t write)
{
    static const host_chip_t chips[] = {HOST_CHIP_OPL2, HOST_CHIP_SPEAKER_DIVISOR, HOST_CHIP_SPEAKER_GATE};

    (void)context;
    (void)tick;
    host_write_chip(chips[write.chip], write.reg, write.value);
}

static unsigned driver_rate(void *context)
{
    return sound_ticks_per_second(context);
}

static void driver_tick(void *context)
{
    sound_tick(context);
}

void driver_start(sound_t *sound, const songs_t *songs, sound_mode_t mode)
{
    static host_sound_driver_t driver = {driver_rate, driver_tick, NULL};

    driver.context = sound;
    sound_init(sound, songs, mode, write_to_host, NULL);
    host_start_sound_driver(&driver);
}
