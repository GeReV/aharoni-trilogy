"""Layout of a Skate trace, and the key scripts that make one.

A trace is three files. STATE.BIN: one record per update, the original game's memory as the instrumented Pascal copy
writes it (tools/skate/pascal_ref/TRACE.INC); the C game writes the same bytes (tests/skate/c/trace_main.c). PIX.BIN:
dumps of both pages and the palette. CHIP.BIN: every write to the sound chips, with the tick it happened in.

Scripts are written for people (tests/skate/traces/README.md) and compiled by compile_script into lines of numbers,
which is what both games read.
"""
from dataclasses import dataclass
from pathlib import Path

PAGE_PIXELS = 320 * 240
PLANE_BYTES = PAGE_PIXELS // 4
PALETTE_BYTES = 768
DUMP_SIZE = 1 + 2 * PAGE_PIXELS + PALETTE_BYTES
CHIP_WRITE_SIZE = 8
CHIPS = {0: "OPL2", 1: "speaker divisor", 2: "speaker gate"}


@dataclass(frozen=True)
class Field:
    name: str
    offset: int
    size: int
    signed: bool = False
    compared: bool = True

    def read(self, record: bytes) -> int:
        return int.from_bytes(record[self.offset:self.offset + self.size], "little", signed=self.signed)


# name, size; "i" = signed, "-" = not compared (padding, or what the C game need not reproduce)
def _main_rows() -> list:  # 20f7:0c98 to 0d95
    rows = []
    for i in range(10):
        rows += [(f"act_puffs[{i}].{n}", 2, "i") for n in ("x", "y", "frame")]
    rows += [("act_puff_count", 2, "i"), ("ply_y_prev_frame", 2, "i"), ("ply_y_at_frame", 2, "i")]
    rows += [(f"hud_slot[{i}]", 2, "i") for i in range(7)]
    rows += [("hud_cursor", 1, "i"), ("pad_0ce9", 1, "-"), ("hud_score", 4, "i")]
    rows += [(n, 1, "") for n in ("col_landed", "scr_freeze", "ply_y1_in_air", "ply_y2_in_air", "game_exit_open")]
    rows += [("pad_0cf3", 1, "-")]
    rows += [(f"lvl_cycle_rgb[{i}]", 2, "i") for i in range(1, 4)]
    rows += [(n, 2, "i") for n in ("lvl_cycle_chan", "hs_pos", "hs_i", "msg_timer", "msg_y")]
    rows += [(f"msg_text[{i}]", 1, "") for i in range(41)]
    rows += [("pad_0d2d", 1, "-")]
    rows += [(f"lvl_obj_flag[{i}]", 1, "") for i in range(1, 101)]
    rows += [("game_next_level", 2, ""), ("game_event", 2, "i")]
    return rows


def _engine_rows() -> list:  # 20f7:119c to 3d67
    rows = [("scr_x", 2, "i"), ("scr_y", 2, "i"), ("map_h", 2, "i"), ("map_w", 2, "i")]
    rows += [(f"map[{i}]", 1, "") for i in range(10000)]
    for i in range(256):
        rows += [(f"tile_attr[{i}].{n}", 1, "") for n in ("left", "right", "anim_base", "anim_count")]
    rows += [("tile_count", 1, "-"), ("pad_3cb5", 1, "-"), ("frame_count", 2, "i"), ("result", 1, ""),
             ("pad_3cb9", 1, "-")]
    rows += [(f"hi_score[{i}]", 4, "i") for i in range(1, 11)]
    for i in range(1, 11):
        rows += [(f"hi_name[{i}][{j}]", 1, "") for j in range(11)]
    rows += [(n, 2, "i") for n in ("ply_x", "ply_y", "ply_y2", "ply_vx", "ply_vy", "ply_pose", "ply_overlay_sprite")]
    rows += [("ply_facing", 1, "i"), ("ply_energy", 1, "i"), ("ply_lives", 1, "i"), ("ply_state", 1, "")]
    rows += [("wpn_cooldown", 2, "i"), ("wpn_weapon", 2, "i"), ("wpn_aim", 2, "i")]
    return rows


ACTOR_FIELDS = [("x", 2, "i"), ("y", 2, "i"), ("vx", 2, "i"), ("vy", 2, "i"), ("aux1", 2, "i"), ("aux2", 2, "i"),
                ("sprite", 2, "i"), ("frame", 2, "i"), ("dir", 1, "i"), ("hp", 2, "i"), ("state", 1, ""),
                ("vuln", 1, ""), ("layer", 1, ""), ("kind", 1, "i"), ("contact", 1, ""), ("count", 1, ""),
                ("value", 1, ""), ("obj", 1, ""), ("unused", 1, "")]


def _actor_rows() -> list:  # 20f7:4542 to 55ab
    rows = [("actor_top", 1, ""), ("pad_4543", 1, "-")]
    for i in range(1, 151):
        rows += [(f"actors[{i}].{n}", size, kind) for n, size, kind in ACTOR_FIELDS]
    return rows


_TAIL = [("page", 1, ""), ("game_last_scan", 1, ""), ("last_slot", 2, "i"), ("game_level", 1, ""),
         ("random_seed", 4, ""), ("song_ticks", 2, ""), ("master_vol", 2, "i"), ("sound_on", 1, ""),
         ("game_detail", 1, "i")]


