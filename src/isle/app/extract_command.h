/* extract_command.h: "--extract [DATA] [--force] [--assets DIR]", for isle and isle_view alike. */
#ifndef ISLE_APP_EXTRACT_COMMAND_H
#define ISLE_APP_EXTRACT_COMMAND_H

#include <stdbool.h>

/* Extracts the art from the folder data, or from the IMAGES.RSC that find_data finds when data is NULL, into
 * assets_directory, or when that is NULL into the folder that belongs to the data. force lets it replace an assets
 * folder, edits and all. Says what it did on stdout, or what went wrong on stderr only: this is a command-line run,
 * without a message box. Returns the program's exit code: 0 done, 1 error. */
int extract_command(const char *data, const char *assets_directory, bool force);

#endif
