"""What was built for DOS, run in DOSBox-X. `make isle-dos-test` runs this; other test runs skip it."""
import json
import os
import shutil
import sys
import time
from pathlib import Path

import pytest

import data_reference as ref

sys.path.insert(0, str(ref.ROOT / "tools"))
import dosbox  # noqa: E402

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
])
@pytest.mark.parametrize("cycles, wait", [(8000, 50), (60000, 40)])
def test_what_the_mouse_does(tmp_path, how, typed, expected, cycles, wait):
    """testhost asks only 10 times a second; still no click may be lost or come twice."""
    (tmp_path / "KEYS.TXT").write_text(f"mouse {wait} {typed}")
    output = dosbox.run(DOSBOX, tools(tmp_path, "testhost.exe", "typer.exe"), "TYPER.EXE", f"TESTHOST.EXE clicks {how}",
                        cycles=cycles, seconds=60)
    assert output.splitlines() == ["ok a program without a mouse does not call the driver", *expected]


def test_the_game_says_that_it_is_not_ready(tmp_path):
    shutil.copyfile(BUILT / "isle.exe", tmp_path / "ISLE.EXE")
    output = dosbox.run(DOSBOX, tmp_path, "ISLE.EXE", "IF ERRORLEVEL 1 ECHO failed", "ISLE.EXE --help", seconds=60)
    assert "failed" in output and "usage: isle [OPTION ...]" in output
