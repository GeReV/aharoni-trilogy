"""How skate starts. What happens in the game itself is compared with the original in test_traces.py; its keys are in
tests/skate/c/test_game_core.c."""
import shutil
import subprocess

import pytest

import built
from conftest import QUIET

USAGE = "usage: skate [--sound adlib|speaker] [--assets DIR]"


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


@pytest.mark.parametrize("sound", [[], ["--sound", "adlib"], ["--sound", "speaker"]])
def test_runs_with_good_art(tmp_path, assets, sound):
    keeps_running(tmp_path, *sound, "--assets", assets)


def test_keeps_its_scores_in_the_current_folder(tmp_path, assets):
    keeps_running(tmp_path, "--assets", assets)
    assert [path.name for path in tmp_path.iterdir()] in ([], ["hiscores"])


@pytest.mark.parametrize("args", [["--nonsense"], ["--sound", "piano"], ["--sound"], ["--assets"], ["--force"],
                                  ["level1"]])
def test_wrong_arguments_show_the_usage(args, tmp_path):
    result = run(*args, cwd=tmp_path)
    assert (result.returncode, result.stdout) == (2, "")
    assert USAGE in result.stderr


def test_help():
    result = run("--help")
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith(USAGE)
    assert [word for word in ["--sound", "--assets", "--extract", "--force", "Ins", "Z", "X", "hiscores"]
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
