"""How superkof starts. What happens in the game itself is compared in test_traces.py."""
import json
import os
import shutil
import subprocess

import pytest

import built

ENVIRONMENT = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}


def run_game(folder, *args):
    return subprocess.run([str(built.program("superkof")), *map(str, args)], cwd=folder, capture_output=True, text=True,
                          timeout=30, env=ENVIRONMENT)


def test_message_without_assets_says_where_it_looked(tmp_path):
    game = tmp_path / "alone" / built.program("superkof").name
    game.parent.mkdir()
    shutil.copy2(built.program("superkof"), game)
    for library in built.program("superkof").parent.glob("SDL3*.dll"):
        shutil.copy2(library, game.parent)
    result = subprocess.run([str(game)], cwd=tmp_path, capture_output=True, text=True, timeout=30, env=ENVIRONMENT)
    assert result.returncode == 1
    assert str(game.parent) in result.stderr
    assert "MONKEY.RSC" in result.stderr


@pytest.mark.parametrize("arguments", [["--fast"], ["--assets"], ["extra"], ["--fps"], ["--fps", "0"], ["--fps", "9"],
                                       ["--fps", "501"], ["--fps", "fast"], ["--fps", "60x"], ["--force"],
                                       ["--original", "--force"], ["--scale"], ["--scale", "0"],
                                       ["--scale", "2x"], ["--scale", "21"]])
def test_unknown_arguments_show_the_usage(tmp_path, arguments):
    result = run_game(tmp_path, *arguments)
    assert result.returncode == 2
    assert "usage: superkof [--original] [--fps N] [--assets DIR] [--extract [RSC] [--force]]" in result.stderr


@pytest.mark.parametrize("name", ["superkof", "superkof_view"])
def test_help_names_the_window_options(name):
    result = subprocess.run([str(built.program(name)), "--help"], capture_output=True, text=True, timeout=30)
    assert (result.returncode, result.stderr) == (0, "")
    assert [word for word in ["--scale N", "--fullscreen", "F11", "F12", "Alt+Enter"] if word not in result.stdout] == []


def test_extract_writes_beside_orig_and_says_where(tmp_path, rsc_path):
    (tmp_path / "orig").mkdir()
    shutil.copy2(rsc_path, tmp_path / "orig" / "MONKEY.RSC")
    result = run_game(tmp_path / "orig", "--extract", tmp_path / "orig" / "MONKEY.RSC")
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "assets" / "manifest.jsn").is_file()
    assert f"wrote {tmp_path / 'assets'}" in result.stdout


def test_extract_without_a_path_finds_lowercase_rsc(tmp_path, rsc_path):
    (tmp_path / "orig").mkdir()
    shutil.copy2(rsc_path, tmp_path / "orig" / "monkey.rsc")
    result = run_game(tmp_path, "--extract")
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "assets" / "manifest.jsn").is_file()


def test_extract_without_any_rsc_says_so(tmp_path):
    result = run_game(tmp_path, "--extract")
    assert result.returncode == 1
    assert "MONKEY.RSC" in result.stderr


def test_refuses_a_sprite_that_lost_a_frame(tmp_path, assets):
    copy = tmp_path / "assets"
    shutil.copytree(assets, copy)
    manifest = json.loads((copy / "manifest.jsn").read_text())
    manifest["sprites"][17]["frames"].pop()
    (copy / "manifest.jsn").write_text(json.dumps(manifest))
    result = run_game(tmp_path, "--assets", copy)
    assert result.returncode == 1
    assert "spr17" in result.stderr


@pytest.mark.parametrize("options", [[], ["--original"], ["--fps", "30"], ["--fps", "240"], ["--scale", "2"],
                                     ["--scale", "20", "--fullscreen"]])
