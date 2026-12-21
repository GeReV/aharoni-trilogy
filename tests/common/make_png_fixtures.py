"""make_png_fixtures: write small PNGs, good and bad, for tests/common/test_indexed_png.c. Python's zlib made them, not ours.

usage: make_png_fixtures.py OUTDIR
  OUTDIR  where the files go; made if missing
"""
import struct
import sys
import zlib
from pathlib import Path

W, H = 9, 5
PALETTE = [(i, 255 - i, i ^ 85) for i in range(256)]
ROWS = [bytes((x * 7 + y * 31) % 16 for x in range(W)) for y in range(H)]


def chunk(name, body):
    return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else b if pb <= pc else c


def filtered(rows, kinds):
    """The rows as a PNG stores them, 1 byte per pixel, with the filter kinds[y] for row y."""
    out, above = b"", bytes(len(rows[0]))
    for row, kind in zip(rows, kinds):
        left, corner = bytes(1) + row[:-1], bytes(1) + above[:-1]
        guess = [bytes(len(row)), left, above, [(a + b) // 2 for a, b in zip(left, above)],
                 [paeth(a, b, c) for a, b, c in zip(left, above, corner)]][kind]
        out += bytes([kind]) + bytes((v - g) % 256 for v, g in zip(row, guess))
        above = row
    return out


def png(raw, depth=8, kind=3, palette=PALETTE, size=(W, H), interlace=0, parts=1):
    packed = zlib.compress(raw)
    step = -(-len(packed) // parts)
    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", *size, depth, kind, 0, 0, interlace))
    if palette is not None:
        data += chunk(b"PLTE", bytes(part for color in palette for part in color))
    data += chunk(b"tEXt", b"Software\0an art program")
    for at in range(0, len(packed), step):
        data += chunk(b"IDAT", packed[at:at + step])
    return data + chunk(b"IEND", b"")


def four_bits(row):
    row = row + bytes(len(row) % 2)
    return bytes(row[x] << 4 | row[x + 1] for x in range(0, len(row), 2))


def fixtures():
    plain = filtered(ROWS, [0] * H)
    good = png(plain)
    changed = [*PALETTE]
    changed[200] = (1, 2, 3)
    beyond = [bytes([20]) + ROWS[0][1:], *ROWS[1:]]
    flipped = bytearray(good)
    flipped[good.index(b"IDAT") + 10] ^= 1
    files = {f"filter{k}.png": png(filtered(ROWS, [k] * H)) for k in range(1, 5)}
    return {
        **files,
        "good.png": good,
        "mixed.png": png(filtered(ROWS, range(H))),
        "bits4.png": png(filtered([four_bits(row) for row in ROWS], [0] * H), depth=4, palette=PALETTE[:16]),
        "short.png": png(plain, palette=PALETTE[:16]),
        "split.png": png(plain, parts=2),
        "rgb.png": png(filtered([bytes(part for v in row for part in PALETTE[v]) for row in ROWS], [0] * H), kind=2,
                       palette=None),
        "grey.png": png(plain, kind=0, palette=None),
        "inter.png": png(plain, interlace=1),
        "palette.png": png(plain, palette=changed),
        "beyond.png": png(filtered(beyond, [0] * H), palette=PALETTE[:16]),
        "cut.png": good[:-20],
        "crc.png": bytes(flipped),
        "empty.png": b"",
        "huge.png": png(plain, size=(100000, 100000)),
        "few.png": png(plain[:-3]),
        "many.png": png(plain + b"\0" * 10),
        "filter9.png": png(b"\x09" + plain[1:]),
        "noplte.png": png(plain, palette=None),
    }


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        asked = sys.argv[1:] in (["-h"], ["--help"])
        print(__doc__[__doc__.index("usage:"):].strip(), file=sys.stdout if asked else sys.stderr)
        return 0 if asked else 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for name, data in fixtures().items():
        (out / name).write_bytes(data)
    return 0


sys.exit(main())
