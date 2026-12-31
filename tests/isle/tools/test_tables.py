"""The tables and texts of src/isle/game equal the typed constants of the original."""
import re
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/isle"))
sys.path.insert(0, str(ROOT / "tests/common"))
import built  # noqa: E402
import decomp  # noqa: E402

UNITS = ("ENGINE.PAS", "ISLE.PAS", "LANG.PAS", "KBD.PAS", "SCREENS.PAS")
CONSTANT = re.compile(r"^  (\w+): [^=;]*=\s", re.M)
TOKEN = re.compile(r"\s+|\{[^}]*\}|(?P<text>(?:'(?:[^']|'')*'|#\$?[0-9A-Fa-f]+)+)|(?P<number>-?\$?[0-9A-Fa-f]*[0-9][0-9A-Fa-f]*)"
                   r"|(?P<name>@?\w+)|(?P<mark>[(),;+])")
PART = re.compile(r"'((?:[^']|'')*)'|#(\$?)([0-9A-Fa-f]+)")


def read(name: str) -> str:
    return (decomp.DECOMP / "src" / name).read_bytes().decode("latin-1").replace("\r\n", "\n")


def text_bytes(token: str) -> bytes:
    result = b""
    for plain, is_hex, code in PART.findall(token):
        result += bytes([int(code, 16 if is_hex else 10)]) if code else plain.replace("''", "'").encode("ascii")
    return result


def tokens(source: str, start: int):
    while True:
        match = TOKEN.match(source, start)
        assert match, source[start:start + 40]
        start = match.end()
        if match.lastgroup:
            yield match.lastgroup, match[0]


def parse_value(stream, names: dict):
    """A constant, or a tuple of them. Returns it with the token behind it."""
    kind, token = next(stream)
    if token == "(":
        items = []
        while True:
            item, after = parse_value(stream, names)
            items.append(item)
            if after == ")":
                return tuple(items), next(stream)[1]
            assert after == ","
    if kind == "text":
        value = text_bytes(token)
        after = next(stream)[1]
        while after == "+":
            more, after = parse_value(stream, names)
            value += more
        return value, after
    if kind == "number":
        return (int(token.replace("$", ""), 16) if "$" in token else int(token)), next(stream)[1]
    return names[token.lstrip("@")], next(stream)[1]


def constants() -> dict:
    names: dict = {"True": 1, "False": 0}
    for unit in UNITS:
        source = read(unit)
        names |= {name: int(number) for name, number in re.findall(r"\b((?:KIND|ORDER|SC)_\w+|HEBREW|ENGLISH) = (\d+);", source)}
        for match in CONSTANT.finditer(source):
            if "set of" in match[0]:
                continue
            value, after = parse_value(tokens(source, match.end()), names)
            assert after == ";", match[1]
            names[match[1]] = value
    return names


def flat(value) -> list:
    return [x for item in value for x in flat(item)] if isinstance(value, tuple) else [value]


# the name in tables.c, and the original's
TABLES = {
    "crop_cells": "CropCell", "coin_columns": "CoinCol", "coin_rows": "CoinRow", "menu_kinds": "MenuKinds",
    "directions": "DirectionOf", "star_colors": "StarColours", "trail_steps": "TrailStep", "trainers": "Trainer",
    "debris": "DebrisTab", "unit_pictures": "UnitPic", "build_times": "BuildTime", "hit_points": "HitPointsOf",
    "prices": "Price", "upkeeps": "Upkeep", "strengths": "StrengthOf", "bob_heights": "BobTab", "rise_heights": "RiseTab",
    "english_keys": "EnglishKeys", "hebrew_keys": "HebrewKeys", "wave_heights": "TitleWave",
}
TEXTS = {"messages": "Messages", "stories": "Stories", "island_names": ("IslandNames", "IslandNamesHeb"),
         "kind_names": ("KindNames", "KindNamesHeb"), "order_names": "OrderNames"}


@pytest.fixture(scope="module")
def original() -> dict:
    if not (decomp.DECOMP / "src/ENGINE.PAS").exists():
        pytest.skip("no ../dragonisles-decomp")
    return constants()


@pytest.fixture(scope="module")
def ours() -> dict:
    lines = subprocess.run([built.program("isle_dump_tables")], capture_output=True, check=True, timeout=20).stdout.splitlines()
    result = {}
    for line in lines:
        name, *values = line.decode("ascii").split(" ")
        result[name] = values
    return result


@pytest.mark.parametrize("name", TABLES)
def test_table(name, original, ours):
    expected = [value[0] if isinstance(value, bytes) else value for value in flat(original[TABLES[name]])]
    assert [int(value) for value in ours[name]] == expected


def test_menu_sizes_end_with_the_zero_that_level_10_finds(original, ours):
    assert [int(value) for value in ours["menu_sizes"]] == [*original["MenuSize"], 0]


@pytest.mark.parametrize("name", TEXTS)
def test_texts(name, original, ours):
    source = TEXTS[name]
    expected = original[source] if isinstance(source, str) else tuple(original[part] for part in source)
    assert [bytes.fromhex(value) for value in ours[name]] == flat(expected)


def test_tunes(original, ours):
    source = read("SOUND.PAS")
    for number, count in ((1, 212), (2, 25), (3, 29)):
        table = source[source.index(f"Tune{number}: array"):]
        notes = re.findall(r"Len: (\d+); Divisor: (\d+)", table[:table.index(");\n")])
        assert len(notes) == count
        assert ours[f"tune{number}"] == [value for note in notes for value in note]


def test_instruments(original):
    """The other game that has them compares them with its own source."""
    source = read("SOUND.PAS")
    table = source[source.index("Instruments: array"):source.index("Operators: array")]
    ours = re.findall(r"\{([\d, ]+)\}, /\* \d+ \*/", (ROOT / "src/common/adlib_instruments.c").read_text())
    names = ("Character1", "Character2", "Level1", "Level2", "Attack1", "Attack2", "Sustain1", "Sustain2", "Wave1", "Wave2",
             "Connection")
    records = [dict(re.findall(r"(\w+): (\d+)", record)) for record in re.findall(r"\(([^()]*: \d+[^()]*)\)", table)]
    assert len(records) == 152
    assert [row.split(", ") for row in ours] == [[record[name] for name in names] for record in records]


def test_effects(original, ours):
    source = read("SOUND.PAS")
    instruments = re.search(r"EffectInstrument: array\[0\.\.17\] of Byte = \(([^)]*)\)", source)[1].split(", ")
    assert ours["driver_effect_instruments"] == instruments[:11] and set(instruments[11:]) == {"0"}
    sweeps = {int(effect): values.split(", ")
              for effects, values in re.findall(r"^ *([\d, ]+): StartSweep\(([^)]*)\)", source, re.M)
              for effect in effects.split(",")}
    assert ours["driver_sweeps"] == [value for effect in range(11) for value in sweeps[effect]]


def test_key_of_each_letter(original, ours):
    """Only the first letters of the orders' names are looked up."""
    expected = {letter: original["ScanOfChar"][ord(letter) - 9] for letter in "BWADFG"}
    assert dict(zip("BWADFG", map(int, ours["order_keys"]))) == expected


def test_people(original, ours):
    source = read("LANG.PAS")
    names = [text_bytes(match) for match in re.findall(r"SideNames\[[1-4]\] := (.*?);", source)]
    assert [bytes.fromhex(value) for value in ours["people_names"]] == names[4:] + names[:4]
