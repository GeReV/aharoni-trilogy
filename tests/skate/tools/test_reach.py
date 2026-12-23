"""The improved game's faster movement in the real levels: the skater gets to the same places as in the original, and
random keys do no harm."""

import re
import subprocess

import pytest

import built

LEVELS = range(1, 8)


def run(*arguments):
    return subprocess.run([str(built.program("skate_reach_tool")), *map(str, arguments)], capture_output=True, text=True, timeout=300)


@pytest.mark.parametrize("level", LEVELS)
def test_every_try_ends_where_the_originals_does(assets, level):
    result = run(assets, level)
    assert result.returncode == 0, result.stderr
    found = re.search(r"^level \d: (\d+) tries, (\d+) differ$", result.stdout, re.MULTILINE)
    assert int(found[1]) > 400
    assert found[2] == "0", result.stdout


@pytest.mark.parametrize("level", LEVELS)
def test_random_keys(assets, level):
    result = run("--random", assets, level, 5000, level * 77)
    assert result.returncode == 0, result.stderr
    assert result.stdout == f"level {level}: 5000 updates\n"


def test_usage():
    assert run("--help").returncode == 0
    assert run().returncode == 2
    assert run("assets", 8).returncode == 2
    assert run("no-such-folder", 1).returncode == 1