def test_runs_until_it_is_closed(tmp_path, assets, options):
    game = subprocess.Popen([str(built.program("superkof")), *options, "--assets", str(assets)], cwd=tmp_path,
                            env=ENVIRONMENT, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
        if os.name == "posix":  # SDL turns the signal into the event that closing the window gives
            game.terminate()
            _, errors = game.communicate(timeout=10)
            assert (game.returncode, errors) == (0, "")
    finally:
        game.kill()
        game.communicate()


@pytest.mark.skipif(os.name != "posix", reason="only a signal can close a game without a window")
def test_runs_without_a_sound_device(tmp_path, assets):
    game = subprocess.Popen([str(built.program("superkof")), "--assets", str(assets)], cwd=tmp_path,
                            env={**ENVIRONMENT, "SDL_AUDIO_DRIVER": "none-such"}, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
        game.terminate()
        _, errors = game.communicate(timeout=10)
    finally:
        game.kill()
        game.communicate()
    assert game.returncode == 0
    assert errors.count("\n") == 1 and "no sound" in errors


def start_with_rsc_at(tmp_path, rsc_path, place):
    """A copy of the game in a fresh folder with MONKEY.RSC at PLACE, started there. Returns the running game."""
    folder = tmp_path / "fresh"
    (folder / place).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(rsc_path, folder / place)
    game = folder / built.program("superkof").name
    shutil.copy2(built.program("superkof"), game)
    for library in built.program("superkof").parent.glob("SDL3*.dll"):
        shutil.copy2(library, folder)
    return folder, subprocess.Popen([str(game)], cwd=folder, env=ENVIRONMENT, stdout=subprocess.PIPE,
                                    stderr=subprocess.PIPE, text=True)


@pytest.mark.parametrize("place", ["MONKEY.RSC", "orig/monkey.rsc"])
def test_extracts_when_the_art_is_missing(tmp_path, rsc_path, place):
    folder, game = start_with_rsc_at(tmp_path, rsc_path, place)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=5)
        assert (folder / "assets" / "manifest.jsn").is_file()
    finally:
        game.kill()
        output, errors = game.communicate(timeout=10)
    assert "Extracting the art from" in output, errors


@pytest.mark.parametrize("empty", [False, True])
def test_takes_back_the_art_of_an_interrupted_extraction(tmp_path, rsc_path, empty):
    """The old folder waits as assets.old, marked. The game must go on with it, not extract over the edits in it, nor
    stop with advice that would lose them."""
    folder = tmp_path / "fresh"
    folder.mkdir()
    assert run_game(tmp_path, "--extract", rsc_path, "--assets", folder / "assets").returncode == 0
    (folder / "assets").rename(folder / "assets.old")
    (folder / "assets.old" / "superkof.tmp").write_text("")
    (folder / "assets.old" / "mine.txt").write_text("mine")
    if empty:
        (folder / "assets").mkdir()
    _, game = start_with_rsc_at(tmp_path, rsc_path, "MONKEY.RSC")
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
    finally:
        game.kill()
        output, errors = game.communicate(timeout=10)
    assert "Extracting" not in output, errors
    assert (folder / "assets" / "mine.txt").read_text() == "mine"
    assert not (folder / "assets.old").exists()


def make_other_art(folder):
    folder.mkdir(parents=True)
    (folder / "manifest.jsn").write_text('{"version": 1, "game": "another"}')


def copy_game(folder):
    folder.mkdir(parents=True, exist_ok=True)
    source = built.program("superkof")
    for path in (source, *source.parent.glob("SDL3*.dll")):
        shutil.copy2(path, folder)
    return folder / source.name


def test_another_games_art_is_named(tmp_path):
    game = copy_game(tmp_path / "program")
    make_other_art(tmp_path / "program/assets")
    result = subprocess.run([str(game)], cwd=tmp_path, capture_output=True, text=True, timeout=30, env=ENVIRONMENT)
    assert result.returncode == 1
    assert "assets has the art of another game" in result.stderr and "no MONKEY.RSC" in result.stderr


def test_another_games_art_is_passed_over(tmp_path):
    """The next folder has art of ours, of before the name: it is taken, and what is wrong in it is told."""
    game = copy_game(tmp_path / "program")
    make_other_art(tmp_path / "program/assets")
    (tmp_path / "assets").mkdir()
    (tmp_path / "assets/manifest.jsn").write_text('{"version": 1}')
    (tmp_path / "elsewhere").mkdir()
    result = subprocess.run([str(game)], cwd=tmp_path / "elsewhere", capture_output=True, text=True, timeout=30,
                            env=ENVIRONMENT)
    assert result.returncode == 1
    assert "../assets/manifest.jsn: sprites" in result.stderr


def test_another_games_art_is_not_loaded(tmp_path):
    make_other_art(tmp_path / "theirs")
    result = run_game(tmp_path, "--assets", "theirs")
    assert result.returncode == 1
    assert "theirs/manifest.jsn: game" in result.stderr and "another game" in result.stderr


def test_force_leaves_another_games_art(tmp_path, rsc_path):
    make_other_art(tmp_path / "assets")
    result = run_game(tmp_path, "--extract", rsc_path, "--assets", "assets", "--force")
    assert result.returncode == 1 and "another game" in result.stderr
    assert [path.name for path in (tmp_path / "assets").iterdir()] == ["manifest.jsn"]
