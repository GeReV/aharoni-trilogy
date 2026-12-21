"""make_fixture: write a tiny valid assets folder, and broken variants of it, for tests/skate/c/test_assets.c.

usage: make_fixture.py OUTDIR     (OUTDIR is recreated)
"""
import json
import shutil
import struct
import sys
import zlib
from pathlib import Path

SPRITE_COUNTS = [125, 13, 6, 2, 30, 8, 26, 42, 25, 17, 12]
TILES = 18


def palette():
    """Every image's palette, from the original's parts of 0 to 63."""
    cube = [0, 15, 27, 39, 51, 63]
    colors = [(0, 0, 0), (15, 15, 63), (0, 42, 0), (63, 48, 0), (63, 0, 0), (0, 33, 0), (0, 48, 0), (0, 63, 0),
              (32, 63, 32), (48, 0, 0), (63, 0, 0), (63, 32, 32), (63, 63, 63), (63, 21, 63), (63, 63, 21), (63, 63, 63)]
    colors += [(cube[c % 6], cube[c // 6 % 6], cube[c // 36]) for c in range(216)]
    colors += [(63, 53, 43), (63, 43, 33), (56, 36, 26), (49, 29, 19), (42, 22, 12),
               (0, 60, 60), (0, 55, 55), (0, 40, 40), (0, 35, 35), (0, 30, 30),
               (40, 40, 45), (33, 33, 38), (26, 26, 31), (15, 15, 20), (11, 13, 16), (11, 12, 16)]
    colors += [(0, 0, 0)] * 8
    return b"".join(bytes(part * 255 // 63 for part in color) for color in colors)


def png(width, height, pixel, kind=3):
    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    raw = b"".join(b"\0" + bytes(pixel(x, y) for x in range(width) for _ in range(3 if kind == 2 else 1))
                   for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, kind, 0, 0, 0))
            + (chunk(b"PLTE", palette()) if kind == 3 else b"") + chunk(b"IDAT", zlib.compress(raw))
            + chunk(b"IEND", b""))


def cells(rows, end="\n"):
    return "".join(" ".join(f"{c:02x}" for c in row) + end for row in rows).encode()


def valid():
    """(manifest, files)"""
    small = {"x": 0, "y": 0, "w": 8, "h": 6, "dx": 0, "dy": 0, "box_w": 8, "box_h": 6}
    sheets = [{"file": "sprites/all.png", "sprites": [dict(small) for _ in range(n)]} for n in SPRITE_COUNTS]
    sheets[0]["sprites"][3] = {"x": 9, "y": 1, "w": 7, "h": 5, "dx": -128, "dy": 127, "box_w": 40, "box_h": 30}
    rows = [[(x + y) % TILES for x in range(21)] for y in range(12)]
    attributes = [[n, 255 - n, 0, 0] for n in range(TILES)]
    attributes[5][2:] = [16, 2]
    maps = [{"tiles": "tiles/all.png", "map": "levels/all.txt", "width": 21, "height": 12, "attributes": attributes}
            for _ in range(9)]
    maps[1] = {**maps[1], "map": "levels/crlf.txt"}
    manifest = {
        "version": 1,
        "game": "skate",
        "sheets": sheets,
        "panel": "panel.png",
        "maps": maps,
        "fonts": [{"file": "fonts/font0.png", "w": 8, "h": 8}, {"file": "fonts/font1.png", "w": 12, "h": 12}],
    }
    files = {
        "sprites/all.png": png(16, 6, lambda x, y: x + 16 * y),
        "tiles/all.png": png(256, 32, lambda x, y: x // 16 + y // 16 * 16 + (100 if (x % 16, y % 16) == (1, 0) else 0)),
        "levels/all.txt": cells(rows),
        "levels/crlf.txt": cells(rows, "\r\n"),
        "panel.png": png(320, 48, lambda x, y: (x + y) % 256),
        "fonts/font0.png": png(128, 64, lambda x, y: x // 8 + y // 8 * 16),
        "fonts/font1.png": png(192, 96, lambda x, y: [0, 5, 254][x % 3]),
    }
    return manifest, files


def variants():
    """Each changes the manifest or the files."""
    def sprite(m, sheet=0, number=3):
        return m["sheets"][sheet]["sprites"][number]

    def big(m, f):
        m["maps"][2].update(width=101, height=100)

    def animation(m, f):
        attributes = [list(a) for a in m["maps"][4]["attributes"]]
        attributes[7][2:] = [17, 2]
        m["maps"][4]["attributes"] = attributes

    def text(change):
        def apply(m, f):
            lines = f["levels/all.txt"].decode().splitlines()
            change(lines)
            f["levels/bad.txt"] = ("\n".join(lines) + "\n").encode()
            m["maps"][3] = {**m["maps"][3], "map": "levels/bad.txt"}
        return apply

    def line(number, value):
        return text(lambda lines: lines.__setitem__(number, value(lines[number])))

    return {
        "valid": lambda m, f: None,
        "no_game": lambda m, f: m.pop("game"),
        "version": lambda m, f: m.update(version=2),
        "few": lambda m, f: m["sheets"][1]["sprites"].pop(),
        "outside": lambda m, f: sprite(m).update(x=10),
        "w_zero": lambda m, f: sprite(m).update(w=0),
        "h_150": lambda m, f: sprite(m).update(h=150),
        "no_box": lambda m, f: sprite(m).pop("box_w"),
        "dx_128": lambda m, f: sprite(m).update(dx=128),
        "half": lambda m, f: sprite(m).update(y=0.5),
        "map_big": big,
        "map_low": lambda m, f: m["maps"][2].update(height=11),
        "anim": animation,
        "cell": line(2, lambda s: s[:3] + "12" + s[5:]),
        "cell_bad": line(2, lambda s: s[:3] + "x2" + s[5:]),
        "line": line(4, lambda s: s[:-3]),
        "line_long": line(4, lambda s: s + " 00"),
        "rows_few": text(lambda lines: lines.pop()),
        "rows_many": text(lambda lines: lines.append(lines[0])),
        "tiles_few": lambda m, f: f.update({"tiles/all.png": png(256, 16, lambda x, y: 0)}),
        "rgb": lambda m, f: f.update({"panel.png": png(320, 48, lambda x, y: 0, kind=2)}),
        "panel": lambda m, f: f.update({"panel.png": png(320, 40, lambda x, y: 0)}),
        "no_png": lambda m, f: f.pop("fonts/font1.png"),
        "no_map": lambda m, f: f.pop("levels/crlf.txt"),
        "font_big": lambda m, f: (m["fonts"][0].update(h=250),
                                  f.update({"fonts/font0.png": png(128, 2000, lambda x, y: 0)})),
        "glyphs": lambda m, f: m["fonts"][1].update(h=13),
    }


def write(root, files):
    for name, body in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body)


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
        write(out / name, {**files, "manifest.jsn": json.dumps(manifest, indent=1).encode()})
    write(out / "bad_json", {"manifest.jsn": b'{\n "version": 1,\n "game": broken\n}\n'})
    write(out / "no_manif", {"panel.png": b""})
    return 0


sys.exit(main())
