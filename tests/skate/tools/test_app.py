"""How skate starts. What happens in the game itself is compared with the original in test_traces.py; its keys are in
tests/skate/c/test_game_core.c."""
import json
import shutil
import subprocess

import pytest

import built
from conftest import QUIET

USAGE = "usage: skate [--original] [--fps N] [--speaker] [--assets DIR]"


def run(*args, cwd=None):
    return subprocess.run([str(built.program("skate")), *map(str, args)], cwd=cwd, capture_output=True, text=True,
                          timeout=60, env=QUIET)


def keeps_running(folder, *args):
    """The game is still running after 3 seconds, and says nothing."""
    game = subprocess.Popen([str(built.program("skate")), *map(str, args)], cwd=folder, env=QUIET,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
    finally:
        game.kill()
        out, err = game.communicate(timeout=10)
    assert (out, err) == ("", "")


def test_without_art_says_where_it_looked(tmp_path):
    game = tmp_path / "alone" / built.program("skate").name
    game.parent.mkdir()
    shutil.copy2(built.program("skate"), game)
    for library in built.program("skate").parent.glob("SDL3*.dll"):
        shutil.copy2(library, game.parent)
    result = subprocess.run([str(game)], cwd=tmp_path, capture_output=True, text=True, timeout=30, env=QUIET)
    assert result.returncode == 1
    assert str(game.parent) in result.stderr
    assert "DATA1.RSC" in result.stderr


def test_a_cut_song_bank_is_named(tmp_path, assets):
    copy = tmp_path / "assets"
    shutil.copytree(assets, copy)
    song = copy / "song.mbk"
    song.write_bytes(song.read_bytes()[:1000])
    result = run("--assets", copy, cwd=tmp_path)
    assert result.returncode == 1
    assert "song.mbk" in result.stderr


def edit_map(assets, copy, index, name, width, height):
    shutil.copytree(assets, copy)
    manifest = json.loads((copy / "manifest.jsn").read_text())
    manifest["maps"][index].update(width=width, height=height)
    (copy / "manifest.jsn").write_text(json.dumps(manifest))
    (copy / "levels" / name).write_text((" ".join(["00"] * width) + "\n") * height)


@pytest.mark.parametrize("index, name, called", [(4, "level4.txt", "level 4"), (8, "intro.txt", "the intro")])
def test_refuses_a_map_of_another_size(tmp_path, assets, index, name, called):
    """The rules write at fixed places of the maps: with another height they would land elsewhere, or past the map."""
    edit_map(assets, tmp_path / "assets", index, name, 100, 90)
    result = run("--assets", tmp_path / "assets", cwd=tmp_path)
    assert result.returncode == 1
    assert f"The map of {called} must be" in result.stderr


def test_refuses_a_tile_set_cut_short(tmp_path, assets):
    """The game puts tiles into the maps by number."""
    shutil.copytree(assets, tmp_path / "assets")
    manifest = json.loads((tmp_path / "assets/manifest.jsn").read_text())
    manifest["maps"][4]["attributes"].pop()
    (tmp_path / "assets/manifest.jsn").write_text(json.dumps(manifest))
    width = manifest["maps"][4]["width"]
    (tmp_path / "assets/levels/level4.txt").write_text((" ".join(["00"] * width) + "\n") * manifest["maps"][4]["height"])
    result = run("--assets", tmp_path / "assets", cwd=tmp_path)
    assert result.returncode == 1
    assert "level 4" in result.stderr and "tiles" in result.stderr


@pytest.mark.parametrize("sound", [[], ["--speaker"]])
def test_runs_with_good_art(tmp_path, assets, sound):
    keeps_running(tmp_path, *sound, "--assets", assets)


@pytest.mark.parametrize("options", [["--original"], ["--fps", "60"], ["--fps", "10"], ["--fps", "500"],
                                     ["--scale", "2"], ["--scale", "20", "--fullscreen"]])
def test_runs_with_options(tmp_path, assets, options):
    keeps_running(tmp_path, *options, "--assets", assets)


def test_keeps_its_scores_in_the_current_folder(tmp_path, assets):
    keeps_running(tmp_path, "--assets", assets)
    assert [path.name for path in tmp_path.iterdir()] in ([], ["hiscores"])


@pytest.mark.parametrize("args", [["--nonsense"], ["--sound", "speaker"], ["--speaker", "adlib"], ["--assets"], ["--force"],
                                  ["level1"], ["--fps"], ["--fps", "9"], ["--fps", "501"], ["--fps", "60x"],
                                  ["--fps", ""], ["--fps", "-30"], ["--scale"], ["--scale", "0"],
                                  ["--scale", "2x"], ["--scale", "21"]])
def test_wrong_arguments_show_the_usage(args, tmp_path):
    result = run(*args, cwd=tmp_path)
    assert (result.returncode, result.stdout) == (2, "")
    assert USAGE in result.stderr


def test_help():
    result = run("--help")
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith(USAGE)
    lines = result.stdout.splitlines()
    assert len(lines) <= 22 and max(map(len, lines)) < 80  # a DOS screen
    assert [word for word in ["--speaker", "--assets", "--extract", "--force", "--original", "--fps N", "F6", "F7", "F8", "F9",
                             "Ins", "Z", "X", "hiscores", "--scale N", "--fullscreen", "F11", "F12", "Alt+Enter"]
            if word not in result.stdout] == []


def test_extract_as_skate_view_does_it(data, assets, tmp_path):
    result = run("--extract", data, "--assets", tmp_path / "art")
    assert (result.returncode, result.stdout) == (0, f"skate: wrote {tmp_path / 'art'}\n")
    made = {str(p.relative_to(tmp_path / "art")): p.read_bytes() for p in (tmp_path / "art").rglob("*") if p.is_file()}
    original = {str(p.relative_to(assets)): p.read_bytes() for p in assets.rglob("*") if p.is_file()}
    assert made == original
    assert run("--extract", data, "--assets", tmp_path / "art").returncode == 1
    assert run("--extract", data, "--assets", tmp_path / "art", "--force").returncode == 0


def test_extract_without_data_says_so(tmp_path):
    result = run("--extract", cwd=tmp_path)
    assert result.returncode == 1
    assert "skate: There is no DATA1.RSC" in result.stderr
