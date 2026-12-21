/* write.h: the files of the assets folder. */
#ifndef SKATE_EXTRACT_WRITE_H
#define SKATE_EXTRACT_WRITE_H

#include <stdbool.h>
#include <stddef.h>

#include "skate/extract/blocks.h"

/* Writes every file into root, a folder that exists. */
bool write_assets(const game_data_t *data, const char *root, char *error, size_t error_size);

#endif
