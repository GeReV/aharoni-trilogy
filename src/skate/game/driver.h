/* driver.h: runs the sound driver (sound.h) on the host. */
#ifndef SKATE_GAME_DRIVER_H
#define SKATE_GAME_DRIVER_H

#include "skate/game/sound.h"

/* Starts the sound, whose ticks then come from the host until host_stop_sound_driver. */
void driver_start(sound_t *sound, const songs_t *songs, sound_mode_t mode);

#endif
