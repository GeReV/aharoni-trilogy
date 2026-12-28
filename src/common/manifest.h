/* manifest.h: reads the fields of an art folder's manifest, and of other JSON files in the folder. Players edit them, so
 * every problem is told with the file and the field it is in. */
#ifndef COMMON_MANIFEST_H
#define COMMON_MANIFEST_H

#include <stdbool.h>
#include <stddef.h>

#include "third_party/cjson/cJSON.h"

#define MANIFEST_NAME "manifest.jsn"

enum {
    MANIFEST_MAX_PATH = 512,
    MANIFEST_MAX_FIELD = 80 /* a field's full name, such as sprites[0].frames[0].w */
};

typedef struct manifest {
    const char *folder;
    const char *file; /* in the folder: MANIFEST_NAME, or another file of the same kind */
    char *error; /* where a problem is told */
    size_t error_size;
} manifest_t;

/* These two record a problem and return false, so callers can write "return manifest_fail(...)". */
bool manifest_fail(const manifest_t *manifest, const char *format, ...);
bool manifest_fail_field(const manifest_t *manifest, const char *field, const char *problem);

/* Everything below returns false or NULL after recording the problem. "parent" is the full name of the object that has the
 * field, "" for the whole file. */

/* The path of a file in the folder. */
bool manifest_path(const manifest_t *manifest, char path[MANIFEST_MAX_PATH], const char *file);

/* The whole file, for cJSON_Delete. "unreadable" is what to tell if there is none. */
cJSON *manifest_load(const manifest_t *manifest, const char *unreadable);

bool manifest_int(const manifest_t *manifest,
                  const cJSON *object,
                  const char *parent,
                  const char *name,
                  int min,
                  int max,
                  int *value);

const char *manifest_file_name(const manifest_t *manifest, const cJSON *object, const char *parent, const char *name);

/* The same for a value that is not a field of an object. "field" is its own full name. */
const char *manifest_file_name_in(const manifest_t *manifest, const cJSON *item, const char *field);

/* A list with min to max entries. */
const cJSON *
manifest_list(const manifest_t *manifest, const cJSON *object, const char *parent, const char *name, int min, int max);

#endif
