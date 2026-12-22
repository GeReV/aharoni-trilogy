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


def test_viewer_says_it_cannot_show_yet(assets, tmp_path):
    shutil.copytree(assets, tmp_path / "ASSETS")
    shutil.copyfile(BUILT / "skview.exe", tmp_path / "SKVIEW.EXE")
    shutil.copyfile(BUILT.parent / "testhost.exe", tmp_path / "TESTHOST.EXE")
    output = dosbox.run(DOSBOX, tmp_path, "SKVIEW.EXE --assets C:\\ASSETS", "IF NOT ERRORLEVEL 1 ECHO no error code",
                        "TESTHOST.EXE screen", seconds=120)  # errors go to the screen, not into the file
    assert "The Skateboard Kid cannot show its picture under DOS yet." in output
    assert "no error code" not in output


def test_game_says_it_cannot_show_yet(assets, tmp_path):
    shutil.copytree(assets, tmp_path / "ASSETS")
    shutil.copyfile(BUILT / "skate.exe", tmp_path / "SKATE.EXE")
    shutil.copyfile(BUILT.parent / "testhost.exe", tmp_path / "TESTHOST.EXE")
    output = dosbox.run(DOSBOX, tmp_path, "SKATE.EXE --assets C:\\ASSETS", "IF NOT ERRORLEVEL 1 ECHO no error code",
                        "TESTHOST.EXE screen", seconds=120)
    assert "The Skateboard Kid cannot show its picture under DOS yet." in output
    assert "no error code" not in output
