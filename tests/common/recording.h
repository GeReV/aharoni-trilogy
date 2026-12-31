/* recording.h: what a sound tool does with the samples of one sound: a WAV file, or how loud it is. */
#ifndef TESTS_COMMON_RECORDING_H
#define TESTS_COMMON_RECORDING_H

#include <stdbool.h>
#include <stdint.h>

/* Writes FOLDER/NAME.wav, 16 bits, mono. False after a message. */
bool recording_write(const char *folder, const char *name, const int16_t *samples, int count, unsigned rate);

/* Prints "NAME PEAK RMS CLIPPED", in samples of at most 32767. */
void recording_print_levels(const char *name, const int16_t *samples, int count);

#endif
