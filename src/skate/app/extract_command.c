#include "skate/app/extract_command.h"

#include <stdio.h>

#include "host/host.h"
#include "skate/app/find_assets.h"
#include "skate/extract/extract.h"

enum {
    MAX_PATH_LENGTH = 512,
    MAX_TEXT = 1024
};

int extract_command(const char *data, const char *assets_directory, bool force)
{
    char found[MAX_PATH_LENGTH], assets[MAX_PATH_LENGTH], error[MAX_TEXT];

    if (data != NULL) {
        snprintf(found, sizeof found, "%s", data);
        assets_folder_for(found, assets, sizeof assets);
    } else if (!find_data(found, sizeof found, assets, sizeof assets)) {
        fprintf(stderr,
                "%s: There is no DATA1.RSC here, in orig/, beside the program or up to two folders above it. Name "
                "its folder: --extract DATA\n",
                host_program.command);
        return 1;
    }

    if (assets_directory != NULL) {
        snprintf(assets, sizeof assets, "%s", assets_directory);
    }

    if (!extract_assets(found, assets, force, error, sizeof error)) {
        fprintf(stderr, "%s: %s\n", host_program.command, error);
        return 1;
    }

    printf("%s: wrote %s\n", host_program.command, assets);
    return 0;
}
