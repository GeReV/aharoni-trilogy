"""tools/check runs the suites side by side. Here it runs small stand-ins: what counts is that no failure is lost."""
import importlib.machinery
import importlib.util
import subprocess
import sys
import time
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
CHECK = ROOT / "tools/check"

pytestmark = pytest.mark.skipif(sys.platform == "win32", reason="tools/check is for Linux and macOS")


@pytest.fixture(scope="module")
def check():
    loader = importlib.machinery.SourceFileLoader("check", str(CHECK))
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader("check", loader))
    sys.modules["check"] = module  # dataclasses look it up
    loader.exec_module(module)
    return module


def python(code):
    return [sys.executable, "-c", code]


def run(check, tmp_path, *jobs, cores=4):
    return check.run_jobs([check.Job(name, command, **options) for name, command, options in jobs], cores, tmp_path)


def test_every_result_is_reported(check, tmp_path, capsys):
    good = run(check, tmp_path, ("good", python("print('3 passed in 1s')"), {}),
               ("bad", python("print('why it failed'); raise SystemExit(1)"), {}))
    out = capsys.readouterr().out
    assert good is False
    assert "3 passed in 1s" in out and "why it failed" in out and "FAILED" in out
    assert (tmp_path / "good.log").read_text() == "3 passed in 1s\n"


def test_all_good(check, tmp_path):
    assert run(check, tmp_path, ("a", python("pass"), {}), ("b", python("pass"), {})) is True


def test_a_job_that_hangs_is_stopped_with_its_children_and_fails(check, tmp_path, capsys):
    code = "import subprocess, sys; subprocess.run([sys.executable, '-c', 'import time; time.sleep(60)'])"
    begin = time.monotonic()
    assert run(check, tmp_path, ("slow", python(code), {"seconds": 1})) is False
    assert time.monotonic() - begin < 20
    assert "TIMED OUT" in capsys.readouterr().out


def test_a_program_that_is_not_there_fails(check, tmp_path):
    assert run(check, tmp_path, ("none", ["no-such-program-here"], {})) is False


def test_keeps_to_the_cores(check, tmp_path):
    """Two jobs of three cores never run together on four; one that wants more than there are still runs."""
    code = f"""
import pathlib, time
lock = pathlib.Path({str(tmp_path / 'busy')!r})
lock.mkdir()  # fails if the other one is running
time.sleep(0.3)
lock.rmdir()"""
    assert run(check, tmp_path, ("a", python(code), {"cores": 3}), ("b", python(code), {"cores": 3}),
               ("c", python(code), {"cores": 9})) is True


def test_a_job_leaves_no_files(check, tmp_path):
    """Else a full run fills the memory: "check all" did."""
    folders = [tmp_path / "files" / name for name in ("good", "bad", "slow")]
    code = "import pathlib, sys, time; p = pathlib.Path(sys.argv[1]); p.mkdir(parents=True); (p / 'x').touch(); "
    ends = ["", "sys.exit(1)", "time.sleep(60)"]
    run(check, tmp_path, *[(f.name, [*python(code + end), str(f)], {"seconds": 2, "scratch": f})
                           for f, end in zip(folders, ends)])
    assert [f for f in folders if f.exists()] == []


def test_small_jobs_run_together(check, tmp_path):
    begin = time.monotonic()
    assert run(check, tmp_path, *[(str(i), python("import time; time.sleep(1)"), {}) for i in range(4)]) is True
    assert time.monotonic() - begin < 3


def test_no_test_file_is_left_out(check):
    """Slow files get a job of their own; whatever a game adds must still run somewhere, and nothing twice."""
    for game in check.GAMES:
        ran = []
        for job in check.test_jobs([game], sanitized=False, cores=12, settings={}, scratch="X"):
            if "pytest" not in job.command:
                continue
            ignored = {a.split("=", 1)[1] for a in job.command if a.startswith("--ignore=")}
            for path in [a for a in job.command if a.startswith("tests/")]:
                files = [ROOT / path] if path.endswith(".py") else sorted((ROOT / path).glob("test_*.py"))
                ran += [str(f.relative_to(ROOT)) for f in files if str(f.relative_to(ROOT)) not in ignored]
        ran = [f for f in ran if not f.startswith("tests/common/")]
        there = [str(f.relative_to(ROOT)) for f in (ROOT / f"tests/{game}/tools").glob("test_*.py")]
        assert sorted(ran) == sorted(f for f in there if not f.endswith("test_dos.py"))


def test_the_games_are_those_of_the_makefile(check):
    line = next(li for li in (ROOT / "Makefile").read_text().splitlines() if li.startswith("GAMES := "))
    assert list(check.GAMES) == line.split()[2:]


def test_usage():
    good = subprocess.run([sys.executable, str(CHECK), "--help"], capture_output=True, text=True, timeout=30)
    assert (good.returncode, good.stderr) == (0, "") and good.stdout.startswith("usage: ")
    assert [w for w in ["native", "asan", "dos", "lint", "all", "--game", "--cores", "--list"] if w not in good.stdout] == []
    bad = subprocess.run([sys.executable, str(CHECK), "nonsense"], capture_output=True, text=True, timeout=30)
    assert (bad.returncode, bad.stdout) == (2, "") and "usage: " in bad.stderr
