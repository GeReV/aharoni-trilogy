"""What the C code loads and draws, against the decompilation's own decoder. Needs the player's files."""
import struct

import pytest

import data_reference as ref
from conftest import run_tool


def output(*args):
    result = run_tool(*args, text=False)
    assert result.returncode == 0, result.stderr.decode()
    return result.stdout


def dump(*args):
    """The images the tool prints, each as rows."""
    images, rest = [], output(*args)
    while rest:
        header, _, rest = rest.partition(b"\n")
        width, height = map(int, header.split())
        assert len(rest) >= width * height
        images.append([rest[y * width:(y + 1) * width] for y in range(height)])
        rest = rest[width * height:]
    return images


@pytest.mark.parametrize("name", ref.SHEETS)
def test_loaded_sprites_match(assets, name):
    assert dump("sprites", assets, list(ref.SHEETS).index(name)) == [rows for _, _, rows in ref.sprites(name)]


def test_loaded_tiles_match(assets):
    assert dump("tiles", assets) == ref.tiles()[0]


def test_loaded_font_matches(assets):
    assert dump("glyphs", assets) == ref.glyphs()


@pytest.mark.parametrize("number", range(1, 11))
def test_loaded_islands_match(assets, number):
    island = ref.island(number)
    sides = b"".join(struct.pack("<22h", s["grow_limit"], s["home_x"], s["home_y"], *s["count"]) for s in island.sides)
    assert output("island", assets, number) == island.cells + b"".join(o.raw for o in island.objects) + sides


@pytest.mark.parametrize("colors", [(0, 1), (4, 3), (2, 2)])
def test_recolored_images_match(assets, colors):
    found = dump("images", assets, *colors)
    expected = ref.map_images(*colors) + ref.extra_images(*colors)
    assert len(found) == len(expected) == 830 + 96
    assert [n for n, (ours, theirs) in enumerate(zip(found, expected)) if ours != theirs] == []


def test_help():
    result = run_tool("--help")
    assert (result.returncode, result.stderr) == (0, "") and result.stdout.startswith("usage: ")
    for args in ([], ["island", "nowhere"], ["nonsense"]):
        result = run_tool(*args)
        assert (result.returncode, result.stdout) == (2, "") and "usage: " in result.stderr
