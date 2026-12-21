/* dump_tool: the C code's side of the tests in tests/skate/tools. See print_usage. Exit: 0 done, 1 error, 2 usage. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "skate/extract/extract.h"

static void print_usage(FILE *out)
{
    fputs("usage: skate_dump_tool extract DATA OUT [--force]\n"
          "  extract   turn the game's files in DATA into the assets folder OUT\n"
          "  --force   replace an assets folder, edits and all\n",
          out);
}

static int extract(const char *data, const char *out, bool force)
{
    char error[512];

    if (!extract_assets(data, out, force, error, sizeof error)) {
        fprintf(stderr, "skate_dump_tool: %s\n", error);
        return 1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return 0;
    }

    bool force = argc == 5 && strcmp(argv[4], "--force") == 0;

    if ((argc == 4 || force) && strcmp(argv[1], "extract") == 0) {
        return extract(argv[2], argv[3], force);
    }

    print_usage(stderr);
    return 2;
}
