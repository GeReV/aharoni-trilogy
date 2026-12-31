"""Layout of a Dragon Isles trace, and the scripts that make one.

A trace is four files, and the game's own that it left. STATE.BIN: one record per step, that is per wait, the original
game's memory as the instrumented Pascal copy writes it (tools/isle/pascal_ref/TRACE.INC); the C game writes the same
bytes (tests/isle/c/trace_record.c). PIX.BIN: dumps of both pages and the palette. CALLS.BIN: every call of the sound unit
that the player would hear, with its step. CHIP.BIN: every write to the sound chips, with the timer's tick; 10 ticks pass
at each step.

Scripts are written for people (tests/isle/traces/README.md) and compiled by compile_script into lines of numbers, which
is what both games read.
"""
from dataclasses import dataclass
from pathlib import Path

PAGE_PIXELS = 320 * 240
PLANE_BYTES = PAGE_PIXELS // 4
PALETTE_BYTES = 768
DUMP_SIZE = 1 + 2 * PAGE_PIXELS + PALETTE_BYTES
CALL_SIZE = 8
CHIP_WRITE_SIZE = 8
CHIPS = {0: "OPL2", 1: "speaker divisor", 2: "speaker gate", 3: "speaker pitch", 4: "timer"}
CALLS = {0: "PlayTrack", 1: "PlayEffect", 2: "PlayTune", 3: "StopTune", 4: "ToggleMusic"}
GAME_FILES = ("SCORE.DAT", *(f"SLOT{n}.SAV" for n in range(1, 6)))
MAP_CELLS = 6000
MAX_OBJECTS = 500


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
def _words(*names: str) -> list:
    return [(name, 2, "i") for name in names]


def _bytes(*names: str) -> list:
    return [(name, 1, "") for name in names]


def _main_rows() -> list:  # 2690:2a48 to 2b11
    rows = [*_bytes("enemy_alive", "debug_mode", "island_result"), ("pad_2a4b", 1, "-"), ("money_shown", 4, "i")]
    rows += _words("nearest", "nearest_distance", "in_range", "touching")
    rows += _bytes(*(f"message_lines[{i}][{j}]" for i in range(4) for j in range(26)))
    rows += [*_words("message_top"), *_bytes("pending.sound"), *_words("pending.priority"), ("pad_2ac5", 1, "-")]
    rows += _words(*(f"settings.{n}" for n in (
        "humanity", "fights_won", "fights_lost", "level", "enemy_min_profit", "island_years", "game_years",
        "enemy_bonus", "difficulty", "song1", "song2")))
    rows += _bytes(*(f"settings.people_flag[{i}]" for i in range(1, 5)), "settings.dragon_wait", "settings.dragon_parry")
    rows += [("settings.score", 4, "i"), *_bytes(*(f"settings.player_name[{i}]" for i in range(17)))]
    rows += [*_bytes("group_command", "target.fixed"), *_words("target.x", "target.y")]
    rows += [*_bytes("fire_at_target", "view_chasing"), ("pad_2aff", 1, "-"), *_words("enemy_people")]
    rows += [*_bytes("dragons_met"), ("pad_2b03", 1, "-"), *((f"unused[{i}]", 1, "-") for i in range(8))]
    return [*rows, *_bytes("any_reserve", "enemy_builds"), *_words("pointer_x", "pointer_y")]


def _score_rows() -> list:
    rows = []
    for i in range(1, 11):
        rows += [(f"scores[{i}].points", 4, "i"), *_bytes(*(f"scores[{i}].name[{j}]" for j in range(13)))]
    return rows


def _map_rows() -> list:
    rows = _words("view_x", "view_y", "map_height", "map_width", "map_cells")
    for name in ("map", "build_count", "block_count"):
        rows += _bytes(*(f"{name}[{i}]" for i in range(MAP_CELLS)))
    return rows


