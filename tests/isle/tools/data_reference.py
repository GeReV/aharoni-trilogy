"""data_reference: the game's art, decoded by the decompilation's own scripts/rsc-dump and not by our C code."""
import contextlib
import io
import os
import struct
import sys
import zlib
from functools import lru_cache
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from itertools import zip_longest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DECOMP = Path(os.environ.get("ISLE_DECOMP") or ROOT / "../dragonisles-decomp").resolve()
DATA = Path(os.environ.get("ISLE_DATA") or DECOMP / "orig/released").resolve()
SCRIPT = DECOMP / "scripts/rsc-dump"
FILES = ["IMAGES.RSC", "IMAGE2.RSC", "EARTH.RSC", "TERA.RSC", "GSMALL.FNT", "MUSIC.MBK"]

# name: file, numbers of the pictures in it, whether the screen palette is theirs
SHEETS = {
    "map": ("IMAGES.RSC", range(118), False),
    "units": ("IMAGES.RSC", range(118, 296), False),
    "scenes": ("IMAGE2.RSC", [0, *range(3, 12)], True),
    "window": ("IMAGE2.RSC", [1, 2], False),
    "dragon": ("IMAGE2.RSC", range(12, 39), False),
    "newgame": ("IMAGE2.RSC", range(39, 45), False),
    "title": ("IMAGE2.RSC", range(45, 50), True),
    "bar": ("IMAGE2.RSC", range(50, 53), False),
}


def missing():
    """What the tests with the game's own files lack, or None. The script also wants the program and SETUP.DAT."""
    for path in (SCRIPT, *(DATA / name for name in ["ISLE.EXE", "SETUP.DAT", *FILES])):
        if not path.exists():
            return f"{path} not found (set ISLE_DECOMP and ISLE_DATA)"
    return None


@lru_cache
def rsc_dump():
    sys.dont_write_bytecode = True  # the decompilation is read-only for us
    loader = SourceFileLoader("isle_rsc_dump", str(SCRIPT))
    module = module_from_spec(spec_from_loader("isle_rsc_dump", loader))
    sys.modules["isle_rsc_dump"] = module  # its dataclasses look themselves up
    loader.exec_module(module)
    return module


@lru_cache
def exe():
    return rsc_dump().Exe((DATA / "ISLE.EXE").read_bytes())


@lru_cache
def files():
    with contextlib.redirect_stdout(io.StringIO()):
        return rsc_dump().check_all(exe(), DATA, DATA)


@lru_cache
def images(file):
    """The script's records, in the order of the file."""
    found = sorted((image for _, group in files().groups for image in group if image.file == file),
                   key=lambda image: image.offset)
    assert [image.index for image in found] == list(range(len(found)))
    return found


def rows(pixels, width, height):
    return rsc_dump().to_rows(pixels, width, height)


@lru_cache
def sprites(sheet):
    """[(dx, dy, rows)]"""
    file, numbers, _ = SHEETS[sheet]
    found = [images(file)[number] for number in numbers]
    return [(i.dx, i.dy, rows(i.pixels, i.w, i.h)) for i in found]


SETS = 4  # of the units: the player's, the computer's, highlighted ones, templates


def replaced(pixels, template, changes):
    """The pixels, changed where the template has a key. It can be of another size: see extra_images."""
    return bytes(changes.get(key, pixel) for key, pixel in zip_longest(template[:len(pixels)], pixels))


def shades(color):
    return dict(zip((0x4D, 0x22, 0x1C), exe().data_at(0x014A + 3 * color, 3)))


@lru_cache
def map_images(player, computer):
    """The rows of the original's pictures 0 to 829 with these flag colours, as ENGINE.PAS paints them. The script has the
    first 474, which must be the same."""
    plain = images("IMAGES.RSC")
    sets = [[image.pixels for image in plain[118:]] for _ in range(SETS)]
    variants = exe().data_at(0x09C6, 15)
    paint = lambda number, color: sets.__setitem__(
        number, [replaced(p, t, shades(color)) for p, t in zip(sets[number], sets[3])])
    paint(2, 5)
    for number in range(1, SETS):
        for i in range(169, 174):
            changes = dict(zip(variants[:3], variants[3 * number:]))
            sets[number][i] = replaced(sets[number][i], sets[number][i], changes)
    sets[1] = [replaced(p, p, {0xE9 + i: 0xFC + i for i in range(4)}) for p in sets[1]]
    paint(0, player)
    paint(1, computer)
    pixels = [image.pixels for image in plain[:118]] + sum(sets, [])
    sizes = plain[:118] + plain[118:] * SETS
    assert pixels[:474] == [i.pixels for i in rsc_dump().side_images(exe(), plain, (player, computer))]
    return [rows(p, i.w, i.h) for p, i in zip(pixels, sizes)]


