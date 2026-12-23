"""The game's songs and effects as they are heard. How they sound is for the ear: skate_sound_tool writes WAV files."""
import array
import os
import subprocess
import wave
from concurrent.futures import ThreadPoolExecutor

import pytest

import built

SONGS = ["intro", "menu", *[f"level{i}" for i in range(8)], "flight", "tune"]
EFFECTS = ["fire", "hit", "points", "splash", "land", "flyer", "hurt", "killed", "key_l2", "key_l1", "blast", "boss",
           "energy", "wall", "item", "key_l3", "key_l5"]
NO_NOTE = {"killed", "key_l5"}  # the original only changes the instrument


def run_tool(*args):
    return subprocess.run([str(built.program("skate_sound_tool")), *map(str, args)], capture_output=True, text=True,
                          timeout=100)


@pytest.fixture(scope="module")
def levels(assets):
    """Name: peak, RMS, clipped samples."""
    result = run_tool("--levels", assets)
    assert result.returncode == 0, result.stderr
    rows = [line.split() for line in result.stdout.splitlines()]
    return {name: tuple(map(int, numbers)) for name, *numbers in rows}


def test_everything_is_heard(levels):
    adlib = [f"{i:02}_{name}" for i, name in enumerate(EFFECTS) if name not in NO_NOTE]
    speaker = [f"{i:02}_{name}_spk" for i, name in enumerate(EFFECTS)]
    quiet = [name for name in [*SONGS, *adlib, *speaker, "fade", "mixed", "effects", "effects_spk"]
             if levels[name][1] < 100]
    assert quiet == []
    assert all(levels[f"{i:02}_{name}"][1] == 0 for i, name in enumerate(EFFECTS) if name in NO_NOTE)


def test_the_volume(levels):
    assert [name for name, (_, _, clipped) in levels.items() if clipped] == []
    assert 12000 <= max(levels[name][0] for name in SONGS) <= 30000
    assert 0.5 <= levels["tune"][1] / levels["intro"][1] <= 2


def samples(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 48000)
        return array.array("h", w.readframes(w.getnframes()))


def rms(part):
    return (sum(x * x for x in part) / len(part)) ** 0.5


def test_files(assets, tmp_path):
    folders = [tmp_path / "a", tmp_path / "b"]
    for folder in folders:
        folder.mkdir()
    with ThreadPoolExecutor() as pool:  # side by side: each takes a while
        for result in pool.map(lambda folder: run_tool(assets, folder), folders):
            assert result.returncode == 0, result.stderr
    names = sorted(p.name for p in (tmp_path / "a").iterdir())
    assert len(names) == len(SONGS) + 2 * len(EFFECTS) + 4
    assert all((tmp_path / "a" / n).read_bytes() == (tmp_path / "b" / n).read_bytes() for n in names)
    fade = samples(tmp_path / "a" / "fade.wav")
    assert rms(fade[5 * 48000:10 * 48000]) > 100 > rms(fade[-48000:])


def test_the_game_is_heard(assets, tmp_path):
    """The whole way: SDL's "disk" device writes down what the program plays during the intro."""
    out = tmp_path / "played.raw"
    env = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "disk", "SDL_AUDIO_DISK_OUTPUT_FILE": str(out)}
    with pytest.raises(subprocess.TimeoutExpired):
        subprocess.run([str(built.program("skate")), "--assets", str(assets)], cwd=tmp_path, env=env, timeout=8)
    data = out.read_bytes()
    played = array.array("h", data[:len(data) // 4 * 4])
    second = [rms(played[i:i + 48000]) for i in range(0, len(played) - 48000, 48000)]
    assert len(second) >= 3
    assert max(second) > 100


def test_usage():
    assert run_tool("--help").returncode == 0
    assert run_tool().returncode == 2
    assert run_tool("--nonsense").returncode == 2
    assert run_tool("no-such-folder", "nowhere").returncode == 1
