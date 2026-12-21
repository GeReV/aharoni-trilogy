"""data_reference: the game's art, decoded by the decompilation's own scripts/rsc-dump and not by our C code."""
import csv
import os
import struct
import sys
import zlib
from functools import lru_cache
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DECOMP = Path(os.environ.get("SKATE_DECOMP") or ROOT / "../skate-decomp").resolve()
DATA = Path(os.environ.get("SKATE_DATA") or DECOMP / "orig").resolve()
SCRIPT = DECOMP / "scripts/rsc-dump"
FILES = ["DATA1.RSC", "DATA2.RSC", "DATA3.RSC", "SONG.MBK", "SPEAKER.MUS"]
GLYPHS = 123

# name: file, offset, number of sprites
SHEETS = {
    "common": (1, 0x00000, 125),
    "intro": (1, 0x1BE51, 13),
    "menu": (1, 0x27FB3, 6),
    "level0": (2, 0x02E76, 2),
    "level1": (2, 0x0ED15, 30),
    "level2": (2, 0x17597, 8),
    "level3": (2, 0x2DC88, 26),
    "level4": (3, 0x0DD9D, 42),
    "level5": (3, 0x24ABC, 25),
    "level6": (3, 0x36498, 17),
    "level7": (3, 0x3BE47, 12),
}
MAPS = {
    "level0": (2, 0x00000),
    "level1": (2, 0x03822),
    "level2": (2, 0x155DD),
    "level3": (2, 0x1BFAB),
    "level4": (3, 0x00000),
    "level5": (3, 0x1A0B5),
    "level6": (3, 0x2C4EA),
    "level7": (3, 0x3A7AE),
    "intro": (1, 0x1B488),
}
PANEL = (1, 0x17882)
FONTS = [(1, 0x291D7), (1, 0x2B09B)]


def missing():
    """What the tests with the game's own files lack, or None."""
    for path in (SCRIPT, DATA / "DATA1.RSC"):
        if not path.exists():
            return f"{path} not found (set SKATE_DECOMP and SKATE_DATA)"
    return None


@lru_cache
def rsc_dump():
    sys.dont_write_bytecode = True  # the decompilation is read-only for us
    loader = SourceFileLoader("rsc_dump", str(SCRIPT))
    module = module_from_spec(spec_from_loader("rsc_dump", loader))
    loader.exec_module(module)
    return module


@lru_cache
def blocks():
    with open(DECOMP / "docs/formats/SKATE.rsc-manifest.csv", newline="") as file:
        return rsc_dump().walk_all(list(csv.DictReader(file)), DATA)["blocks"]


def block(kind, number, offset):
    """The longest one there: some call sites load the beginning of a run."""
    found = [b for b in blocks() if (b["kind"], b["file"], b["start"]) == (kind, f"DATA{number}.RSC", offset)]
    return max(found, key=lambda b: b["end"])["info"]


def signed(byte):
    return byte - 256 if byte > 127 else byte


def rows(pixels, width, height):
    return [bytes(row) for row in rsc_dump().planar_to_rows(pixels, width, height)]


@lru_cache
def sprites(sheet):
    """[(dx, dy, rows)]"""
    number, offset, count = SHEETS[sheet]
    found = block("sprites", number, offset)["sprites"]
    assert len(found) == count
    return [(signed(s["ofsx"]), signed(s["ofsy"]), rows(s["pixels"], s["w"], s["h"])) for s in found]


def panel():
    (sprite,) = block("sprite", *PANEL)["sprites"]
    return rows(sprite["pixels"], sprite["w"], sprite["h"])


@lru_cache
def tile_map(name):
    """(tiles, attributes, width, height, cells); the cells go column by column."""
    info = block("tilemap", *MAPS[name])
    count = info["tiles"]
    tiles = [rows(info["tile_bytes"][256 * n:256 * n + 256], 16, 16) for n in range(count)]
    attributes = [list(info["attrs"][4 * n:4 * n + 4]) for n in range(count)]
    return tiles, attributes, info["w"], info["h"], info["cells"]


@lru_cache
def font(number):
    info = block("font", *FONTS[number])
    size = info["w"] * info["h"]
    return [rows(info["data"][size * n:size * (n + 1)], info["w"], info["h"]) for n in range(GLYPHS)]


@lru_cache
def read_indexed(path):
    """(rows, palette) of an 8-bit indexed PNG without filters."""
    data, pos, packed, palette = path.read_bytes(), 8, b"", b""
    width, height, depth, kind = struct.unpack(">IIBB", data[16:26])
    assert (depth, kind) == (8, 3), f"{path}: not 8-bit indexed"
    while pos < len(data):
        (size,), name = struct.unpack(">I", data[pos:pos + 4]), data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + size]
        if name == b"IDAT":
            packed += body
        if name == b"PLTE":
            palette = body
        pos += size + 12
    raw, stride = zlib.decompress(packed), width + 1
    lines = [raw[y * stride:(y + 1) * stride] for y in range(height)]
    assert {line[0] for line in lines} == {0}, f"{path}: uses filters"
    return [line[1:] for line in lines], [tuple(palette[i:i + 3]) for i in range(0, len(palette), 3)]


def cut(picture, x, y, width, height):
    return [row[x:x + width] for row in picture[y:y + height]]
