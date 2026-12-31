/* known_files.h: reads a game's own files. Only the known release is accepted, as its blocks are found by their places. */
#ifndef COMMON_KNOWN_FILES_H
#define COMMON_KNOWN_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct known_file {
    const char *name; /* in upper case, at most 15 characters; the file's may be in lower case */
    const char *sha256;
} known_file_t;

typedef struct data_file {
    uint8_t *bytes;
    size_t size;
} data_file_t;

/* Reads count files. If one is missing, or is not the known one, fills error and returns false; nothing is to be freed
 * then. */
bool known_files_load(data_file_t *files,
                      const known_file_t *known,
                      int count,
                      const char *folder,
                      char *error,
                      size_t error_size);

void known_files_free(data_file_t *files, int count);

/* A part of a file, read from its beginning to its end. */
typedef struct file_block {
    const char *file;
    const uint8_t *bytes;
    size_t at, end;
    char *error;
    size_t error_size;
} file_block_t;

/* These return false or NULL after filling error with the file and the problem. */

bool file_block_open(file_block_t *block,
                     const char *name,
                     const data_file_t *file,
                     size_t start,
                     size_t end,
                     char *error,
                     size_t error_size);

/* Tells the problem and the place, and returns false. */
bool file_block_fail(const file_block_t *block, const char *problem);

/* The next size bytes. */
const uint8_t *file_block_take(file_block_t *block, size_t size);

/* Whether all of it was taken. */
bool file_block_end(const file_block_t *block);

#endif
