/* read_file.h: a whole file at once. */
#ifndef COMMON_READ_FILE_H
#define COMMON_READ_FILE_H

#include <stddef.h>
#include <stdint.h>

/* The file's bytes, with a 0 after them so that text ends; free() them. NULL if it cannot be read, or is larger than
 * any file of a game. */
uint8_t *read_file(const char *path, size_t *size);

#endif
