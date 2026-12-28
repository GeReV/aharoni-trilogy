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


def map_pixels(number, turn):
    """The rows of a whole island without what stands on it."""
    island, (tiles, table) = ref.island(number), ref.tiles()

    def shown(cell):
        _, first, length = table[cell]
        return first + turn // 2 % length if length else cell

    columns = [[tiles[shown(cell)] for cell in island.cells[x * island.h:(x + 1) * island.h]] for x in range(island.w)]
    return [b"".join(column[y // 16][y % 16] for column in columns) for y in range(island.h * 16)]


@pytest.mark.parametrize("turn", [0, 5])
@pytest.mark.parametrize("number", range(1, 11))
def test_drawn_maps_match(assets, number, turn):
    whole = map_pixels(number, turn)
    right, bottom = len(whole[0]) - 320, len(whole) - 192
    for x, y in [(0, 0), (right, 0), (0, bottom), (right, bottom), (right // 16 * 16 - 8, 21)]:
        assert dump("map", assets, number, x, y, turn) == [ref.cut(whole, x, y, 320, 192)], (x, y)


@pytest.mark.parametrize("turn", [1, 5])
@pytest.mark.parametrize("number", range(1, 11))
def test_drawn_objects_match(assets, number, turn):
    """On views that cover the whole island."""
    whole, colors = map_pixels(number, turn), (4, 3) if turn == 1 else (0, 2)
    right, bottom = len(whole[0]) - 320, len(whole) - 192
    seen = 0
    for x in sorted({*range(0, right, 300), right}):
        for y in sorted({*range(0, bottom, 180), bottom}):
            background = ref.cut(whole, x, y, 320, 192)
            expected = ref.view(background, number, x, y, colors)
            assert dump("view", assets, number, x, y, turn, *colors) == [expected], (x, y)
            seen += expected != background
    assert seen > 0


def test_help():
    result = run_tool("--help")
    assert (result.returncode, result.stderr) == (0, "") and result.stdout.startswith("usage: ")
    for args in ([], ["island", "nowhere"], ["nonsense"]):
        result = run_tool(*args)
        assert (result.returncode, result.stdout) == (2, "") and "usage: " in result.stderr
