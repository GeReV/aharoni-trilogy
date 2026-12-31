"""What was built for DOS, run in DOSBox-X. `make isle-dos-test` runs this; other test runs skip it."""
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import pytest

import built
import data_reference as ref
import dro

sys.path.insert(0, str(ref.ROOT / "tools"))
import dosbox  # noqa: E402

sys.path.insert(0, str(ref.ROOT / "tools/isle"))
import decomp  # noqa: E402
import trace_format as tf  # noqa: E402

TRACES = ref.ROOT / "tests/isle/traces"
SOME = ["fly_mouse", "heal_speaker", "menu_mouse", "save", "tune_intro"]
SCRIPTS = sorted(p.stem for p in TRACES.glob("*.txt")) if os.environ.get("ISLE_ALL_DOS") else SOME
START_SLOTS = {"load_menu": (1, 2, 3, 5), "load_play": (4, 5)}  # as in test_traces.py
BUILT = Path(os.environ.get("ISLE_DOS") or "")
DOSBOX = dosbox.find(ref.DECOMP / "toolchain/dosbox-x/dosbox-x")

pytestmark = [
    pytest.mark.skipif("ISLE_DOS" not in os.environ, reason="run it with `make isle-dos-test`"),
    pytest.mark.skipif(not DOSBOX.exists(), reason="DOSBox-X not found (set DOSBOX_X)"),
]


def files(folder):
    """What each file holds: pictures as their pixels and palette, since the packing may differ."""
    def read(path):
        if path.suffix.lower() == ".png":
            return ref.read_indexed(path)
        return json.loads(path.read_text()) if path.suffix.lower() == ".jsn" else path.read_bytes()

    return {path.relative_to(folder).as_posix().lower(): read(path) for path in folder.rglob("*") if path.is_file()}


def test_extracts_under_dos(data, assets, tmp_path):
    (tmp_path / "DATA").mkdir()
    for name in ref.FILES:
        shutil.copyfile(data / name, tmp_path / "DATA" / name)
    shutil.copyfile(BUILT / "isleview.exe", tmp_path / "ISLEVIEW.EXE")
    start = time.monotonic()
    output = dosbox.run(DOSBOX, tmp_path, "ISLEVIEW.EXE --extract C:\\DATA --assets C:\\ASSETS", cycles=8000,
                        seconds=300)
    print(f"\nextracting took {time.monotonic() - start:.0f} s at 8000 cycles, with DOSBox-X's own start")
    assert output == "isle_view: wrote C:\\ASSETS"
    (made,) = [path for path in tmp_path.iterdir() if path.name.lower() == "assets"]
    expected, found = files(assets), files(made)
    assert sorted(found) == sorted(expected)
    assert [name for name in expected if found[name] != expected[name]] == []


def tap(key):
    return f"x{key:02X} x{key | 128:02X}"


ESC, C, T, M, SPACE, RIGHT, PAGE_UP = 1, 46, 20, 50, 57, 77, 73


@pytest.mark.parametrize("cycles, loading", [(60000, 90), (8000, 250)])
def test_views_and_quits(assets, tmp_path, cycles, loading):
    """Loading takes 2 s at 60000 cycles and 9 s at 8000. typer.exe types: its numbers are waits in ticks of 1/18 s. The last two programs tell what is left behind."""
    shutil.copytree(assets, tmp_path / "ASSETS")
    shutil.copyfile(BUILT / "isleview.exe", tmp_path / "ISLEVIEW.EXE")
    for name in ("testhost.exe", "typer.exe"):
        shutil.copyfile(BUILT.parent / name, tmp_path / name.upper())
    keys = " 9 ".join(tap(key) for key in (RIGHT, SPACE, PAGE_UP, C, M, T, ESC))
    (tmp_path / "KEYS.TXT").write_text(f"{loading} {keys}")
    start = time.monotonic()
    output = dosbox.run(DOSBOX, tmp_path, "TYPER.EXE", "TESTHOST.EXE save", "ISLEVIEW.EXE",
                        "IF ERRORLEVEL 1 ECHO failed", "TESTHOST.EXE check", "TESTHOST.EXE screen", cycles=cycles,
                        seconds=120)
    print(f"\n{cycles} cycles: {time.monotonic() - start:.0f} s in all, {loading / 18.2:.0f} of them given to loading")
    assert output.startswith("Dragon Isles is loading...")
    assert output.count("ok ") == 4 and "FAILED" not in output and "failed" not in output
    assert "isle_view:" not in output


def tools(folder, *names):
    """Puts the shared test programs there."""
    for name in names:
        shutil.copyfile(BUILT.parent / name, folder / name.upper())
    return folder