def _object_rows() -> list:
    rows = []
    for i in range(MAX_OBJECTS + 1):
        o = f"objects[{i}]."
        rows += [*_words(o + "x", o + "y"), *_bytes(o + "owner"), (o + "kind", 1, "i"), (o + "order", 1, "i")]
        rows += [*_words(o + "step_x", o + "step_y", o + "dest_x", o + "dest_y"), *_bytes(o + "mode")]
        rows += [*_words(o + "image", o + "frame"), *_bytes(o + "building"), (o + "facing", 1, "i")]
        rows += [*_words(o + "full_hp", o + "hp"), *_bytes(*(f"{o}extra[{j}]" for j in range(16)))]
        rows += _words(o + "strength")
    return rows


def _engine_rows() -> list:  # 2690:c780 to c85f, and c8e0 to c8e3
    rows = [*_words("island", "last_created", "object_count"), ("last_extra", 2, "-")]
    rows += [("game_speed", 1, "i"), ("fast_scrolls", 1, "i"), *_bytes("blink"), ("pad_c78b", 1, "-")]
    rows += [*_words("turn", "turn_mod24", "turn_mod4"), ("last_tick", 2, "-")]
    for i in range(2):
        s = f"sides[{i}]."
        rows += _words(s + "grow_limit", s + "home_x", s + "home_y", *(f"{s}count[{k}]" for k in range(18, 37)))
    rows += _words("plan.free_posts", "plan.next_attack", "plan.poor_until", "plan.spare1", "plan.spare2")
    rows += _bytes("plan.builder_out")
    rows += [(f"plan.{n}", 1, "i") for n in ("want_building", "want_unit", *(f"favorites[{i}]" for i in range(4)))]
    rows += [("pad_c7fd", 1, "-")]
    for i in range(2):
        p = f"players[{i}]."
        rows += [*_bytes(p + "color", p + "level"), (p + "money", 4, "i")]
        rows += [*_words(p + "income", p + "spending", p + "mill_bonus"), *_bytes(p + "race")]
    rows += _words("window.x1", "window.y1", "window.x2", "window.y2")
    for i in range(2):
        d = f"dragons[{i}]."
        rows += _words(*(d + n for n in ("speed_x", "speed_y", "dir_x", "dir_y", "last_dir_x", "last_dir_y", "x", "y",
                                         "height")))
        rows += _bytes(*(f"{d}trail[{j}]" for j in range(8)), *(d + n for n in ("trail_pos", "phase", "wait", "counter")))
        rows += [(d + "facing", 1, "i"), *_bytes(d + "state")]
    return [*rows, *_bytes("mark_kind"), ("pad_c8e1", 1, "-"), *_words("marked_unit")]


def _tail_rows() -> list:
    rows = [*_bytes("draw_page", "shown_page"), ("random_seed", 4, ""), *_bytes("key_control"), *_words("track")]
    rows += [*_bytes("music_on", "effects_on", "device"), *_words("tick_enabled"), *_bytes("language", "detail_level")]
    return [*rows, *_words("cheat_level")]


def _build() -> list[Field]:
    result, offset = [], 0
    for name, size, kind in [("place", 1, ""), *_main_rows(), *_score_rows(), *_map_rows(), *_object_rows(),
                             *_engine_rows(), *_tail_rows()]:
        result.append(Field(name, offset, size, kind == "i", kind != "-"))
        offset += size
    return result


_FIELDS = _build()
RECORD_SIZE = _FIELDS[-1].offset + _FIELDS[-1].size


def fields() -> list[Field]:
    return list(_FIELDS)


def compared_mask() -> bytes:
    """As long as a record: FF for the bytes that are compared, 0 for the others."""
    return b"".join((b"\xff" if f.compared else b"\0") * f.size for f in _FIELDS)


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
class Call:
    step: int
    number: int
    arguments: tuple[int, int, int]


def calls(path: Path) -> list[Call]:
    return [Call(int.from_bytes(c[:4], "little"), c[4], (c[5], c[6], c[7])) for c in _chunks(path, CALL_SIZE)]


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
HEADER = {"seed": 1, "card": 0, "hebrew": 0, "mouse": 0, "detail": 3, "fast": 0, "intro": 0, "island": 0, "race": 1,
          "flag": 0, "still": 0, "peaceful": 0}
