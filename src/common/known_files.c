#include "common/known_files.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/read_file.h"
#include "common/sha256.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_NAME_LENGTH = 16
};

static bool make_path(char *path, const char *folder, const char *name, bool lower)
{
    char file[MAX_NAME_LENGTH];
    size_t length = strlen(name);

    for (size_t i = 0; i <= length; i++) {
        file[i] = (char)(lower ? tolower((unsigned char)name[i]) : name[i]);
    }

    int used = snprintf(path, MAX_PATH_LENGTH, "%s/%s", folder, file);
    return used > 0 && used < MAX_PATH_LENGTH;
}

static bool load_file(data_file_t *file, const known_file_t *known, const char *folder, char *error, size_t error_size)
{
    char path[MAX_PATH_LENGTH];
    uint8_t digest[32];
    char hex[65];

    for (int lower = 0; lower < 2 && file->bytes == NULL; lower++) {
        if (!make_path(path, folder, known->name, lower == 1)) {
            snprintf(error, error_size, "%s: the path is too long", folder);
            return false;
        }

        file->bytes = read_file(path, &file->size);
    }

    if (file->bytes == NULL) {
        snprintf(error, error_size, "cannot read %s in %s", known->name, folder);
        return false;
    }

    sha256(file->bytes, file->size, digest);
    sha256_hex(digest, hex);

    if (strcmp(hex, known->sha256) != 0) {
        snprintf(error, error_size, "%s is not the %s this game knows: sha256 %s, expected %s", path, known->name, hex,
                 known->sha256);
        return false;
    }

    return true;
}

bool known_files_load(data_file_t *files,
                      const known_file_t *known,
                      int count,
                      const char *folder,
                      char *error,
                      size_t error_size)
{
    memset(files, 0, (size_t)count * sizeof *files);

    for (int i = 0; i < count; i++) {
        if (!load_file(&files[i], &known[i], folder, error, error_size)) {
            known_files_free(files, count);
            return false;
        }
    }

    return true;
}

void known_files_free(data_file_t *files, int count)
{
    for (int i = 0; i < count; i++) {
        free(files[i].bytes);
        files[i].bytes = NULL;
    }
}

bool file_block_open(file_block_t *block,
                     const char *name,
                     const data_file_t *file,
                     size_t start,
                     size_t end,
                     char *error,
                     size_t error_size)
{
    block->file = name;
    block->bytes = file->bytes;
    block->at = start;
    block->end = end;
    block->error = error;
    block->error_size = error_size;

    if (end > file->size) {
        snprintf(error, error_size, "%s is too short: %lu bytes", name, (unsigned long)file->size);
        return false;
    }

    return true;
}

bool file_block_fail(const file_block_t *block, const char *problem)
{
    snprintf(block->error, block->error_size, "%s: %s at %05lX", block->file, problem, (unsigned long)block->at);
    return false;
}

const uint8_t *file_block_take(file_block_t *block, size_t size)
{
    if (size > block->end - block->at) {
        file_block_fail(block, "a block is longer than its place");
        return NULL;
    }

    const uint8_t *bytes = block->bytes + block->at;
    block->at += size;
    return bytes;
}

bool file_block_end(const file_block_t *block)
{
    return block->at == block->end || file_block_fail(block, "a block ends too early");
}
