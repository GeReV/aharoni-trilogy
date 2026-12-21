"""Every program and script that takes arguments has --help."""
import subprocess
import sys
from pathlib import Path

import pytest

import built
from conftest import QUIET

ROOT = Path(__file__).resolve().parents[3]
OPTIONS = {
    "superkof": ["--original", "--fps", "--assets", "--extract", "--force"],
    "superkof_view": ["--assets", "LEVEL"],
    "superkof_dump_tool": ["image", "level"],
    "superkof_sound_tool": ["DIR", "--notes"],
    "superkof_trace_main": ["--smooth", "--quick", "--switch"],
    "tests/superkof/tools/make_fixture.py": ["OUTDIR"],
    "tools/superkof/trace_compare": ["REF_DIR", "C_DIR"],
}


def run(name, *args):
    command = [sys.executable, str(ROOT / name)] if "/" in name else [str(built.program(name))]
    return subprocess.run([*command, *args], capture_output=True, text=True, timeout=30, env=QUIET)


@pytest.mark.parametrize("name", OPTIONS)
def test_help(name):
    result = run(name, "--help")
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith("usage: ")
    assert [option for option in OPTIONS[name] if option not in result.stdout] == []


@pytest.mark.parametrize("name", OPTIONS)
def test_wrong_arguments_go_to_stderr(name):
    result = run(name, "--nonsense")
    assert (result.returncode, result.stdout) == (2, "")
    assert "usage: " in result.stderr
