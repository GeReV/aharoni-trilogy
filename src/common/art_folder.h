/* art_folder.h: a game's art folder, "assets": where it is, whose it is, and how it is made from the game's own files. Every
 * game calls it so, and a player may put two games in one place. */
#ifndef COMMON_ART_FOLDER_H
#define COMMON_ART_FOLDER_H

#include <stdbool.h>
#include <stddef.h>

#include "common/folder_swap.h"

/* What a game says of its art. */
typedef struct art_source {
    const char *game; /* as its manifest has it */
    const char *const *data_names; /* its own files' names in upper case, then NULL. The first shows where they are */
    folder_swap_rules_t swap;
    bool (*extract)(const char *data, const char *fresh, char *error, size_t error_size); /* writes into fresh */
} art_source_t;

typedef enum art_owner {
    ART_NONE, /* no folder, or none with a manifest */
    ART_OURS,
    ART_OTHER,
    ART_UNREADABLE /* a manifest that is not JSON */
} art_owner_t;

art_owner_t art_folder_owner(const art_source_t *source, const char *folder);

/* The same for a game without an art_source_t. takes_unnamed: a manifest that names no game is this one's too, for a game
 * whose first releases did not write the name. */
art_owner_t art_manifest_owner(const char *folder, const char *game, bool takes_unnamed);

/* If an extraction into folder was interrupted while the folder was moved aside, moves it back. Does nothing otherwise. */
bool art_folder_restore(const art_source_t *source, const char *folder, char *error, size_t error_size);

/* Makes the art folder out from the files in the folder data. Our own art folder is replaced only with force, any other
 * folder with something in it never, nor one with the game's own files in it. On failure fills error and leaves no new
 * files behind. */
bool art_folder_extract(const art_source_t *source,
                        const char *data,
                        const char *out,
                        bool force,
                        char *error,
                        size_t error_size);

/* Where the art of a folder with the game's files goes: into it, or beside it if it is an orig/. */
void art_folder_for(const char *data, char *art, size_t size);

/* In the next three, program is the program's folder with a separator at its end, or "" if that is unknown. The folders
 * searched are the current one, the program's, and up to two above the program's, which is where the project's folder is
 * for build/ and build/Release/. */

/* Finds the first of data_names, in upper or lower case, in one of these folders or in its orig/. Fills data with the
 * folder that has it, and art with the folder that belongs to it. */
bool art_folder_find_data(const art_source_t *source,
                          const char *program,
                          char *data,
                          size_t data_size,
                          char *art,
                          size_t art_size);

/* The game's art folder; the art of another game is passed over. If there is none, extracts it from the files that
 * art_folder_find_data finds. If there is neither, or extracting fails, fills error, a text for the player, and returns
 * NULL. */
const char *art_folder_find(const art_source_t *source, const char *program, char *error, size_t error_size);

/* "--extract [DATA] [--force] [--assets DIR]". Extracts from the folder data, or when that is NULL from the one that
 * art_folder_find_data finds, into the folder art, or when that is NULL into the one that belongs to the data. Says what
 * it did on stdout, or what went wrong on stderr, after the name of the command: this is a command-line run, without a
 * message box. Returns the program's exit code: 0 done, 1 error. */
int art_folder_extract_command(const art_source_t *source,
                               const char *program,
                               const char *command,
                               const char *data,
                               const char *art,
                               bool force);

#endif