@lru_cache
def extra_images(player, computer):
    """The same for the other table, 0 to 95, with what an island loads. A place without a picture is []."""
    plain = images("IMAGE2.RSC")
    dragon = [image.pixels for image in plain[13:39]]

    def paint(pixels, templates, skin, color):
        changes = {**dict(zip((0x4B, 0x20, 0x19, 0xB1, 0x86), skin)), **shades(color)}
        return [replaced(p, t, changes) for p, t in zip(pixels, templates)]

    ours, theirs = (21, 20, 19, 177, 134), (124, 88, 52, 177, 134)
    first = paint(dragon, dragon, ours, 0)  # at the start of the program
    loaded = plain[50:53]
    templates = dragon[:25] + [loaded[0].pixels]  # no longer the last one's own
    sets = [paint(first, templates, ours, player), paint(dragon, templates, theirs, computer)]
    pictures = [rows(i.pixels, i.w, i.h) for i in plain[:13]]
    for pixels in (*sets, dragon[:25]):
        pictures += [rows(p, i.w, i.h) for p, i in zip(pixels, plain[13:39])]
    return pictures + [rows(i.pixels, i.w, i.h) for i in loaded] + [[]] * 3


@lru_cache
def tiles():
    """(the rows of each tile, [(class, first, length)])"""
    found = files().tiles
    return [rows(pixels, 16, 16) for pixels in found.pixels], found.table


@lru_cache
def glyphs():
    found = files().font
    assert (found.w, found.h) == (8, 8)
    return [rows(pixels, 8, 8) for pixels in found.glyphs]


def objects_in_view(objects, x, y):
    """Those the original draws, in its order: the search and SortByY of eng_DrawAll. Its quicksort is not stable."""
    found = [o for o in objects if o.sbyte(5) > 4 and x - 32 <= o.word(0) <= x + 352 and y <= o.word(2) <= y + 224]

    def sort(low, high):
        pivot, i, j = found[low].word(2), low + 1, high
        while i <= j:
            while i <= j and found[i].word(2) <= pivot:
                i += 1
            while j >= i and found[j].word(2) > pivot:
                j -= 1
            if i < j:
                found[i], found[j] = found[j], found[i]
        found[j], found[low] = found[low], found[j]
        if j - 1 > low:
            sort(low, j - 1)
        if j + 1 < high:
            sort(j + 1, high)

    if len(found) > 1:
        sort(0, len(found) - 1)
    return found


@lru_cache
def side_images(player, computer):
    return rsc_dump().side_images(exe(), images("IMAGES.RSC"), (player, computer))


def view(background, number, x, y, colors):
    """What stands on an island, drawn by the script on the rows of a view. It draws the phase turn mod 4 = 1."""
    canvas = [bytearray(row) for row in background]
    for o in objects_in_view(island(number).objects, x, y):
        moved = rsc_dump().Obj(struct.pack("<hh", o.word(0) - x, o.word(2) - y) + o.raw[4:])
        rsc_dump().draw_object(exe(), canvas, side_images(*colors), moved)
    return [bytes(row) for row in canvas]


def island(number):
    """1 to 10. Its cells go column by column."""
    return files().islands[number - 1]


@lru_cache
def palette(screen=False, races=(0, 1)):
    return rsc_dump().game_palette(exe(), races, screen)


@lru_cache
def read_indexed(path):
    """(rows, palette) of an 8-bit indexed PNG without filters."""
    data, pos, packed, colors = path.read_bytes(), 8, b"", b""
    width, height, depth, kind = struct.unpack(">IIBB", data[16:26])
    assert (depth, kind) == (8, 3), f"{path}: not 8-bit indexed"
    while pos < len(data):
        (size,), name = struct.unpack(">I", data[pos:pos + 4]), data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + size]
        if name == b"IDAT":
            packed += body
        if name == b"PLTE":
            colors = body
        pos += size + 12
    raw, stride = zlib.decompress(packed), width + 1
    lines = [raw[y * stride:(y + 1) * stride] for y in range(height)]
    assert {line[0] for line in lines} == {0}, f"{path}: uses filters"
    return [line[1:] for line in lines], [tuple(colors[i:i + 3]) for i in range(0, len(colors), 3)]


def cut(picture, x, y, width, height):
    return [row[x:x + width] for row in picture[y:y + height]]