def all_ok(output, count):
    lines = output.splitlines()
    assert [line for line in lines if not line.startswith("ok ")] == []
    assert len(lines) == count


@pytest.mark.parametrize("cycles", [8000, 60000])
def test_the_mouse_of_the_host(tmp_path, cycles):
    """With DOSBox-X's own driver, which has no hand here."""
    output = dosbox.run(DOSBOX, tools(tmp_path, "testhost.exe"), "TESTHOST.EXE save", "TESTHOST.EXE mouse",
                        "TESTHOST.EXE check", cycles=cycles, seconds=60)
    all_ok(output, 14)


def test_a_pc_without_a_mouse(tmp_path):
    output = dosbox.run(DOSBOX, tools(tmp_path, "testhost.exe"), "TESTHOST.EXE mouse none", cycles=60000, seconds=60,
                        settings=("int33=false",))
    all_ok("\n".join(line for line in output.splitlines() if "DOS/32A warning (9004)" not in line), 6)


@pytest.mark.parametrize("how, typed, expected", [
    ("place", "m40,20 9 l+L 9 l+L+l+L 9 r 5 m-10,0+R 9 m-2000,-2000 9 l+m20,20+L",
     ["at 160,120", "at 180,130", "left 180,130", "Left up 180,130", *["left 180,130", "Left up 180,130"] * 2,
      "right 180,130", "Right up 175,130", "at 175,130", "at 0,0", "left 0,0", "Left up 10,10", "at 10,10"]),
    ("motion", "m40,-20 9 l+L 9 m1000,3 9 m1,0+l 9 L",
     ["moved 40,-20", "left 0,0", "Left up 0,0", "moved 1000,3", "left 0,0", "moved 1,0", "Left up 0,0"]),
    ("changing", "l 40 L 9 r 30 R 9 l+L", ["left 0,0", "Left up 0,0", "right 0,0", "Right up 0,0", "left 0,0", "Left up 0,0"]),
    ("late", "l+L 9 l 75 L 9 l+L", ["Left up 0,0", "left 0,0", "Left up 0,0"]),
])
@pytest.mark.parametrize("cycles, wait", [(8000, 50), (60000, 40)])
def test_what_the_mouse_does(tmp_path, how, typed, expected, cycles, wait):
    """testhost asks only 10 times a second; still no click may be lost or come twice."""
    (tmp_path / "KEYS.TXT").write_text(f"mouse {wait} {typed}")
    output = dosbox.run(DOSBOX, tools(tmp_path, "testhost.exe", "typer.exe"), "TYPER.EXE", f"TESTHOST.EXE clicks {how}",
                        cycles=cycles, seconds=60)
    assert output.splitlines() == ["ok a program without a mouse does not call the driver", *expected]


