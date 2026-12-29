"""The made-up player: scripts that the trace runners take, the same for the same arguments."""
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / "tools" / "isle" / "make_trace_script"
sys.path.insert(0, str(TOOL.parent))
import trace_format as tf  # noqa: E402


def make(*args):
    return subprocess.run([sys.executable, str(TOOL), *map(str, args)], capture_output=True, text=True, timeout=60)


@pytest.mark.parametrize("extra", [(), ("--mouse",), ("--hebrew", "--speaker", "--race", 2)])
def test_a_script_is_good_and_can_be_made_again(extra):
    args = ("--seed", 5, "--island", 3, "--turns", 900, *extra)
    first = make(*args)
    assert first.returncode == 0, first.stderr
    assert make(*args).stdout == first.stdout
    lines = tf.compile_script(first.stdout).splitlines()
    assert lines[-1].split()[1] == "E" and 900 <= int(lines[-1].split()[0]) <= 1000
    letters = {line.split()[1] for line in lines[1:]}
    assert {"D", "U", "W", "N", "S", "P"} <= letters
    assert ("M" in letters) == ("--mouse" in extra)


def test_the_seed_changes_it():
    assert make("--seed", 1, "--island", 1, "--turns", 300).stdout != make("--seed", 2, "--island", 1, "--turns", 300).stdout


@pytest.mark.parametrize("args", [(), ("--seed", 1), ("--seed", 1, "--island", 11, "--turns", 5), ("--what",)])
def test_wrong_arguments(args):
    result = make(*args)
    assert result.returncode == 2 and "usage" in result.stderr and result.stdout == ""


def test_help():
    result = make("--help")
    assert result.returncode == 0 and "usage" in result.stdout.lower()
