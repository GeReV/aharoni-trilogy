"""make_fixture: write a tiny valid assets folder, and broken variants of it, for the C tests in tests/isle/c.

usage: make_fixture.py OUTDIR     (OUTDIR is recreated)
"""
import json
import shutil
import struct
import sys
import zlib
from functools import lru_cache
from pathlib import Path

SPRITE_COUNTS = [118, 178, 10, 2, 27, 6, 5, 3]
SCREEN_SHEETS = [2, 6]
TILES = 219
SIZES = [(50, 50), (69, 45), (62, 57), (78, 57), (76, 67), (78, 57), (74, 45), (76, 67), (76, 67), (37, 27)]


def palette(screen=False):
    """The original's, from its parts of 0 to 63."""
    cube = [0, 15, 27, 39, 51, 63]
    colors = [(0, 0, 0), (0, 0, 42), (63, 0, 0), (40, 0, 0), (50, 0, 0), (16, 16, 63), (8, 8, 55), (0, 0, 50),
              (0, 0, 45), (0, 45, 0), (0, 40, 0), (0, 35, 0), (63, 32, 32), (63, 21, 63), (63, 63, 21), (63, 63, 63)]
    colors += [(cube[c % 6], cube[c // 6 % 6], cube[c // 36]) for c in range(216)]
    colors[0xE3:0xE7] = [(24, 24, 24), (33, 33, 33), (40, 40, 40), (48, 48, 48)]
    colors += [(63, 53, 43), (63, 43, 33), (56, 36, 26), (49, 29, 19), (42, 22, 12), (50, 40, 0), (45, 36, 0),
               (40, 32, 0), (35, 28, 0), (0, 0, 63), (0, 0, 53), (0, 0, 43), (0, 0, 33), (0, 33, 63), (5, 30, 10),
               (2, 25, 5), (0, 20, 0), (35, 17, 0), (30, 15, 0), (25, 12, 0), (43, 23, 13), (36, 16, 6), (29, 9, 0),
               (22, 2, 0)]
    if screen:
        colors[14] = (0, 0, 0)
        colors[16:0xB4] = [
            *((0, (95 - i) * 63 // 95, 63) for i in range(64)), *((0, 0, i * 2 // 3 + 21) for i in range(64)),
            *((63 - 4 * i, 63 - 6 * i, 0) for i in range(5)), *((63 - 6 * i, 63 - 6 * i, 63) for i in range(6)),
            *((63 - 6 * i, 0, 0) for i in range(5)), (0, 63, 0), (0, 55, 0), (0, 47, 0), (63, 32, 16), (55, 24, 8),
            (47, 16, 0), (63, 48, 48), (55, 40, 40), (47, 32, 32), (63, 0, 63), (56, 0, 56), (49, 0, 49), (42, 0, 42),
            (63, 45, 10), (53, 35, 0), (43, 25, 0), (0, 0, 0), (8, 8, 8), (16, 16, 16), (24, 24, 24)]
    assert len(colors) == 256
    return b"".join(bytes(part * 255 // 63 for part in color) for color in colors)


def png(width, height, pixel, kind=3, screen=False):
    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    raw = b"".join(b"\0" + bytes(pixel(x, y) for x in range(width) for _ in range(3 if kind == 2 else 1))
                   for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, kind, 0, 0, 0))
            + (chunk(b"PLTE", palette(screen)) if kind == 3 else b"") + chunk(b"IDAT", zlib.compress(raw))
            + chunk(b"IEND", b""))


def every_color(screen=False):
    """Colour n is at (n % 16, n // 16)."""
    return png(16, 16, lambda x, y: x + 16 * y, screen=screen)


def cells(width, height, end="\n"):
    return "".join(" ".join(f"{(x + y) % TILES:02x}" for x in range(width)) + end for y in range(height)).encode()


def thing(x, y, owner, kind, **fields):
    return {"x": x, "y": y, "owner": owner, "kind": kind, "order": 0, "step": [0, 0], "dest": [x, y], "mode": 7,
            "image": 118, "frame": 0, "building": 0, "facing": 0, "full_hp": 40, "hp": 40, "extra": "00" * 16,
            "strength": 0, **fields}


def start():
    objects = [
        thing(100, 50, 0, 22, order=8, step=[-1, 2], dest=[300, -5], mode=9, image=175, frame=2, facing=-1, full_hp=41,
              hp=39, extra="0102030405060708090a0b0c0d0e0f10", strength=-2),
        thing(200, 90, 1, 18, image=296),
        thing(300, 90, 1, 27, image=827, frame=2, building=1, extra="1b" + "00" * 14 + "ff"),
        thing(0, 0, 1, 4, image=900, frame=30),
        thing(120, 60, 0, 20, image=470, frame=3),
        thing(40, 80, 5, 3, image=287, building=1),
    ]
    sides = [{"grow_limit": 640, "home": [30, 40], "count": [0] * 19}, {"grow_limit": 641, "home": [50, 60], "count": [0] * 19}]
    sides[0]["count"][2] = sides[0]["count"][4] = 1
    sides[1]["count"][0] = sides[1]["count"][9] = 1
    return {"objects": objects, "sides": sides}


@lru_cache
def pictures():
    """The same for every folder."""
    return {
        "sprites/all.png": every_color(),
        "sprites/scenes.png": every_color(screen=True),
        "tiles.png": png(256, 224, lambda x, y: (x // 16 + y // 16 * 16 + (30 if (x % 16, y % 16) == (1, 0) else 0)) % 256),
        "font.png": png(128, 64, lambda x, y: x // 8 + y // 8 * 16),
    }


def valid():
    """(manifest, files); the islands' starts are still objects."""
    whole = {"x": 0, "y": 0, "w": 16, "h": 16, "dx": 0, "dy": 0, "box_dx": 0, "box_dy": 0,
             "box_w": 16, "box_h": 16}
    sheets = [{"file": "sprites/scenes.png" if s in SCREEN_SHEETS else "sprites/all.png",
               "sprites": [dict(whole) for _ in range(n)]} for s, n in enumerate(SPRITE_COUNTS)]
    sheets[0]["sprites"][3] = {"x": 9, "y": 1, "w": 7, "h": 5, "dx": -128, "dy": 127, "box_dx": -3, "box_dy": 4,
                               "box_w": 40, "box_h": 30}
    # Edited art: a unit without any key colour, and one that is larger than the original's.
    sheets[1]["sprites"][20].update(y=8, h=1)
    sheets[1]["sprites"][21].update(box_w=8, box_h=4)
    table = [[[0, 1, 3, 4][n % 4], 0, 0] for n in range(TILES)]
    table[5] = [4, 216, 3]
    manifest = {
        "version": 1,
        "game": "isle",
        "sheets": sheets,
        "tiles": {"file": "tiles.png", "table": table},
        "font": {"file": "font.png", "w": 8, "h": 8},
        "islands": [{"map": f"islands/island{n}.txt", "start": f"islands/island{n}.jsn", "width": w, "height": h}
                    for n, (w, h) in enumerate(SIZES, 1)],
    }
    files = dict(pictures())
    for number, (width, height) in enumerate(SIZES, 1):
        files[f"islands/island{number}.txt"] = cells(width, height, "\r\n" if number == 2 else "\n")
        files[f"islands/island{number}.jsn"] = start()
    return manifest, files


def variants():
    """Each changes the manifest or the files."""
    text, begin = "islands/island3.txt", "islands/island3.jsn"

    def sprite(m):
        return m["sheets"][0]["sprites"][3]

    def table(m, entry):
        m["tiles"]["table"][5] = entry

    def lines(change):
        def apply(m, f):
            rows = f[text].decode().splitlines()
            change(rows)
            f[text] = ("\n".join(rows) + "\n").encode()
        return apply

    def thing(**fields):
        return lambda m, f: f[begin]["objects"][4].update(fields)

    return {
        "valid": lambda m, f: None,
        "no_game": lambda m, f: m.pop("game"),
        "version": lambda m, f: m.update(version=2),
        "few": lambda m, f: m["sheets"][1]["sprites"].pop(),
        "outside": lambda m, f: sprite(m).update(x=10),
        "w_zero": lambda m, f: sprite(m).update(w=0),
        "h_241": lambda m, f: sprite(m).update(h=241),
        "no_box": lambda m, f: sprite(m).pop("box_w"),
        "tiles218": lambda m, f: m["tiles"]["table"].pop(),
        "class": lambda m, f: table(m, [5, 0, 0]),
        "anim": lambda m, f: table(m, [4, 217, 3]),
        "entry": lambda m, f: table(m, [4, 1]),
        "width": lambda m, f: m["islands"][2].update(width=61),
        "no_png": lambda m, f: f.pop("font.png"),
        "rgb": lambda m, f: f.update({"tiles.png": png(256, 224, lambda x, y: 0, kind=2)}),
        "palette": lambda m, f: f.update({"sprites/scenes.png": every_color()}),
        "line": lines(lambda rows: rows.__setitem__(4, rows[4][:-3])),
        "rows_few": lines(lambda rows: rows.pop()),
        "cell": lines(lambda rows: rows.__setitem__(2, rows[2][:3] + "db" + rows[2][5:])),
        "no_start": lambda m, f: f.pop(begin),
        "kind_39": thing(kind=39),
        "kind_neg": thing(kind=-1),
        "owner_2": thing(owner=2),
        "owner_5": lambda m, f: f[begin]["objects"][2].update(owner=5),
        "x": thing(x=62 * 16),
        "order": thing(order=12),
        "mode": thing(mode=18),
        "facing": thing(facing=1),
        "image": lambda m, f: f[begin]["objects"][2].update(image=828, frame=2),
        "image_u": thing(image=472, frame=2),
        "ship_5": thing(kind=14, owner=5),
        "unit_5": thing(owner=5),
        **{f"kind_{n}": thing(kind=n) for n in (1, 12, 15, 16)},
        **{f"mode_{n}": thing(mode=n) for n in (1, 10)},
        "step": thing(step=[0, 0, 0]),
        "extra_31": thing(extra="0" * 31),
        "extra_g": thing(extra="0" * 31 + "g"),
        "strength": thing(strength=40000),
        "many": lambda m, f: f[begin].update(objects=f[begin]["objects"] + [thing_4()] * 495),
        "count": lambda m, f: f[begin]["sides"][1]["count"].__setitem__(0, 2),
        "home": lambda m, f: f[begin]["sides"][0].update(home=[62 * 16, 0]),
    }


def thing_4():
    """A free place."""
    return thing(0, 0, 0, 4)


def write(root, files):
    for name, body in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(json.dumps(body, indent=1).encode() if isinstance(body, dict) else body)


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        asked = sys.argv[1:] in (["-h"], ["--help"])
        print(__doc__[__doc__.index("usage:"):].strip(), file=sys.stdout if asked else sys.stderr)
        return 0 if asked else 2
    out = Path(sys.argv[1])
    shutil.rmtree(out, ignore_errors=True)
    for name, change in variants().items():
        manifest, files = valid()
        change(manifest, files)
        write(out / name, {**files, "manifest.jsn": manifest})
    write(out / "bad_json", {"manifest.jsn": b'{\n "version": 1,\n "game": broken\n}\n'})
    write(out / "no_manif", {"font.png": b""})
    return 0


sys.exit(main())
