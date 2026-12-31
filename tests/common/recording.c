#include "tests/common/recording.h"

#include <stdio.h>
#include <stdlib.h>

enum {
    HEADER_SIZE = 44
};

static void put(FILE *file, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        putc((int)(value >> (8 * i) & 0xFF), file);
    }
}

bool recording_write(const char *folder, const char *name, const int16_t *samples, int count, unsigned rate)
{
    char path[1024];

    snprintf(path, sizeof path, "%s/%s.wav", folder, name);

    FILE *file = fopen(path, "wb");

    if (file == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        return false;
    }

    fputs("RIFF", file);
    put(file, (uint32_t)(HEADER_SIZE - 8 + count * 2), 4);
    fputs("WAVEfmt ", file);
    put(file, 16, 4);
    put(file, 1, 2); /* plain samples */
    put(file, 1, 2); /* mono */
    put(file, rate, 4);
    put(file, rate * 2, 4);
    put(file, 2, 2);
    put(file, 16, 2);
    fputs("data", file);
    put(file, (uint32_t)(count * 2), 4);

    for (int i = 0; i < count; i++) {
        put(file, (uint16_t)samples[i], 2);
    }

    bool written = ferror(file) == 0;

    return fclose(file) == 0 && written;
}

static uint32_t square_root(uint64_t value)
{
    uint64_t root = 0;

    for (uint64_t bit = (uint64_t)1 << 31; bit != 0; bit >>= 1) {
        if ((root + bit) * (root + bit) <= value) {
            root += bit;
        }
    }

    return (uint32_t)root;
}

void recording_print_levels(const char *name, const int16_t *samples, int count)
{
    int peak = 0;
    int clipped = 0;
    uint64_t sum = 0;

    for (int i = 0; i < count; i++) {
        int value = abs(samples[i]);

        peak = value > peak ? value : peak;
        clipped += value == 32767;
        sum += (uint64_t)value * (uint64_t)value;
    }

    printf("%s %d %u %d\n", name, peak, (unsigned)square_root(sum / (uint64_t)count), clipped);
}
