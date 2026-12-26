"""What was built for DOS, run in DOSBox-X. `make skate-dos-test` runs this; other test runs skip it."""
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