CARDS = {"adlib": 0, "speaker": 1}
RANGES = {"seed": (0, 2**31 - 1), "detail": (1, 3), "island": (1, 10), "race": (0, 2), "flag": (0, 4)}
SWITCHES = ("hebrew", "mouse", "fast", "intro", "still", "peaceful")

_WORD, _SCAN, _BUTTON, _SIDE = (-32768, 32767), (1, 100), (0, 1), (0, 1)
_OBJECT, _MONEY = (0, MAX_OBJECTS), (-2**24, 2**24)
COMMANDS = {"D": [_SCAN], "U": [_SCAN], "W": [_SCAN], "M": [_WORD, _WORD], "B": [_BUTTON], "R": [_BUTTON],
            "C": [(4, 314), (4, 236)], "X": [], "N": [(18, 40), _SIDE, _WORD, _WORD], "P": [], "E": []}
SETTINGS = {"money": (1, [_SIDE, _MONEY]), "level": (2, [(1, 10)]), "turn": (3, [_WORD]), "attack": (4, [_WORD]),
            "years": (5, [_WORD]), "fights": (6, [_WORD, _WORD]), "place": (7, [_OBJECT, _WORD, _WORD]),
            "hp": (8, [_OBJECT, _WORD]), "strength": (9, [_OBJECT, _WORD]), "dragon": (10, [_SIDE, _WORD, _WORD]),
            "score": (11, [(0, 2**30)]), "music": (12, [(0, 1)])}


def _numbers(words: list[str], ranges: list[tuple[int, int]]) -> list[int]:
    if len(words) != len(ranges):
        raise ValueError(f"{len(ranges)} numbers expected, not {len(words)}")
    numbers = [int(word) for word in words]
    for number, (low, high) in zip(numbers, ranges):
        if not low <= number <= high:
            raise ValueError(f"{number} is not from {low} to {high}")
    return numbers


def _setting(header: dict[str, int], words: list[str]) -> None:
    name, args = words[0], words[1:]
    if name in SWITCHES and not args:
        header[name] = 1
    elif name == "card" and len(args) == 1 and args[0] in CARDS:
        header[name] = CARDS[args[0]]
    elif name in RANGES:
        header[name], = _numbers(args, [RANGES[name]])
    else:
        raise ValueError(f"unknown setting {' '.join(words)!r}")


def _command(words: list[str]) -> str:
    letter, args = words[1] if len(words) > 1 else "", words[2:]
    if letter == "S" and args and args[0] in SETTINGS:
        code, ranges = SETTINGS[args[0]]
        numbers = [code, *_numbers(args[1:], ranges)]
    elif letter in COMMANDS:
        numbers = _numbers(args, COMMANDS[letter])
    else:
        raise ValueError(f"unknown command {' '.join(words)!r}")
    if letter == "C":  # the driver counts 640 by 200; the original takes half and six fifths of it
        numbers = [numbers[0] * 2, (numbers[1] * 5 + 5) // 6]
    return " ".join([words[0], letter, *map(str, (numbers + [0] * 4)[:4])])


def compile_script(text: str) -> str:
    """The script as both games read it: a line of settings, then "STEP LETTER A B C D" lines. Raises ValueError."""
    header = dict(HEADER)
    commands: list[str] = []
    last = 1
    for number, raw in enumerate(text.splitlines(), 1):
        words = raw.split("#")[0].split()
        if not words:
            continue
        try:
            if words[0].isdigit():
                if int(words[0]) < last:
                    raise ValueError("steps begin with 1 and must not go back")
                last = int(words[0])
                commands.append(_command(words))
            elif commands:
                raise ValueError("settings come before the commands")
            else:
                _setting(header, words)
        except ValueError as e:
            raise ValueError(f"line {number}: {e}") from None
    if not commands or commands[-1].split()[1] != "E":
        raise ValueError("a script ends with E")
    return "\n".join([" ".join(str(header[name]) for name in HEADER), *commands]) + "\n"
