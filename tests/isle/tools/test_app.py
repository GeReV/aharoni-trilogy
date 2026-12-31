"""How isle starts. What happens in the game itself is compared with the original in test_traces.py."""
import shutil
import subprocess

import pytest

import built
from conftest import QUIET

USAGE = "usage: isle [OPTION ...] [--assets DIR]"


def run(*args, cwd=None, program=None):
    return subprocess.run([str(program or built.program("isle")), *map(str, args)], cwd=cwd, capture_output=True,
                          text=True, timeout=60, env=QUIET)


def copy_game(folder):
    source = built.program("isle")
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, folder)
    for library in source.parent.glob("SDL3*.dll"):
        shutil.copy2(library, folder)
    return folder / source.name


def contents(folder):
    return {str(p.relative_to(folder)): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def test_without_art_says_where_it_looked(tmp_path):
    game = copy_game(tmp_path / "alone")
    result = run(program=game, cwd=tmp_path)
    assert result.returncode == 1
    assert str(game.parent) in result.stderr and "IMAGES.RSC" in result.stderr


def test_passes_over_another_games_art(tmp_path):
    game = copy_game(tmp_path / "build")
    for folder, manifest in ((tmp_path / "build/assets", '{"version": 1}'), (tmp_path / "assets", '{"game": "isle"}')):
        folder.mkdir()
        (folder / "manifest.jsn").write_text(manifest)
    (tmp_path / "elsewhere").mkdir()
    result = run(program=game, cwd=tmp_path / "elsewhere")
    assert result.returncode == 1
    assert "../assets/manifest.jsn" in result.stderr


def test_the_current_folder_comes_first(tmp_path):
    game = copy_game(tmp_path / "build")
    for folder in (tmp_path / "build/assets", tmp_path / "assets"):
        folder.mkdir()
        (folder / "manifest.jsn").write_text('{"game": "isle"}')
    result = run(program=game, cwd=tmp_path)
    assert result.returncode == 1
    assert result.stderr.startswith("isle: assets/manifest.jsn")


@pytest.mark.parametrize("size", [None, 0, 1000])
def test_songs_that_are_missing_or_cut_short_are_named(tmp_path, assets, size):
    copy = tmp_path / "assets"
    shutil.copytree(assets, copy)
    songs = (copy / "music.mbk").read_bytes()
    (copy / "music.mbk").unlink()
    if size is not None:
        (copy / "music.mbk").write_bytes(songs[:size])
    result = run("--assets", copy, cwd=tmp_path)
    assert result.returncode == 1
    assert "music.mbk" in result.stderr


@pytest.mark.parametrize("options", [[], ["--hebrew", "--speaker"], ["--keyboard"], ["--scale", "2"], ["--original"],
                                     ["--no-fixes"], ["--fps", "60"]])
def test_runs_with_good_art_and_writes_nothing_by_itself(tmp_path, assets, options):
    game = subprocess.Popen([str(built.program("isle")), *options, "--assets", str(assets)], cwd=tmp_path, env=QUIET,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    try:
        with pytest.raises(subprocess.TimeoutExpired):
            game.communicate(timeout=3)
    finally:
        game.kill()
        out, err = game.communicate(timeout=10)
    assert (out, err) == ("", "")
    assert list(tmp_path.iterdir()) == []


@pytest.mark.parametrize("args", [["--nonsense"], ["--assets"], ["--force"], ["3"], ["--hebrew", "yes"], ["--scale"],
                                  ["--scale", "0"], [""], ["--fps"], ["--fps", "9"], ["--fps", "501"],
                                  ["--fps", "60x"]])
def test_wrong_arguments_show_the_usage(args, tmp_path):
    result = run(*args, cwd=tmp_path)
    assert (result.returncode, result.stdout) == (2, "")
    assert USAGE in result.stderr


@pytest.mark.parametrize("args", [["--help"], ["--hebrew", "--help"], ["--extract", "--help"], ["--nonsense", "--help"]])
def test_help_anywhere(args, tmp_path):
    result = run(*args, cwd=tmp_path)
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith(USAGE)
    lines = result.stdout.splitlines()
    assert len(lines) <= 23 and max(map(len, lines)) < 80  # a DOS screen
    assert [word for word in ("--extract", "--force", "Space", "Enter", "slot1.sav", "score.dat", "--scale N", "F11",
                             "--original", "--no-fixes", "--fps N", "F5", "F6", "F7", "F8", "F9")
            if word not in result.stdout] == []


def test_extract_as_isle_view_does_it(data, assets, tmp_path):
    result = run("--extract", data, "--assets", tmp_path / "art")
    assert (result.returncode, result.stdout) == (0, f"isle: wrote {tmp_path / 'art'}\n")
    assert contents(tmp_path / "art") == contents(assets)
    assert run("--extract", data, "--assets", tmp_path / "art").returncode == 1
    assert run("--extract", data, "--assets", tmp_path / "art", "--force").returncode == 0


def test_extract_without_data_says_so(tmp_path):
    result = run("--extract", cwd=tmp_path)
    assert result.returncode == 1
    assert "isle: There is no IMAGES.RSC" in result.stderr
