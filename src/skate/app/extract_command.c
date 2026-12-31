#include "skate/app/extract_command.h"

#include "host/host.h"
#include "skate/extract/extract.h"

int extract_command(const char *data, const char *assets_directory, bool force)
{
    return art_folder_extract_command(&art_source, host_program_directory(), host_program.command, data,
                                      assets_directory, force);
}
