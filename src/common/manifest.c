#include "common/manifest.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "common/read_file.h"

bool manifest_fail(const manifest_t *manifest, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(manifest->error, manifest->error_size, format, args);
    va_end(args);
    return false;
}

bool manifest_fail_field(const manifest_t *manifest, const char *field, const char *problem)
{
    return manifest_fail(manifest, "%s/%s: %s %s", manifest->folder, manifest->file, field, problem);
}

bool manifest_path(const manifest_t *manifest, char path[MANIFEST_MAX_PATH], const char *file)
{
    int length = snprintf(path, MANIFEST_MAX_PATH, "%s/%s", manifest->folder, file);

    if (length < 0 || length >= MANIFEST_MAX_PATH) {
        return manifest_fail(manifest, "%s: the path is too long", file);
    }

    return true;
}

cJSON *manifest_load(const manifest_t *manifest, const char *unreadable)
{
    char path[MANIFEST_MAX_PATH];
    size_t size;

    if (!manifest_path(manifest, path, manifest->file)) {
        return NULL;
    }

    char *text = (char *)read_file(path, &size);

    if (text == NULL) {
        manifest_fail(manifest, "%s: %s", path, unreadable);
        return NULL;
    }

    const char *end = text;
    cJSON *root = cJSON_ParseWithOpts(text, &end, 1);

    if (root == NULL) {
        int line = 1;

        for (const char *at = text; at < end; at++) {
            line += *at == '\n';
        }

        manifest_fail(manifest, "%s: not valid JSON near line %d", path, line);
    }

    free(text);
    return root;
}

static void name_field(char field[MANIFEST_MAX_FIELD], const char *parent, const char *name)
{
    snprintf(field, MANIFEST_MAX_FIELD, "%s%s%s", parent, parent[0] != '\0' ? "." : "", name);
}

bool manifest_int(const manifest_t *manifest,
                  const cJSON *object,
                  const char *parent,
                  const char *name,
                  int min,
                  int max,
                  int *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];

    if (cJSON_IsNumber(item) && item->valuedouble >= min && item->valuedouble <= max &&
        item->valuedouble == (double)(int)item->valuedouble) {
        *value = (int)item->valuedouble;
        return true;
    }

    name_field(field, parent, name);
    snprintf(problem, sizeof problem, "must be a whole number from %d to %d", min, max);
    return manifest_fail_field(manifest, field, problem);
}

const char *manifest_file_name_in(const manifest_t *manifest, const cJSON *item, const char *field)
{
    const char *file = cJSON_GetStringValue(item);

    if (file == NULL || file[0] == '\0') {
        manifest_fail_field(manifest, field, "must be a file name in quotes");
        return NULL;
    }

    return file;
}

const char *manifest_file_name(const manifest_t *manifest, const cJSON *object, const char *parent, const char *name)
{
    char field[MANIFEST_MAX_FIELD];

    name_field(field, parent, name);
    return manifest_file_name_in(manifest, cJSON_GetObjectItemCaseSensitive(object, name), field);
}

const cJSON *
manifest_list(const manifest_t *manifest, const cJSON *object, const char *parent, const char *name, int min, int max)
{
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(object, name);
    char field[MANIFEST_MAX_FIELD], problem[MANIFEST_MAX_FIELD];
    int count = cJSON_GetArraySize(list);

    if (cJSON_IsArray(list) && count >= min && count <= max) {
        return list;
    }

    name_field(field, parent, name);

    if (!cJSON_IsArray(list)) {
        snprintf(problem, sizeof problem, "is missing or not a list");
    } else if (min == max) {
        snprintf(problem, sizeof problem, "must have %d entries, not %d", max, count);
    } else {
        snprintf(problem, sizeof problem, "must have %d to %d entries, not %d", min, max, count);
    }

    manifest_fail_field(manifest, field, problem);
    return NULL;
}
