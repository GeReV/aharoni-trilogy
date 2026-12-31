"""The game's music and effects as they are heard. How they sound is for the ear: isle_sound_tool writes WAV files."""
import array
import os
import subprocess
import wave
from concurrent.futures import ThreadPoolExecutor

import pytest

import built

TRACKS = [f"track{i}" for i in range(6)]
TUNES = [f"tune{i}" for i in (1, 2, 3)]
EFFECTS = ["00_shot", "01_magic", "04_dragon_beaten", "05_blow", "06_blow_building", "07_warning", "09_explosion",
           "10_collapse"]
NAMES = [*TRACKS, *TUNES, *EFFECTS, *(f"{name}_spk" for name in EFFECTS), "effects", "effects_spk", "mixed"]
RATE = 48000


def run_tool(*args):
    return subprocess.run([str(built.program("isle_sound_tool")), *map(str, args)], capture_output=True, text=True,
                          timeout=100)


@pytest.fixture(scope="module")
def levels(assets):
    """Name: peak, RMS, clipped samples."""
    result = run_tool("--levels", assets)
    assert result.returncode == 0, result.stderr
    rows = [line.split() for line in result.stdout.splitlines()]
    return {name: tuple(map(int, numbers)) for name, *numbers in rows}


def test_everything_is_heard(levels):
    assert sorted(levels) == sorted(NAMES)
    quiet = {"track2"}  # its instrument is: the original writes a level of 27, where 63 is silence
    assert [name for name in NAMES if levels[name][1] < (30 if name in quiet else 100)] == []


def test_the_volume(levels):
    assert [name for name, (_, _, clipped) in levels.items() if clipped] == []
    assert 4000 <= max(levels[name][0] for name in TRACKS) <= 30000


def samples(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, RATE)
        return array.array("h", w.readframes(w.getnframes()))


def test_files(assets, tmp_path):
    folders = [tmp_path / "a", tmp_path / "b"]
    for folder in folders:
        folder.mkdir()
    with ThreadPoolExecutor() as pool:  # side by side: each takes a while
        for result in pool.map(lambda folder: run_tool(assets, folder), folders):
            assert result.returncode == 0, result.stderr
    names = sorted(p.name for p in folders[0].iterdir())
    assert names == sorted(f"{name}.wav" for name in NAMES)
    assert all((folders[0] / n).read_bytes() == (folders[1] / n).read_bytes() for n in names)
    seconds = {name: len(samples(folders[0] / f"{name}.wav")) / RATE for name in [*TRACKS, *TUNES]}
    assert [name for name, length in seconds.items() if length == 60] == ["track0", "track1", "track5", "tune1"]
    assert 13 < seconds["track2"] < 14 and 37 < seconds["tune2"] < 39 and 52 < seconds["tune3"] < 54


def loudness(played, step=RATE // 10):
    """Of each tenth of a second."""
    return [(sum(x * x for x in played[i:i + step:7]) / (step // 7)) ** 0.5 for i in range(0, len(played) - step, step)]


def test_the_game_is_heard(assets, tmp_path):
    """The whole way: SDL's "disk" device writes down what the program plays from its start.
    The intro's song begins after 22 seconds, as in the original."""
    out = tmp_path / "played.raw"
    env = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "disk", "SDL_AUDIO_DISK_OUTPUT_FILE": str(out)}
    with pytest.raises(subprocess.TimeoutExpired):
        subprocess.run([str(built.program("isle")), "--assets", str(assets)], cwd=tmp_path, env=env, timeout=27)
    data = out.read_bytes()
    assert max(loudness(array.array("h", data[:len(data) // 4 * 4]))) > 200


def test_usage():
    assert run_tool("--help").returncode == 0
    assert run_tool().returncode == 2
    assert run_tool("--nonsense").returncode == 2
    assert run_tool("no-such-folder", "nowhere").returncode == 1
