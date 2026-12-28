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
