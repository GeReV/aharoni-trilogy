/* folder_swap.h: replaces a folder as a whole. The new one is written beside it, as FOLDER.new, and the old one is kept
 * as FOLDER.old until the new one is in its place. The two work folders have a file in them that marks them as ours: a
 * player may well keep a copy of their own under either name, and that stays. */
#ifndef COMMON_FOLDER_SWAP_H
#define COMMON_FOLDER_SWAP_H

#include <stdbool.h>
#include <stddef.h>

enum {
    FOLDER_SWAP_MAX_PATH = 512
};

typedef struct folder_swap_rules {
    const char *marker; /* the name of the file that marks a work folder */
    const char *note; /* what it says, for a player who finds it */
    bool (*is_ours)(const char *folder); /* whether FOLDER.old has what belongs in FOLDER */
} folder_swap_rules_t;

typedef struct folder_swap {
    const folder_swap_rules_t *rules;
    char folder[FOLDER_SWAP_MAX_PATH], fresh[FOLDER_SWAP_MAX_PATH], old[FOLDER_SWAP_MAX_PATH];
} folder_swap_t;

/* All but the last return false after filling error. */

/* Names the three folders. A separator at the end of folder does not count. */
bool folder_swap_init(folder_swap_t *swap,
                      const folder_swap_rules_t *rules,
                      const char *folder,
                      char *error,
                      size_t error_size);

/* If an earlier run was interrupted while the folder was moved aside, moves it back. */
bool folder_swap_restore(const folder_swap_t *swap, char *error, size_t error_size);

/* Makes swap->fresh, with nothing but the marker in it. */
bool folder_swap_begin(const folder_swap_t *swap, char *error, size_t error_size);

/* Puts swap->fresh in the folder's place. If that fails, the folder is as it was and swap->fresh is gone. */
bool folder_swap_end(const folder_swap_t *swap, char *error, size_t error_size);

/* Instead of folder_swap_end: removes swap->fresh. */
void folder_swap_cancel(const folder_swap_t *swap);

#endif
