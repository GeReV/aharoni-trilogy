#include "skate/extract/extract.h"

#include "skate/extract/blocks.h"
#include "skate/extract/write.h"
#include "skate/render/sheets.h"

static bool is_our_art(const char *folder)
{
    return assets_owner(folder) == ART_OURS;
}

static bool extract(const char *data_folder, const char *fresh, char *error, size_t error_size)
{
    game_data_t data;

    if (!blocks_load(&data, data_folder, error, error_size)) {
        return false;
    }

    bool written = write_assets(&data, fresh, error, error_size);
    blocks_free(&data);
    return written;
}

static const char *const data_names[] = {"DATA1.RSC", "DATA2.RSC", "DATA3.RSC", NULL};

const art_source_t art_source = {
    MANIFEST_GAME,
    data_names,
    {EXTRACT_MARKER, "The Skateboard Kid's --extract made this folder while it worked; it may be deleted.", is_our_art},
    extract,
};

art_owner_t assets_owner(const char *folder)
{
    return art_folder_owner(&art_source, folder);
}

bool assets_restore(const char *folder, char *error, size_t error_size)
{
    return art_folder_restore(&art_source, folder, error, error_size);
}

bool extract_assets(const char *data_folder, const char *out_dir, bool force, char *error, size_t error_size)
{
    return art_folder_extract(&art_source, data_folder, out_dir, force, error, error_size);
}
