#include "skate/app/find_assets.h"

#include "host/host.h"
#include "skate/extract/extract.h"

enum {
    MAX_MESSAGE = 2048
};

const char *find_assets(void)
{
    char message[MAX_MESSAGE];
    const char *folder = art_folder_find(&art_source, host_program_directory(), message, sizeof message);

    if (folder == NULL) {
        host_show_error(message);
    }

    return folder;
}
