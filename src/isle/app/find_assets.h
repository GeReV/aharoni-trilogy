/* find_assets.h: where the programs look for the extracted art, and for the game's files to extract it from. */
#ifndef ISLE_APP_FIND_ASSETS_H
#define ISLE_APP_FIND_ASSETS_H

#include <stdbool.h>
#include <stddef.h>

/* Looks for our assets folder in the current folder, beside the program, and up to two folders above the program, which
 * is where it is for build/ and build/Release/. The art of another game is passed over. If there is none, extracts it
 * from the files that find_data finds. If there is neither, or extracting fails, tells the user and returns NULL. */
const char *find_assets(void);

/* Looks in the same folders, in the same order, for IMAGES.RSC or images.rsc, there or in its orig/. Fills data with the
 * folder that has it, and assets with the folder that belongs to it. */
bool find_data(char *data, size_t data_size, char *assets, size_t assets_size);

/* Where the art of a folder with the game's files goes: into it, or beside it if it is an orig/. */
void assets_folder_for(const char *data_folder, char *assets, size_t size);

#endif
