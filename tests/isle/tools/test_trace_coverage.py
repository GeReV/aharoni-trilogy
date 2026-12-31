"""What all trace scripts together must reach, so that "every script matches" says something.

It reads the C game's records: tests/isle/tools/test_traces.py proves that they are the original's.
"""
import shutil
import subprocess
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
TRACES = ROOT / "tests" / "isle" / "traces"
sys.path[:0] = [str(ROOT / "tools" / "isle"), str(Path(__file__).resolve().parent)]
import built  # noqa: E402
import trace_format as tf  # noqa: E402
from test_traces import start_files  # noqa: E402

FIELDS = {f.name: f for f in tf.fields()}
CHOICE = 3  # the place where a step waits for the player
SITE, RUBBLE, HOME, STATUE, TOWER, MILL = 17, 5, 27, 34, 33, 36
UNITS, BUILDINGS = range(19, 27), range(27, 37)
LONG_BOW = 41
KIND_NAMES = {k: f"kind {k} (render/island.h)" for k in range(42)}
WINDOWS = {
    "the peasants' menu of buildings": (16, 20), "the island's map": (16, 21), "a report": (24, 24),
    "a unit or building": (56, 34), "a stranger": (56, 72), "a question": (60, 72), "the saved games": (68, 36),
    "the options": (84, 24),
}


@dataclass
class Seen:
    values: dict = field(default_factory=lambda: defaultdict(set))
    windows: set = field(default_factory=set)
    built: set = field(default_factory=set)
    calls: set = field(default_factory=set)
    sounds: set = field(default_factory=set)


def play(script, folder, assets):
    out, start, compiled = folder / script.stem, folder / f"{script.stem}.in", folder / script.name
    out.mkdir()
    start.mkdir()
    for name, content in start_files(script.name).items():
        (start / name).write_bytes(content)
    text = tf.compile_script(script.read_text())
    compiled.write_text(text)
    result = subprocess.run([built.program("isle_trace_main"), compiled, assets, out, start], capture_output=True,
                            text=True, timeout=300)
    assert result.returncode == 0, f"{script.name}: {result.stderr}"
    settings = dict(zip(tf.HEADER, text.splitlines()[0].split()))
    seen = look(out, settings["hebrew"] == "1", settings["mouse"] == "1")
    look_at_sounds(seen, out, "speaker" if settings["card"] == "1" else "AdLib")
    shutil.rmtree(out)  # all of them together are gigabytes
    return seen


def look(out, hebrew, mouse):
    """One pass over a script's records, by columns: a record is large, and there are many."""
    seen = Seen()
    data = (out / "STATE.BIN").read_bytes()

    def column(name):
        f = FIELDS[name]
        parts = [data[f.offset + i::tf.RECORD_SIZE] for i in range(f.size)]
        return parts[0] if f.size == 1 else [low + 256 * high for low, high in zip(parts[0], parts[1])]

    for name in ("island", "island_result", "plan.want_unit", "dragons[0].state", "dragons[1].state", "detail_level"):
        seen.values[name] = set(column(name))
    for place, x, y in zip(data[::tf.RECORD_SIZE], column("window.x1"), column("window.y1")):
        if place == CHOICE:
            seen.windows.add((x, y, hebrew, mouse))
    for number in range(1, tf.MAX_OBJECTS + 1):
        kinds = column(f"objects[{number}].kind")
        if not any(kinds):
            break
        look_at_object(seen, kinds, *(column(f"objects[{number}].{name}")
                                      for name in ("owner", "order", "mode", "extra[0]", "extra[5]")))
    seen.calls = {(call.number, call.arguments[0]) for call in tf.calls(out / "CALLS.BIN")}
    return seen


def look_at_sounds(seen, out, card):
    """What the player would hear: the calls of the sound unit that the card and the switches let through."""
    data = (out / "STATE.BIN").read_bytes()
    music, playing = ([bool(b) for b in data[FIELDS[name].offset::tf.RECORD_SIZE]] for name in ("music_on", "tick_enabled"))
    for one in tf.calls(out / "CALLS.BIN"):
        name, (number, second, third) = tf.CALLS[one.number], one.arguments
        # the records before and after the call: it was made between them
        before, after = max(one.step - 1, 0), min(one.step, len(music) - 1)
        if name == "PlayEffect" and (card == "AdLib" or second + 256 * third > 80):
            seen.sounds.add(f"effect {number} on the {card}")
        elif name == "PlayTune" and card == "speaker" and music[before]:
            seen.sounds.add(f"tune {number}")
        elif name == "StopTune" and card == "speaker" and playing[before]:
            seen.sounds.add("a tune that is stopped")
        elif name == "PlayTrack" and card == "AdLib" and music[before]:
            seen.sounds.add(f"track {number}")
            if one.step > 0 and not playing[before] and (second, third) == (1, 0):
                seen.sounds.add("an island's song that ends and starts again")
        elif name == "ToggleMusic":
            seen.sounds.add(f"music switched {'on' if music[after] else 'off'} with the {card}")


