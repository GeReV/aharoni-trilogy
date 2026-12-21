#include "common/read_file.h"

#include <stdio.h>
#include <stdlib.h>

#define MAX_FILE_SIZE (64L * 1024 * 1024)

uint8_t *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = NULL;

    if (file == NULL) {
        return NULL;
    }

    long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;

    if (length >= 0 && length <= MAX_FILE_SIZE && fseek(file, 0, SEEK_SET) == 0) {
        data = malloc((size_t)length + 1);
    }

    if (data != NULL) {
        if (fread(data, 1, (size_t)length, file) == (size_t)length) {
            data[length] = 0;
            *size = (size_t)length;
        } else {
            free(data);
            data = NULL;
        }
    }

    fclose(file);
    return data;
}
