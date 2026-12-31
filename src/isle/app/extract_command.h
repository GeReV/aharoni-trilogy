/* extract_command.h: "--extract [DATA] [--force] [--assets DIR]", for isle and isle_view alike. */
#ifndef ISLE_APP_EXTRACT_COMMAND_H
#define ISLE_APP_EXTRACT_COMMAND_H

#include <stdbool.h>

/* As art_folder_extract_command. */
int extract_command(const char *data, const char *assets_directory, bool force);

#endif
