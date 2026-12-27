"""make_trace_script: the same arguments give the same script, and the script is one both games can play."""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / "tools" / "skate" / "make_trace_script"
sys.path.insert(0, str(ROOT / "tools" / "skate"))
import trace_format as tf  # noqa: E402


def run(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, TOOL, *args], capture_output=True, text=True, timeout=60)


def test_same_arguments_same_script():
    first = run("--seed", "5", "--level", "2", "--updates", "1000")
    assert first.returncode == 0, first.stderr
    assert run("--seed", "5", "--level", "2", "--updates", "1000").stdout == first.stdout
    assert run("--seed", "6", "--level", "2", "--updates", "1000").stdout != first.stdout


def test_script_compiles_and_has_its_parts():
    text = run("--seed", "1", "--level", "3", "--updates", "1000", "--detail", "0", "--speaker").stdout
    compiled = tf.compile_script(text).splitlines()
    assert compiled[0].split()[:7] == ["1", "2", "0", "0", "0", "3", "0"]  # seed, speaker, mute, detail, intro, level
    commands = [line.split() for line in compiled[1:]]
    assert commands[-1][:2] == ["1000", "E"]
    assert [c[0] for c in commands if c[1] == "P"] == [str(u) for u in range(200, 1000, 200)]
    assert sum(1 for c in commands if c[1] == "S") == 9  # energy, every 100 updates
    keys = {c[2] for c in commands if c[1] == "D"}
    assert {"77", "75", "82", "57", "28"} <= keys
    assert "1" not in keys  # never Esc


def test_help_and_usage():
    assert run("--help").returncode == 0
    assert run("--seed", "1").returncode == 2
    assert run("--seed", "1", "--level", "9", "--updates", "100").returncode == 2
