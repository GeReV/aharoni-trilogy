/* Programs with their own sound driver are silent under DOS so far. */
#include "host/host.h"

void host_start_sound_driver(const host_sound_driver_t *driver)
{
    (void)driver;
}

void host_stop_sound_driver(void)
{
}

void host_lock_sound(void)
{
}

void host_unlock_sound(void)
{
}

void host_write_chip(host_chip_t chip, uint8_t reg, uint16_t value)
{
    (void)chip;
    (void)reg;
    (void)value;
}
