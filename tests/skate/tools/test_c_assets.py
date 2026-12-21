"""What the C code loads and draws, against the decompilation's own decoder. Needs the player's files."""
import pytest

import data_reference as ref
from conftest import run_tool


def dump(*args):
    """The images the tool prints, each as rows."""
    result = run_tool(*args, text=False)
    assert result.returncode == 0, result.stderr.decode()
    images, rest = [], result.stdout
    while rest:
        header, _, rest = rest.partition(b"\n")
        width, height = map(int, header.split())
        assert len(rest) >= width * height
        images.append([rest[y * width:(y + 1) * width] for y in range(height)])
        rest = rest[width * height:]
    return images


@pytest.mark.parametrize("name", ref.SHEETS)
def test_loaded_sprites_match(assets, name):
    assert dump("sprite", assets, list(ref.SHEETS).index(name), "all") == [rows for _, _, rows in ref.sprites(name)]


@pytest.mark.parametrize("name", ref.MAPS)
def test_loaded_tiles_match(assets, name):
    assert dump("tile", assets, list(ref.MAPS).index(name), "all") == ref.tile_map(name)[0]


def test_loaded_fonts_match(assets):
    assert dump("glyph", assets, 0, "all") == ref.font(0)
    assert dump("glyph", assets, 1, "all") == ref.font(1)
    recolored = [[bytes((v + 4) % 256 if v else 0 for v in row) for row in glyph] for glyph in ref.font(1)]
    assert dump("glyph", assets, 2, "all") == recolored


def test_one_image_can_be_asked_for(assets):
    assert dump("sprite", assets, 0, 124) == [ref.sprites("common")[124][2]]


def test_level_0_borrows_the_sprites_the_original_loads(data):
    """The places in eng_LoadLevelGraphics, 1c62:106e, against the numbers in sprite_table.c."""
    level4 = ref.block("sprites", *ref.SHEETS["level4"][:2])["sprites"]
    level5 = ref.block("sprites", *ref.SHEETS["level5"][:2])["sprites"]
    assert (level4[4]["offset"], level5[20]["offset"]) == (0xE979, 0x29F14)
