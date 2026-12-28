/* test_manifest: a slip in a manifest is named with its file and its field. */
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "common/image.h"
#include "common/manifest.h"
#include "tests/common/check.h"

static char error[1024]; /* a path that is too long fits */
static manifest_t manifest = {".", MANIFEST_NAME, error, sizeof error};

static void check_error(const char *expected)
{
    if (strcmp(error, expected) != 0) {
        fprintf(stderr, "    error: \"%s\"\n    not:   \"%s\"\n", error, expected);
    }

    CHECK(strcmp(error, expected) == 0);
    error[0] = '\0';
}

static void numbers(void)
{
    cJSON *json = cJSON_Parse("{\"w\": 7, \"text\": \"7\", \"half\": 1.5, \"low\": -1, \"high\": 1e300}");
    int value = 0;

    CHECK(manifest_int(&manifest, json, "a[0]", "w", 7, 7, &value) && value == 7);
    CHECK(!manifest_int(&manifest, json, "a[0]", "h", 1, 9, &value));
    check_error("./manifest.jsn: a[0].h must be a whole number from 1 to 9");
    CHECK(!manifest_int(&manifest, json, "", "text", 1, 9, &value));
    check_error("./manifest.jsn: text must be a whole number from 1 to 9");
    CHECK(!manifest_int(&manifest, json, "", "half", 1, 9, &value));
    check_error("./manifest.jsn: half must be a whole number from 1 to 9");
    CHECK(!manifest_int(&manifest, json, "", "low", 0, 9, &value));
    check_error("./manifest.jsn: low must be a whole number from 0 to 9");
    CHECK(!manifest_int(&manifest, json, "", "high", INT_MIN, INT_MAX, &value));
    CHECK_STR_CONTAINS(error, "high must be");
    CHECK(value == 7);
    cJSON_Delete(json);
}

/* A game may have more files of this kind. */
static void another_file(void)
{
    manifest_t other = {".", "maps/one.jsn", NULL, 0};
    int value;

    other.error = error;
    other.error_size = sizeof error;
    CHECK(!manifest_int(&other, NULL, "", "h", 1, 9, &value));
    check_error("./maps/one.jsn: h must be a whole number from 1 to 9");
    CHECK(manifest_load(&other, "cannot read it") == NULL);
    check_error("./maps/one.jsn: cannot read it");
}

static void file_names(void)
{
    cJSON *json = cJSON_Parse("{\"file\": \"a.png\", \"empty\": \"\", \"number\": 3, \"list\": [\"b.txt\"]}");
    const cJSON *item = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(json, "list"), 0);
    const char *file = manifest_file_name(&manifest, json, "x", "file");

    CHECK(file != NULL && strcmp(file, "a.png") == 0);
    file = manifest_file_name_in(&manifest, item, "list[0]");
    CHECK(file != NULL && strcmp(file, "b.txt") == 0);
    CHECK(manifest_file_name(&manifest, json, "x", "empty") == NULL);
    check_error("./manifest.jsn: x.empty must be a file name in quotes");
    CHECK(manifest_file_name(&manifest, json, "", "number") == NULL);
    check_error("./manifest.jsn: number must be a file name in quotes");
    CHECK(manifest_file_name(&manifest, NULL, "x", "file") == NULL);
    check_error("./manifest.jsn: x.file must be a file name in quotes");
    cJSON_Delete(json);
}

static void lists(void)
{
    cJSON *json = cJSON_Parse("{\"two\": [1, 2], \"number\": 3}");

    CHECK(cJSON_GetArraySize(manifest_list(&manifest, json, "", "two", 2, 2)) == 2);
    CHECK(manifest_list(&manifest, json, "p", "two", 1, 1) == NULL);
    check_error("./manifest.jsn: p.two must have 1 entries, not 2");
    CHECK(manifest_list(&manifest, json, "p", "two", 3, 5) == NULL);
    check_error("./manifest.jsn: p.two must have 3 to 5 entries, not 2");
    CHECK(manifest_list(&manifest, json, "", "number", 0, 5) == NULL);
    check_error("./manifest.jsn: number is missing or not a list");
    CHECK(manifest_list(&manifest, json, "", "none", 0, 5) == NULL);
    check_error("./manifest.jsn: none is missing or not a list");
    cJSON_Delete(json);
}

static void write_manifest(const char *text)
{
    FILE *file = fopen("./manifest.jsn", "wb");

    CHECK(file != NULL);

    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static void whole_files(void)
{
    char path[MANIFEST_MAX_PATH], name[MANIFEST_MAX_PATH];

    write_manifest("{\"a\": 1}");
    cJSON *json = manifest_load(&manifest, "is what the test says");
    CHECK(cJSON_IsObject(json));
    cJSON_Delete(json);

    write_manifest("{\n\"a\": 1,\n\"b\" 2\n}");
    CHECK(manifest_load(&manifest, "") == NULL);
    check_error("./manifest.jsn: not valid JSON near line 3");

    CHECK(remove("./manifest.jsn") == 0);
    CHECK(manifest_load(&manifest, "is what the test says") == NULL);
    check_error("./manifest.jsn: is what the test says");

    CHECK(manifest_path(&manifest, path, "a/b.png") && strcmp(path, "./a/b.png") == 0);
    memset(name, 'x', sizeof name);
    name[MANIFEST_MAX_PATH - 2] = '\0';
    CHECK(!manifest_path(&manifest, path, name));
    CHECK_STR_CONTAINS(error, "the path is too long");
}

static void views(void)
{
    static uint8_t pixels[8 * 4];
    image_t sheet = {pixels, 8, 4};
    image_view_t view = {NULL, 0, 0, 0};

    CHECK(image_view_make(&sheet, 5, 2, 3, 2, &view));
    CHECK(view.pixels == &pixels[2 * 8 + 5] && view.stride == 8 && view.width == 3 && view.height == 2);
    CHECK(!image_view_make(&sheet, 6, 2, 3, 2, &view));
    CHECK(!image_view_make(&sheet, 5, 3, 3, 2, &view));
    CHECK(!image_view_make(&sheet, 1, 0, INT_MAX, 1, &view));
    CHECK(!image_view_make(&sheet, INT_MAX, 0, 1, 1, &view));
    CHECK(!image_view_make(&sheet, 0, INT_MAX, 1, INT_MAX, &view));
    CHECK(view.pixels == &pixels[2 * 8 + 5]);
}

int main(void)
{
    numbers();
    another_file();
    file_names();
    lists();
    whole_files();
    views();
    return check_result();
}
