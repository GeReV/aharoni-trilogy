"""How isle_view finds the art, or makes it. What it shows is in tests/isle/c/test_viewer.c."""
import json
import shutil
import subprocess
import time

import pytest

import built
import data_reference as ref
from conftest import QUIET

OURS, OTHER = '{"game": "isle"}', '{"version": 1}'


def run(viewer, *args, cwd=None):
    return subprocess.run([str(viewer), *map(str, args)], cwd=cwd, capture_output=True, text=True, timeout=60, env=QUIET)


@pytest.fixture
def project(tmp_path):
    (tmp_path / "project").mkdir()
    (tmp_path / "elsewhere").mkdir()
    return tmp_path / "project"


def copy_viewer(folder):
    source = built.program("isle_view")
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, folder)
    for library in source.parent.glob("SDL3*.dll"):
        shutil.copy2(library, folder)
    return folder / source.name


def make_assets(folder, manifest):
    folder.mkdir()
    (folder / "manifest.jsn").write_text(manifest)
    return folder


def copy_data(data, folder):
    folder.mkdir(exist_ok=True)
    for name in ref.FILES:
        shutil.copyfile(data / name, folder / name)


def contents(folder):
    return {str(p.relative_to(folder)): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def shows_after_extracting(viewer, assets):
    """It goes on running once the art is there."""
    game = subprocess.Popen([str(viewer)], cwd=viewer.parents[2] / "elsewhere", stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, text=True, env=QUIET)
    try:
        end = time.monotonic() + 30
        while not (assets / "manifest.jsn").is_file() and game.poll() is None and time.monotonic() < end:
            time.sleep(0.05)
        time.sleep(1)
        assert game.poll() is None, game.communicate()[1]
    finally:
        game.kill()
        game.communicate(timeout=10)
    assert json.loads((assets / "manifest.jsn").read_text())["game"] == "isle"


@pytest.mark.parametrize("manifest", [OURS, "broken"])
@pytest.mark.parametrize("place", [".", "build", "build/Release"])
def test_finds_assets_near_the_program(project, place, manifest):
    make_assets(project / "assets", manifest)
    result = run(copy_viewer(project / place), cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    assert "assets/manifest.jsn" in result.stderr
    assert "another game" not in result.stderr


def test_passes_over_another_games_assets(project):
    viewer = copy_viewer(project / "build")
    make_assets(project / "build/assets", OTHER)
    make_assets(project / "assets", OURS)
    result = run(viewer, cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    assert "../assets/manifest.jsn" in result.stderr


def test_says_that_the_assets_are_another_games(project):
    other = make_assets(project / "assets", OTHER)
    result = run(copy_viewer(project), cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    for part in (str(other), "another game", "--assets", "IMAGES.RSC"):
        assert part in result.stderr


def test_message_without_assets_says_where_it_looked(project):
    result = run(copy_viewer(project / "build"), cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    for part in ("current folder", str(project / "build"), "--assets", "IMAGES.RSC"):
        assert part in result.stderr
    assert "another game" not in result.stderr


def test_never_extracts_over_another_games_assets(project, data):
    other = make_assets(project / "assets", OTHER)
    copy_data(data, project)
    result = run(copy_viewer(project), cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    assert "another game" in result.stderr and str(other) in result.stderr
    assert contents(other) == {"manifest.jsn": OTHER.encode()}


@pytest.mark.parametrize("place", [".", "orig"])
def test_extracts_when_the_art_is_missing(project, data, place):
    copy_data(data, project / place)
    shows_after_extracting(copy_viewer(project / "build"), project / "assets")


@pytest.mark.parametrize("empty", [False, True])
def test_takes_back_the_art_of_an_interrupted_run(project, data, empty):
    """The old folder waits as assets.old, marked; without this the viewer would extract over the edits in it."""
    copy_data(data, project)
    old = make_assets(project / "assets.old", OURS)
    (old / "isle.tmp").write_text("")
    (old / "edited.png").write_text("mine")
    if empty:
        (project / "assets").mkdir()
    result = run(copy_viewer(project), cwd=project.parent / "elsewhere")
    assert result.returncode == 1
    assert "assets/manifest.jsn" in result.stderr and "--force" not in result.stderr
    assert (project / "assets/edited.png").read_text() == "mine"
    assert not old.exists()


def test_shows_every_island(assets):
    viewer = built.program("isle_view")
    games = [subprocess.Popen([str(viewer), "--assets", str(assets), str(number)], stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, text=True, env=QUIET) for number in range(1, 11)]
    time.sleep(1.5)
    states = [game.poll() for game in games]
    for game in games:
        game.kill()
        game.communicate(timeout=10)
    assert states == [None] * 10


def test_extract_option(data, assets, tmp_path):
    viewer = built.program("isle_view")
    result = run(viewer, "--extract", data, "--assets", tmp_path / "art")
    assert (result.returncode, result.stdout) == (0, f"isle_view: wrote {tmp_path / 'art'}\n")
    assert contents(tmp_path / "art") == contents(assets)
    assert run(viewer, "--extract", data, "--assets", tmp_path / "art").returncode == 1
    assert run(viewer, "--extract", data, "--assets", tmp_path / "art", "--force").returncode == 0


def test_extract_puts_the_art_beside_the_data(data, tmp_path):
    copy_data(data, tmp_path / "Orig")
    copy_data(data, tmp_path / "DATA")
    viewer = built.program("isle_view")
    assert run(viewer, "--extract", f"{tmp_path}/Orig/").returncode == 0
    assert run(viewer, "--extract", "DATA", cwd=tmp_path).returncode == 0
    assert (tmp_path / "assets/manifest.jsn").is_file() and (tmp_path / "DATA/assets/manifest.jsn").is_file()


@pytest.mark.parametrize("name", ["isle_view", "isle_dump_tool"])
def test_help(name):
    result = run(built.program(name), "--help")
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith("usage: ")
    options = ["--assets", "--extract", "--force", "ISLAND", "--scale N", "--fullscreen", "F11"] if name == "isle_view" else ["extract", "island", "glyph"]
    assert [option for option in options if option not in result.stdout] == []


@pytest.mark.parametrize("args", [["0"], ["11"], ["010"], ["--force"], ["--nonsense"], ["--assets"], ["1x"], [""]])
def test_wrong_arguments_go_to_stderr(args):
    result = run(built.program("isle_view"), *args)
    assert (result.returncode, result.stdout) == (2, "")
    assert "usage: " in result.stderr


@pytest.mark.parametrize("args, code", [(["--scale", "2"], 1), (["--fullscreen", "--scale", "20"], 1), (["--scale"], 2),
                                        (["--scale", "0"], 2), (["--scale", "2x"], 2), (["--scale", "21"], 2)])
def test_window_options(tmp_path, args, code):
    """1: it took them, and went on to miss the art. 2: usage."""
    result = run(built.program("isle_view"), "--assets", tmp_path / "none", *args)
    assert result.returncode == code
    assert ("usage: " in result.stderr) == (code == 2)
