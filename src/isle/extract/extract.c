#include "isle/extract/extract.h"

#include "isle/extract/blocks.h"
#include "isle/extract/write.h"
#include "isle/render/sheets.h"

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

/* MUSIC.MBK does not count: our folders have one too, and it does not come alone. */
static const char *const data_names[] = {"IMAGES.RSC", "IMAGE2.RSC", "EARTH.RSC", "TERA.RSC", "GSMALL.FNT", NULL};

const art_source_t art_source = {
    MANIFEST_GAME,
    data_names,
    {EXTRACT_MARKER, "Dragon Isles' --extract made this folder while it worked; it may be deleted.", is_our_art},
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
