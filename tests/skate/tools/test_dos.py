"""What was built for DOS, run in DOSBox-X. `make skate-dos-test` runs this; other test runs skip it."""
import json
import os
import shutil
import struct
import subprocess
import sys
import time
import wave
from pathlib import Path

import pytest

import built
import data_reference as ref
import dro

sys.path.insert(0, str(ref.ROOT / "tools"))
import dosbox  # noqa: E402

sys.path.insert(0, str(ref.ROOT / "tools/skate"))
import trace_format as tf  # noqa: E402

TRACES = ref.ROOT / "tests/skate/traces"
SOME = ["intro", "level1", "level4_speaker", "menu"]
SCRIPTS = sorted(p.stem for p in TRACES.glob("*.txt")) if os.environ.get("SKATE_ALL_DOS") else SOME
BUILT = Path(os.environ.get("SKATE_DOS") or "")
DOSBOX = dosbox.find(ref.DECOMP / "toolchain/dosbox-x/dosbox-x")

pytestmark = [
    pytest.mark.skipif("SKATE_DOS" not in os.environ, reason="run it with `make skate-dos-test`"),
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
    shutil.copyfile(BUILT / "skview.exe", tmp_path / "SKVIEW.EXE")
    start = time.monotonic()
    output = dosbox.run(DOSBOX, tmp_path, "SKVIEW.EXE --extract C:\\DATA --assets C:\\ASSETS", cycles=8000, seconds=300)
    print(f"\nextracting took {time.monotonic() - start:.0f} s at 8000 cycles, with DOSBox-X's own start")
    assert output == "skate_view: wrote C:\\ASSETS"
    (made,) = [path for path in tmp_path.iterdir() if path.name.lower() == "assets"]
    expected, found = files(assets), files(made)
    assert sorted(found) == sorted(expected)
    assert [name for name in expected if found[name] != expected[name]] == []


def tools(folder, *names):
    """Puts the shared test programs there."""
    for name in names:
        shutil.copyfile(BUILT.parent / name, folder / name.upper())
    return folder


def all_ok(output, count):
    lines = output.splitlines()
    assert [line for line in lines if not line.startswith("ok ")] == []
    assert len(lines) == count


@pytest.mark.parametrize("cycles, slow, count", [(8000, "slow", 14), (60000, "", 16)])
def test_shows_pictures_of_240_lines(tmp_path, cycles, slow, count):
    output = dosbox.run(DOSBOX, tools(tmp_path, "testhost.exe"), "TESTHOST.EXE save", f"TESTHOST.EXE picture240 {slow}",
                        "TESTHOST.EXE check", cycles=cycles, seconds=60)
    all_ok(output, count)


@pytest.mark.parametrize("cycles, oplmode", [(8000, "opl3"), (25000, "none"), (60000, "opl2")])
def test_sound_drivers_run(tmp_path, cycles, oplmode):
    card = "nocard" if oplmode == "none" else "card"
    output = dosbox.run(DOSBOX, tools(tmp_path, "testdrv.exe"), f"TESTDRV.EXE {card}", cycles=cycles, seconds=60,
                        settings=(f"oplmode={oplmode}",))
    all_ok(output, 25)


@pytest.mark.parametrize("how", ["return", "abort", "error"])
def test_leaves_no_sound_driver_behind(tmp_path, how):
    output = dosbox.run(DOSBOX, tools(tmp_path, "testdrv.exe", "testhost.exe"), "TESTHOST.EXE save",
                        f"TESTDRV.EXE leave {how}", "TESTHOST.EXE check", cycles=25000, seconds=60)
    all_ok(output, 4)


def trace(script, assets, folder):
    """Plays a script natively; its files are then in folder/out."""
    (folder / "out").mkdir(parents=True)
    (folder / "SCRIPT.TXT").write_text(tf.compile_script((TRACES / f"{script}.txt").read_text()))
    result = subprocess.run([built.program("skate_trace_main"), folder / "SCRIPT.TXT", assets, folder / "out"],
                            capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    return folder / "out"


@pytest.mark.parametrize("script", SCRIPTS)
def test_plays_the_same_under_dos(script, assets, tmp_path):
    native = trace(script, assets, tmp_path / "native")
    c = tmp_path / "c"
    (c / "OUT").mkdir(parents=True)
    shutil.copytree(assets, c / "ASSETS")
    shutil.copyfile(BUILT / "trace.exe", c / "TRACE.EXE")
    shutil.copyfile(tmp_path / "native" / "SCRIPT.TXT", c / "SCRIPT.TXT")
    assert dosbox.run(DOSBOX, c, "TRACE.EXE SCRIPT.TXT ASSETS OUT") == ""
    for name in ("STATE.BIN", "PIX.BIN", "CHIP.BIN", "HISCORES"):
        assert (c / "OUT" / name).read_bytes() == (native / name).read_bytes(), name


def game(folder, assets):
    """A folder with the game and what the tests need, to be drive C."""
    shutil.copytree(assets, folder / "ASSETS")
    shutil.copyfile(BUILT / "skate.exe", folder / "SKATE.EXE")
    return tools(folder, "testhost.exe", "typer.exe")


def tap(key):
    return f"x{key:02X} x{key | 128:02X}"


ESC, ENTER, SPACE = 1, 28, 57
LEAVE = f"{tap(ESC)} 20 {tap(ENTER)}"  # in the menu, which Esc takes to "end"


def play_typed(folder, *commands, typed, **options):
    """Runs commands while typer.exe types: its numbers are waits in ticks. The last lines tell what is left behind."""
    (folder / "KEYS.TXT").write_text(typed)
    return dosbox.run(DOSBOX, folder, "TYPER.EXE", "TESTHOST.EXE save", *commands, "C:\\TESTHOST.EXE check",
                      "C:\\TESTHOST.EXE screen", **options)


def left_clean(output):
    return output.count("ok ") == 4 and "FAILED" not in output


def adlib_writes(folder, assets, typed):
    """What the original game writes to the card."""
    output = play_typed(game(folder, assets), "DX-CAPTURE /O /-D SKATE.EXE --original",
                        typed=typed, cycles=60000, seconds=60, settings=("oplmode=opl3", f"captures={folder / 'CAP'}"))
    assert left_clean(output)
    (made,) = (folder / "CAP").iterdir()
    return dro.read(made)


def test_music_on_the_card(assets, tmp_path):
    """The card gets what the driver writes, in order and in time."""
    (tmp_path / "c").mkdir()
    heard = adlib_writes(tmp_path / "c", assets, typed=f"280 {tap(SPACE)} 120 {LEAVE}")
    registers, expected, started = {}, [], None
    for write in tf.chip_writes(trace("intro", assets, tmp_path / "native") / "CHIP.BIN"):
        if write.chip != 0:
            continue
        if started is None and write.reg & 0xF0 == 0xB0 and write.value & 0x20:
            started = write.tick
        if started is not None and registers.get(write.reg, 0) != write.value:
            expected.append(((write.tick - started) * 1000 / 96, write.reg, write.value))
        registers[write.reg] = write.value
    beginning = [write[1:] for write in expected[:20]]  # after the registers as they were
    first = next(i for i in range(len(heard)) if [write[1:] for write in heard[i:i + 20]] == beginning)
    heard, expected = heard[first:first + 400], expected[:400]
    assert [write[1:] for write in heard] == [write[1:] for write in expected]
    assert expected[-1][0] > 8000  # ms: long enough to tell
    for (ms, *_), (right, *_) in zip(heard, expected):
        assert abs((ms - heard[0][0]) - right) < 15 + right / 100


@pytest.mark.parametrize("oplmode, option, speaker", [("none", "", True), ("opl3", "", False),
                                                      ("opl3", "--speaker", True)])
def test_speaker_without_a_card(assets, tmp_path, oplmode, option, speaker):
    output = play_typed(game(tmp_path, assets), f"SKATE.EXE {option}", "TESTHOST.EXE heard", cycles=60000, seconds=50,
                        typed=f"180 {tap(SPACE)} 100 {LEAVE}", settings=(f"oplmode={oplmode}",))
    assert left_clean(output)
    ticks = int(output.splitlines()[1])
    assert ticks > 50 if speaker else ticks == 0