def played(script, assets, folder, *options):
    """Plays a script natively, on the C game alone; its files are then in folder/out."""
    out, start = folder / "out", folder / "start"
    out.mkdir(parents=True)
    start.mkdir()
    (folder / "SCRIPT.TXT").write_text(tf.compile_script((TRACES / f"{script}.txt").read_text()))
    for slot in START_SLOTS.get(script, ()):
        source = decomp.DECOMP / "orig" / f"SLOT{slot}.SAV"
        if not source.is_file():
            pytest.skip(f"{source} not found")
        shutil.copyfile(source, start / source.name)
    result = subprocess.run([built.program("isle_trace_main"), *options, folder / "SCRIPT.TXT", assets, out, start],
                            capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    return out


@pytest.mark.parametrize("script, option", [*((script, "") for script in SCRIPTS), ("fly_mouse", "--improved")])
def test_plays_the_same_under_dos(script, option, assets, tmp_path):
    native = played(script, assets, tmp_path / "native", *option.split())
    c = tmp_path / "c"
    (c / "OUT").mkdir(parents=True)
    shutil.copytree(assets, c / "ASSETS")
    shutil.copytree(tmp_path / "native/start", c / "START")
    shutil.copyfile(BUILT / "trace.exe", c / "TRACE.EXE")
    shutil.copyfile(tmp_path / "native/SCRIPT.TXT", c / "SCRIPT.TXT")
    assert dosbox.run(DOSBOX, c, f"TRACE.EXE {option} SCRIPT.TXT ASSETS OUT START") == ""
    names = sorted(path.name for path in native.iterdir())
    assert {"STATE.BIN", "PIX.BIN", "CALLS.BIN", "CHIP.BIN"} <= set(names)
    assert sorted(path.name.upper() for path in (c / "OUT").iterdir()) == names
    assert [name for name in names if (c / "OUT" / name).read_bytes() != (native / name).read_bytes()] == []
    shutil.rmtree(tmp_path)  # pytest keeps a test's folder, and all of these together are gigabytes


def game(folder, assets):
    """A folder with the game and what the tests need, to be drive C."""
    shutil.copytree(assets, folder / "ASSETS")
    shutil.copyfile(BUILT / "isle.exe", folder / "ISLE.EXE")
    return tools(folder, "testhost.exe", "typer.exe")


A, ENTER, DOWN = 30, 28, 80
# "A" ends each scene of the opening, and the main menu does not know it. Then the menu's last line, by keys.
TO_THE_MENU = " ".join([f"{tap(A)} 15"] * 12)
SLOWLY = " ".join([f"{tap(A)} 45"] * 12)  # at 8000 cycles
END = f"{tap(DOWN)} 3 {tap(DOWN)} 3 {tap(DOWN)} 3 {tap(ENTER)}"


def play_typed(folder, *commands, typed, **options):
    """Runs commands while typer.exe types: its numbers are waits in ticks. The last lines tell what is left behind."""
    (folder / "KEYS.TXT").write_text(typed)
    return dosbox.run(DOSBOX, folder, "TYPER.EXE", "TESTHOST.EXE save", *commands, "C:\\TESTHOST.EXE check",
                      "C:\\TESTHOST.EXE screen", **options)


def left_clean(output):
    return output.count("ok ") == 4 and "FAILED" not in output


def test_music_on_the_card(assets, tmp_path):
    """The card gets what the driver writes, in order and in time."""
    (tmp_path / "c").mkdir()
    output = play_typed(game(tmp_path / "c", assets), "DX-CAPTURE /O /-D ISLE.EXE --original --keyboard",
                        typed=f"60 {TO_THE_MENU} 140 {END}", cycles=60000, seconds=60,
                        settings=("oplmode=opl3", f"captures={tmp_path / 'CAP'}"))
    assert left_clean(output)
    (made,) = (tmp_path / "CAP").iterdir()
    heard = dro.read(made)
    registers, expected, started = {}, [], None
    for write in tf.chip_writes(played("intro_keys", assets, tmp_path / "native") / "CHIP.BIN"):
        if write.chip != 0:
            continue
        if started is None and write.reg & 0xF0 == 0xB0 and write.value & 0x20:
            started = write.tick
        if started is not None and registers.get(write.reg, 0) != write.value:
            expected.append(((write.tick - started) * 1000 / 96, write.reg, write.value))
        registers[write.reg] = write.value
    beginning = [write[1:] for write in expected[:20]]  # after the registers as they were
    first = next(i for i in range(len(heard)) if [write[1:] for write in heard[i:i + 20]] == beginning)
    expected = [write for write in expected if write[0] < 10000]
    heard = heard[first:first + len(expected)]
    assert [write[1:] for write in heard] == [write[1:] for write in expected]
    assert expected[-1][0] > 9000  # ms: long enough to tell
    for (ms, *_), (right, *_) in zip(heard, expected):
        assert abs((ms - heard[0][0]) - right) < 15 + right / 100


@pytest.mark.parametrize("oplmode, option, speaker", [("none", "", True), ("opl3", "", False),
                                                      ("opl3", "--speaker", True)])
def test_speaker_without_a_card(assets, tmp_path, oplmode, option, speaker):
    output = play_typed(game(tmp_path, assets), f"ISLE.EXE --keyboard {option}", "TESTHOST.EXE heard", cycles=60000,
                        seconds=60, typed=f"60 {tap(A)} 100 {TO_THE_MENU} 20 {END}", settings=(f"oplmode={oplmode}",))
    assert left_clean(output)
    ticks = int(output.splitlines()[1])
    assert ticks > 50 if speaker else ticks == 0


@pytest.mark.parametrize("arguments, settings, message", [
    ("--fps x", (), "usage: isle"),
    ("--scale 2", (), "usage: isle"),
    ("--assets NOWHERE", (), "NOWHERE"),
    ("", ("machine=ega",), "needs a VGA display"),
    ("", ("memsize=3",), "memory"),
])
def test_says_what_is_wrong(assets, tmp_path, arguments, settings, message):
    output = play_typed(game(tmp_path, assets), f"ISLE.EXE {arguments}", "IF NOT ERRORLEVEL 1 ECHO no error code",
                        typed="1", cycles=60000, seconds=40, settings=settings)
    assert message in output and "no error code" not in output and "damaged" not in output


def test_four_megabytes_are_enough(assets, tmp_path):
    output = play_typed(game(tmp_path, assets), "ISLE.EXE --keyboard", "IF ERRORLEVEL 1 ECHO failed", cycles=60000,
                        seconds=60, typed=f"60 {TO_THE_MENU} 20 {END}", settings=("memsize=4", "oplmode=opl3"))
    assert output.startswith("Dragon Isles is loading...")
    assert left_clean(output) and "failed" not in output and "isle:" not in output


def hold(key):
    """On an island the original looks at the keys once a turn, and misses a shorter tap."""
    return f"x{key:02X} 3 x{key | 128:02X}"


def move_to(x, y):
    """To a place of the picture, by way of the corner."""
    return f"m-2000,-2000 2 m{2 * x},{2 * y} 3"


def click(x, y):
    return f"{move_to(x, y)} l 1 L"


ESC, LEFT, RIGHT, UP, B, O = 1, 75, 77, 72, 48, 24
NAME = f"{tap(A)} {tap(B)} {tap(ENTER)}"
SWITCHES = " ".join(f"{hold(key)} 9" for key in [63, 64, 65, 66, 67] * 2)  # F5 to F9
# From an island by the options, then the menu's last line.
GIVE_UP = f"{hold(O)} 15 {click(160, 143)} 15 {click(125, 106)} 80 {click(160, 161)}"
NEW_GAME = (f"{click(160, 113)} 40 {NAME} 15 {click(80, 90)} 15 {click(200, 150)} 15 {click(100, 210)} 60 {tap(A)} 70 "
            f"{tap(ESC)} 30")
LOAD_GAME = f"{click(160, 129)} 15 {click(160, 68)} 70 {tap(ESC)} 30"


def save_game(slot):
    return f"{hold(O)} 15 {click(150, 53)} 15 {click(160, 54 + 14 * slot)} 15 {NAME} 45"


def play_recorded(folder, option, typed, cycles=60000, seconds=100, settings=()):
    """The game with typed keys and mouse. It must end well and leave the card silent."""
    output = play_typed(folder, f"DX-CAPTURE /O /-D ISLE.EXE {option}", typed=typed, cycles=cycles, seconds=seconds,
                        settings=("oplmode=opl3", f"captures={folder / 'CAP'}", *settings))
    last = {}
    for made in sorted((folder / "CAP").glob("*.dro")):
        last.update({register: value for _, register, value in dro.read(made) if 0xB0 <= register <= 0xB8})
    assert last and [hex(register) for register, value in last.items() if value & 0x20] == []
    return output


TITLE_BYTES, OBJECT_BYTES = 21, 44
MONK = 19


def object_count(saved):
    return int.from_bytes(saved[TITLE_BYTES + 2:TITLE_BYTES + 4], "little")


def monks(saved):
    """The player's."""
    start = TITLE_BYTES + 4
    objects = [saved[at:at + OBJECT_BYTES] for at in range(start, start + object_count(saved) * OBJECT_BYTES, OBJECT_BYTES)]
    return sum(o[4] == 0 and o[5] == MONK for o in objects)


@pytest.fixture(scope="session")
def crowded(assets, tmp_path_factory):
    """A saved game with monasteries wherever the dragon may be at the start."""
    folder = tmp_path_factory.mktemp("crowded")
    buildings = "\n".join(f"3 N 28 0 {x} {y}" for x in range(20, 400, 44) for y in range(290, 600, 34))
    (folder / "SCRIPT.TXT").write_text(tf.compile_script(
        f"island 1\nrace 0\nseed 83\nmouse\nfast\npeaceful\n1 W 1\n{buildings}\n15 S money 0 5000\n15 C 150 53\n"
        "15 C 160 68\n15 W 33\n15 W 28\n15 D 24\n16 U 24\n40 E\n"))
    subprocess.run([built.program("isle_trace_main"), folder / "SCRIPT.TXT", assets, folder], check=True, timeout=60)
    saved = (folder / "SLOT1.SAV").read_bytes()
    assert object_count(saved) > 80
    return saved


@pytest.mark.parametrize("option", ["", "--original"])
def test_a_new_game_by_mouse(assets, tmp_path, option):
    output = play_recorded(game(tmp_path, assets), option,
                  f"mouse 60 {TO_THE_MENU} 40 {NEW_GAME} {SWITCHES} 30 {save_game(1)} {GIVE_UP}")
    assert output.startswith("Dragon Isles is loading...") and left_clean(output) and "isle:" not in output
    assert (tmp_path / "SLOT1.SAV").read_bytes()[:3] == b"\x02ab"


@pytest.mark.parametrize("option, pointer", [("", move_to(160, 100)), ("--original", "")])
def test_a_loaded_game_by_mouse(assets, crowded, tmp_path, option, pointer):
    """A click opens the monastery under the pointer and another one buys a monk. The game saved then is a good one."""
    (tmp_path / "SLOT1.SAV").write_bytes(crowded)
    output = play_recorded(game(tmp_path, assets), option,
                  f"mouse 60 {TO_THE_MENU} 40 {LOAD_GAME} {pointer} 10 l 2 L 20 {click(80, 135)} 20 {save_game(2)} {GIVE_UP}")
    assert left_clean(output) and "isle:" not in output
    saved = (tmp_path / "SLOT2.SAV").read_bytes()
    assert (monks(crowded), monks(saved)) == (0, 1)
    assert len(saved) == len(crowded) + (object_count(saved) - object_count(crowded)) * OBJECT_BYTES


def test_a_game_without_a_mouse(assets, tmp_path):
    """By keys, and in as little memory as it may have."""
    end = f"{tap(DOWN)} 6 " * 6 + f"{tap(ENTER)} 20 {tap(ENTER)} 80 {END}"  # the options' "quit", yes, the menu's end
    output = play_recorded(game(tmp_path, assets), "", f"60 {TO_THE_MENU} 40 {tap(ENTER)} 40 {NAME} 15 {tap(RIGHT)} 5 {tap(ENTER)} 15 "
                  f"{tap(ENTER)} 15 {tap(ENTER)} 60 {tap(A)} 70 {tap(ESC)} 30 x{RIGHT:02X} 30 x{RIGHT | 128:02X} 5 {hold(O)} 15 "
                  f"{end}", settings=("int33=false", "memsize=4"))
    assert left_clean(output) and "isle:" not in output


def test_a_slow_pc(assets, crowded, tmp_path):
    """The improved game is too slow at 8000, but it takes keys and clicks and ends."""
    (tmp_path / "SLOT1.SAV").write_bytes(crowded)
    typed = f"mouse 190 {SLOWLY} 60 {click(160, 129)} 30 {click(160, 68)} 120 {tap(ESC)} 60 {hold(O)} 40 "
    typed += f"{click(160, 143)} 40 {click(125, 106)} 160 {click(160, 161)}"
    output = play_recorded(game(tmp_path, assets), "", typed, cycles=8000, seconds=150)
    assert left_clean(output) and "isle:" not in output


def test_an_error_leaves_dos_as_it_was(assets, crowded, tmp_path):
    """An island that is full, where the ship then lands people."""
    objects = TITLE_BYTES + 4
    full = 500 - object_count(crowded)
    (tmp_path / "SLOT1.SAV").write_bytes(
        crowded[:TITLE_BYTES + 2] + (500).to_bytes(2, "little") + crowded[objects:objects + OBJECT_BYTES] * full
        + crowded[objects:])
    output = play_recorded(game(tmp_path, assets), "", f"mouse 60 {TO_THE_MENU} 40 {LOAD_GAME}")
    assert "Error #3" in output and left_clean(output)


def test_starts_from_another_folder(assets, tmp_path):
    (game(tmp_path, assets) / "OTHER").mkdir()
    output = play_typed(tmp_path, "CD OTHER", "..\\ISLE.EXE --keyboard", "CD \\", typed=f"60 {TO_THE_MENU} 40 {END}",
                        cycles=60000, seconds=50)
    assert left_clean(output) and "isle:" not in output


def test_extracts_when_the_art_is_missing(data, tmp_path):
    for name in ref.FILES:
        shutil.copyfile(data / name, tmp_path / name)
    shutil.copyfile(BUILT / "isle.exe", tmp_path / "ISLE.EXE")
    output = play_typed(tools(tmp_path, "testhost.exe", "typer.exe"), "ISLE.EXE --keyboard", cycles=60000, seconds=80,
                        typed=f"300 {TO_THE_MENU} 40 {END}", settings=("memsize=5",))
    assert left_clean(output) and "xtract" in output
    assert (tmp_path / "ASSETS" / "MANIFEST.JSN").is_file()


def test_says_that_the_art_is_missing(tmp_path):
    shutil.copyfile(BUILT / "isle.exe", tmp_path / "ISLE.EXE")
    output = play_typed(tools(tmp_path, "testhost.exe", "typer.exe"), "ISLE.EXE", typed="1", cycles=60000, seconds=40)
    assert "IMAGES.RSC" in output and "--assets" in output