def look_at_object(seen, kinds, owners, orders, modes, real_kinds, trained):
    seen.values["kind"] |= set(kinds)
    seen.values["order"] |= set(orders)
    seen.values["mode"] |= set(modes)
    seen.values["site"] |= {(o, real) for k, o, real in zip(kinds, owners, real_kinds) if k == SITE}
    seen.values["to_train"] |= {t for k, o, t in zip(kinds, owners, trained) if o == 0 and HOME < k < TOWER}
    for before, after, owner, real in zip(kinds, kinds[1:], owners, real_kinds):
        if before != after and before == SITE and after == real:
            seen.built.add(("finished", owner, after))
        elif before != after and before in BUILDINGS and after < SITE:
            seen.built.add(("destroyed", owner, before))


@pytest.fixture(scope="module")
def seen(tmp_path_factory, assets):
    folder = tmp_path_factory.mktemp("coverage")
    total = Seen()
    with ThreadPoolExecutor(4) as pool:
        for one in pool.map(lambda s: play(s, folder, assets), sorted(TRACES.glob("*.txt"))):
            for name, values in one.values.items():
                total.values[name] |= values
            total.windows |= one.windows
            total.built |= one.built
            total.calls |= one.calls
            total.sounds |= one.sounds
    return total


def wanted(seen):
    """What there must be, by its name, and whether it is there."""
    v = seen.values
    yield from ((f"island {n}", n in v["island"]) for n in range(1, 11))
    # 7 and 11 are never made by the original either; 1, 12, 15 and 16 do not exist
    yield from ((KIND_NAMES[k], k in v["kind"]) for k in range(39) if k not in (1, 7, 11, 12, 15, 16))
    yield from ((f"order {n}", n in v["order"]) for n in range(12) if n != 9)  # praying is ordered nowhere
    yield from ((f"mode {n}", n in v["mode"]) for n in range(18) if n not in (1, 10))
    for kind in BUILDINGS:
        yield f"the player begins {KIND_NAMES[kind]}", (0, kind) in v["site"]
        yield f"the player finishes {KIND_NAMES[kind]}", ("finished", 0, kind) in seen.built
        yield f"somebody loses {KIND_NAMES[kind]}", any(("destroyed", o, kind) in seen.built for o in (0, 1))
    for kind in range(HOME, TOWER):  # all that the computer builds
        yield f"the computer begins {KIND_NAMES[kind]}", (1, kind) in v["site"]
    for kind in (*UNITS, LONG_BOW):
        yield f"the player trains {KIND_NAMES[kind]}", kind in v["to_train"]
        if kind != LONG_BOW:  # it wants archers, and gets long bows from island 7 on within the same turn
            yield f"the computer trains {KIND_NAMES[kind]}", kind in v["plan.want_unit"]
    yield from ((f"result {n}", n in v["island_result"]) for n in range(5))
    yield from ((f"dragon {side} beaten", 2 in v[f"dragons[{side}].state"]) for side in (0, 1))
    sounds = [f"effect {n} on the {card}" for n in (0, 1, 4, 5, 6, 7, 9, 10) for card in ("AdLib", "speaker")]
    sounds += [*(f"track {n}" for n in range(6)), *(f"tune {n}" for n in (1, 2, 3)), "a tune that is stopped"]
    sounds += ["an island's song that ends and starts again"]
    sounds += [f"music switched {state} with the {card}" for state in ("on", "off") for card in ("AdLib", "speaker")]
    yield from ((name, name in seen.sounds) for name in sounds)
    yield from ((f"detail level {n}", n in v["detail_level"]) for n in (1, 2, 3))
    for name, corner in WINDOWS.items():
        for hebrew in (False, True):
            for mouse in (False, True):
                yield (f"the window of {name}, {'Hebrew' if hebrew else 'English'}, {'mouse' if mouse else 'keys'}",
                       (*corner, hebrew, mouse) in seen.windows)


def test_the_scripts_reach_everything(seen):
    missing = [name for name, there in wanted(seen) if not there]
    assert not missing, "no trace script has: " + "; ".join(missing)