def _build() -> list[Field]:
    result, offset = [], 0
    for name, size, kind in [("place", 1, ""), *_main_rows(), *_engine_rows(), *_actor_rows(), *_TAIL]:
        result.append(Field(name, offset, size, kind == "i", kind != "-"))
        offset += size
    return result


_FIELDS = _build()
RECORD_SIZE = _FIELDS[-1].offset + _FIELDS[-1].size


def fields() -> list[Field]:
    return list(_FIELDS)


def _chunks(path: Path, size: int) -> list[bytes]:
    data = Path(path).read_bytes()
    if len(data) % size != 0:
        raise ValueError(f"{path}: {len(data)} bytes is not a whole number of {size}-byte parts")
    return [data[i:i + size] for i in range(0, len(data), size)]


def records(path: Path) -> list[bytes]:
    return _chunks(path, RECORD_SIZE)


def to_planar(page: bytes) -> bytes:
    """Mode X: pixel x of a row is in plane x % 4, byte y * 80 + x / 4."""
    return b"".join(page[plane::4] for plane in range(4))


def from_planar(planes: bytes) -> bytes:
    page = bytearray(PAGE_PIXELS)
    for plane in range(4):
        page[plane::4] = planes[plane * PLANE_BYTES:(plane + 1) * PLANE_BYTES]
    return bytes(page)


@dataclass(frozen=True)
class Dump:
    shown: int
    pages: tuple[bytes, bytes]  # colour numbers, 320x240 each
    palette: bytes  # 256 times red, green, blue, 0 to 63


def dumps(path: Path, planar: bool) -> list[Dump]:
    """planar: the pages are four planes each, as the Pascal copy writes them."""
    result = []
    for chunk in _chunks(path, DUMP_SIZE):
        pages = [chunk[1 + i * PAGE_PIXELS:1 + (i + 1) * PAGE_PIXELS] for i in range(2)]
        if planar:
            pages = [from_planar(p) for p in pages]
        result.append(Dump(chunk[0], (pages[0], pages[1]), chunk[1 + 2 * PAGE_PIXELS:]))
    return result


@dataclass(frozen=True)
class ChipWrite:
    tick: int
    chip: int
    reg: int
    value: int


def chip_writes(path: Path) -> list[ChipWrite]:
    return [ChipWrite(int.from_bytes(c[:4], "little"), c[4], c[5], int.from_bytes(c[6:], "little"))
            for c in _chunks(path, CHIP_WRITE_SIZE)]


# Scripts
SOUND_MODES = {"adlib": 0, "speaker": 2}
SETTINGS = {"energy": (1, 1), "lives": (2, 1), "score": (3, 1), "weapon": (4, 1), "hp": (5, 2), "flag": (6, 2),
            "item": (7, 2)}
COMMANDS = {"D": 1, "U": 1, "W": 1, "G": 2, "P": 0, "E": 0}


def compile_script(text: str) -> str:
    """The script as both games read it: a line of settings, then "UPDATE LETTER A B C" lines. Raises ValueError."""
    header = {"seed": 1, "sound": 0, "mute": 0, "detail": 2, "intro": 0, "level": 1, "quiet": 0}
    flags: list[int] = []
    commands: list[str] = []
    last = 0
    for number, raw in enumerate(text.splitlines(), 1):
        words = raw.split("#")[0].split()
        if not words:
            continue
        try:
            if not words[0].isdigit():
                if commands:
                    raise ValueError("settings come before the commands")
                name, args = words[0], words[1:]
                if name in ("mute", "intro", "quiet") and not args:
                    header[name] = 1
                elif name == "sound" and len(args) == 1 and args[0] in SOUND_MODES:
                    header["sound"] = SOUND_MODES[args[0]]
                elif name in ("seed", "detail", "level") and len(args) == 1:
                    header[name] = int(args[0])
                elif name == "flag" and len(args) == 1 and 1 <= int(args[0]) <= 100:
                    flags.append(int(args[0]))
                else:
                    raise ValueError(f"unknown setting {raw.strip()!r}")
                continue
            update, letter, args = int(words[0]), words[1] if len(words) > 1 else "", words[2:]
            if update < last:
                raise ValueError("updates must not go back")
            if update == 0 and letter not in ("D", "U", "W"):
                raise ValueError("before the first update only D, U and W")
            if letter == "S" and args and args[0] in SETTINGS:
                code, count = SETTINGS[args[0]]
                values = [code, *map(int, args[1:])]
                if len(args) - 1 != count:
                    raise ValueError(f"S {args[0]} takes {count} numbers")
            elif letter in COMMANDS and len(args) == COMMANDS[letter]:
                values = list(map(int, args))
            else:
                raise ValueError(f"unknown command {raw.strip()!r}")
            last = update
            commands.append(" ".join([str(update), letter, *map(str, (values + [0, 0, 0])[:3])]))
        except ValueError as e:
            raise ValueError(f"line {number}: {e}") from None
    if not commands or not commands[-1].split()[1] == "E":
        raise ValueError("a script ends with E")
    first = [header[k] for k in ("seed", "sound", "mute", "detail", "intro", "level", "quiet")]
    return "\n".join([" ".join(map(str, first + [len(flags), *flags])), *commands]) + "\n"
