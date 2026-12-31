"""The trace tools, and the C game compared with the original Pascal, step by step."""
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
TOOLS = ROOT / "tools" / "isle"
TRACES = ROOT / "tests" / "isle" / "traces"
sys.path.insert(0, str(TOOLS))
import built  # noqa: E402
import decomp  # noqa: E402
import trace_format as tf  # noqa: E402

# Scripts that go further than the C game does yet, and what is missing.
NOT_YET = {}


def run_tool(name, *args, timeout=600):
    return subprocess.run([sys.executable, str(TOOLS / name), *map(str, args)], capture_output=True, text=True,
                          timeout=timeout)


def record(**values):
    data = bytearray(tf.RECORD_SIZE)
    fields = {f.name: f for f in tf.fields()}
    for name, value in values.items():
        f = fields[name]
        data[f.offset:f.offset + f.size] = value.to_bytes(f.size, "little", signed=f.signed)
    return bytes(data)


def page_dump(shown=0, pixel=None, planar=False):
    """A dump of two blank pages; pixel = (page, x, y, colour) sets one."""
    pages = [bytearray(tf.PAGE_PIXELS), bytearray(tf.PAGE_PIXELS)]
    if pixel:
        page, x, y, colour = pixel
        pages[page][y * 320 + x] = colour
    body = b"".join(tf.to_planar(bytes(p)) if planar else bytes(p) for p in pages)
    return bytes([shown]) + body + bytes(768)


def call(step, number, a=0, b=0, c=0):
    return step.to_bytes(4, "little") + bytes([number, a, b, c])


def chip_write(tick, chip, reg, value):
    return tick.to_bytes(4, "little") + bytes([chip, reg]) + value.to_bytes(2, "little")


def write_trace(folder, records, dumps=(), calls=b"", files=None, chips=b""):
    folder.mkdir()
    (folder / "STATE.BIN").write_bytes(b"".join(records))
    (folder / "PIX.BIN").write_bytes(b"".join(dumps))
    (folder / "CALLS.BIN").write_bytes(calls)
    (folder / "CHIP.BIN").write_bytes(chips)
    for name, data in (files or {}).items():
        (folder / name).write_bytes(data)
    return folder


def compare(tmp_path, ref, ours):
    """Both are the arguments of write_trace. Returns the exit code and what was printed."""
    result = run_tool("trace_compare", write_trace(tmp_path / "ref", **ref), write_trace(tmp_path / "ours", **ours))
    return result.returncode, result.stdout


def test_fields_cover_the_record():
    at = 0
    for f in sorted(tf.fields(), key=lambda f: f.offset):
        assert f.offset == at, f"gap or overlap at {at} ({f.name})"
        at += f.size
    assert at == tf.RECORD_SIZE == 1 + 202 + 170 + 10 + 3 * 6000 + 22044 + 224 + 4 + 2 + 4 + 1 + 7 + 4
    assert len({f.name for f in tf.fields()}) == len(tf.fields())


def test_compare_reports_first_difference(tmp_path):
    same = [record()] * 6
    code, printed = compare(tmp_path, {"records": [*same, record(**{"objects[31].x": -5}), record(turn=2)]},
                            {"records": [*same, record(**{"objects[31].x": 4}), record(turn=3)]})
    assert code == 1
    assert "step 7" in printed and "objects[31].x" in printed and "-5" in printed and " turn:" not in printed


def test_compare_names_a_map_cell(tmp_path):
    ref, ours = (record(map_height=100, map_width=60, **{"map[5716]": n}) for n in (5, 4))
    code, printed = compare(tmp_path, {"records": [ref]}, {"records": [ours]})
    assert code == 1 and "map[57][16]" in printed


def test_compare_reports_a_pixel(tmp_path):
    code, printed = compare(tmp_path, {"records": [record()], "dumps": [page_dump(1, (1, 17, 3, 9), planar=True)]},
                            {"records": [record()], "dumps": [page_dump(1, (1, 17, 3, 8))]})
    assert code == 1 and "dump 1" in printed and "page 1" in printed and "x 17, y 3" in printed


def test_compare_reports_a_call(tmp_path):
    code, printed = compare(tmp_path, {"records": [record()], "calls": call(1, 0, 5) + call(1, 1, 4, 100)},
                            {"records": [record()], "calls": call(1, 0, 5) + call(1, 1, 4, 99)})
    assert code == 1 and "call 2" in printed and "PlayEffect" in printed


def test_compare_reports_a_chip_write(tmp_path):
    same = chip_write(3, 4, 0, 12429)
    code, printed = compare(tmp_path, {"records": [record()], "chips": same + chip_write(7, 0, 0xB0, 0x31)},
                            {"records": [record()], "chips": same + chip_write(7, 0, 0xB0, 0x20)})
    assert code == 1
    assert "chip write 2" in printed and "tick 7" in printed and "0xb0 = 0x31" in printed and "0xb0 = 0x20" in printed


def test_compare_notices_a_missing_chip_write(tmp_path):
    code, printed = compare(tmp_path, {"records": [record()], "chips": chip_write(1, 2, 0, 3)}, {"records": [record()]})
    assert code == 1 and "chip write counts differ" in printed


@pytest.mark.parametrize("ours", [{}, {"SLOT2.SAV": b"abd"}, {"SLOT2.SAV": b"abcd"}])
def test_compare_reports_a_file(tmp_path, ours):
    code, printed = compare(tmp_path, {"records": [record()], "files": {"SLOT2.SAV": b"abc"}},
                            {"records": [record()], "files": ours})
    assert code == 1 and "SLOT2.SAV" in printed


def test_compare_ignores_what_is_not_compared(tmp_path):
    ignored = {f.name: 1 for f in tf.fields() if not f.compared}
    assert {"last_tick", "unused[0]"} <= set(ignored)
    code, printed = compare(
        tmp_path, {"records": [record(**ignored)], "dumps": [page_dump(planar=True)], "calls": call(1, 0)},
        {"records": [record()], "dumps": [page_dump()], "calls": call(1, 0)})
    assert code == 0, printed
    assert printed.strip() == "same: 1 steps, 1 dumps, 1 calls, 0 chip writes"


def test_mask_covers_what_is_compared():
    mask = tf.compared_mask()
    assert len(mask) == tf.RECORD_SIZE
    for f in tf.fields():
        assert mask[f.offset:f.offset + f.size] == (b"\xff" if f.compared else b"\0") * f.size, f.name


def test_compare_notices_length(tmp_path):
    code, printed = compare(tmp_path, {"records": [record()] * 3}, {"records": [record()] * 2})
    assert code == 1 and "3" in printed and "2" in printed


def test_planar_pages():
    page = bytes((i * 7) % 251 for i in range(tf.PAGE_PIXELS))
    planar = tf.to_planar(page)
    assert planar[1 * tf.PLANE_BYTES + 5 * 80 + 2] == page[5 * 320 + 9]
    assert tf.from_planar(planar) == page


def test_scripts_compile():
    text = "seed 7\ncard speaker\nhebrew\nmouse\ndetail 1\nfast\nisland 3\nrace 2\nflag 4\npeaceful\n# a comment\n" \
           "5 D 77\n5 W 28\n6 C 100 6\n9 S money 0 70000\n9 S place 31 -3 7\n10 N 18 0 40 50\n12 P\n20 E\n"
    lines = tf.compile_script(text).splitlines()
    assert lines[0] == "7 1 1 1 1 1 0 3 2 4 0 1"
    assert lines[1:] == ["5 D 77 0 0 0", "5 W 28 0 0 0", "6 C 200 5 0 0", "9 S 1 0 70000 0", "9 S 7 31 -3 7",
                         "10 N 18 0 40 50", "12 P 0 0 0 0", "20 E 0 0 0 0"]
    assert tf.compile_script("1 E\n").splitlines()[0] == "1 0 0 0 3 0 0 0 1 0 0 0"


@pytest.mark.parametrize("bad, line", [("card piano\n1 E\n", 1), ("5 Q 1\n6 E\n", 1), ("5 D 1\n3 E\n", 2),
                                       ("# x\n1 D 101\n2 E\n", 2), ("1 S hp 3\n2 E\n", 1), ("1 N 41 0 1 1\n2 E\n", 1),
                                       ("island 11\n1 E\n", 1), ("1 S place 501 1 1\n2 E\n", 1),
                                       ("1 P\nseed 3\n2 E\n", 2)])
def test_script_errors_name_the_line(bad, line):
    with pytest.raises(ValueError, match=f"line {line}:"):
        tf.compile_script(bad)


def test_a_script_must_end():
    with pytest.raises(ValueError, match="ends with E"):
        tf.compile_script("1 D 1\n")


@pytest.mark.parametrize("name", ["trace_compare", "pascal_trace"])
def test_help(name):
    result = run_tool(name, "--help", timeout=60)
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith("usage: ")
    result = run_tool(name, "--nonsense", timeout=60)
    assert result.returncode == 2 and result.stdout == "" and "usage: " in result.stderr


def reference_tools_missing():
    import decomp
    return decomp.missing()


needs_reference = pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")


@needs_reference
def test_tracer_hides_no_name():
    """Pascal ignores case, and the scripted Kbd unit is used last: its settings must not hide another unit's names."""
    import decomp
    text = (TOOLS / "pascal_ref" / "KBD.PAS").read_text(encoding="latin-1").split("implementation")[0]
    added = re.findall(r"\w+", " ".join(re.findall(r"^  ([\w, ]+): (?:Byte|LongInt|file)", text, re.M)))
    assert {"Seed", "Peaceful"} <= set(added)
    for unit in ("LANG", "SOUND", "MOUSE", "VGA", "ENGINE", "SCREENS"):
        source = (decomp.DECOMP / "src" / f"{unit}.PAS").read_text(encoding="latin-1").split("implementation")[0]
        names = {n.lower() for n in re.findall(r"\b(\w+)\s*=\s*[-$\d]", source)}
        names |= {n.lower() for n in re.findall(r"^(?:procedure|function) (\w+)", source, re.M)}
        names |= {n.lower() for n in re.findall(r"^  (\w+)(?:, \w+)*:", source, re.M)}
        assert names & {n.lower() for n in added} == set(), unit


@needs_reference
def test_reference_is_deterministic(tmp_path):
    results = []
    for cycles in ("max", "20000"):
        out = tmp_path / cycles
        result = run_tool("pascal_trace", TRACES / "idle1.txt", "--out", out, "--no-cache", "--cycles", cycles)
        assert result.returncode == 0, result.stderr
        results.append([(out / name).read_bytes() for name in ("STATE.BIN", "PIX.BIN", "CALLS.BIN", "CHIP.BIN")])
    assert results[0] == results[1]
    last = tf.records(tmp_path / "max" / "STATE.BIN")[-1]
    fields = {f.name: f for f in tf.fields()}
    assert fields["island"].read(last) == 1
    assert fields["turn"].read(last) >= 500
    assert fields["sides[0].count[18]"].read(last) == 2
    assert len(tf.dumps(tmp_path / "max" / "PIX.BIN", planar=True)) >= 6


def score_table():
    """Ten results, made up; the names have the bytes of older ones behind them."""
    names = ["ANNA", "B", "CLEMENTINE", "DOV", "EVE THE BRAVE"[:12], "F F", "GIL", "HANNAH", "ISLE", "J"]
    rows = [(9000 - 850 * i).to_bytes(4, "little") + bytes([len(n)]) + n.encode().ljust(12, b"#")
            for i, n in enumerate(names)]
    return b"".join(rows)


START_FILES = {name: {"SCORE.DAT": score_table()} for name in ("menu_hebrew.txt", "win_all.txt", "lose.txt", "quit.txt")}
# Saved games of the original's players; the slots left out are the empty ones.
START_SLOTS = {"load_menu.txt": (1, 2, 3, 5), "load_play.txt": (4, 5)}


def start_files(script):
    files = dict(START_FILES.get(script, {}))
    for slot in START_SLOTS.get(script, ()):
        path = decomp.DECOMP / "orig" / f"SLOT{slot}.SAV"
        if not path.is_file():
            pytest.skip(f"{path} not found")
        files[path.name] = path.read_bytes()
    return files


def compare_with_original(script, tmp_path, assets, files=None):
    """Plays the script on the original and on the C game, and checks that they did the same."""
    ref, ours, start = tmp_path / "ref", tmp_path / "ours", tmp_path / "start"
    ours.mkdir()
    start.mkdir()
    for name, content in (files or {}).items():
        (start / name).write_bytes(content)
    compiled = tmp_path / "script.txt"
    compiled.write_text(tf.compile_script(script.read_text()))
    result = run_tool("pascal_trace", script, "--out", ref, "--files", start)
    assert result.returncode == 0, result.stderr
    result = subprocess.run([built.program("isle_trace_main"), compiled, assets, ours, start], capture_output=True,
                            text=True, timeout=300)
    assert result.returncode == 0, result.stderr
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 0, result.stdout + result.stderr
    shutil.rmtree(ref)  # pytest keeps a test's folder, and all of these together are gigabytes
    shutil.rmtree(ours)


@needs_reference
@pytest.mark.parametrize("script", sorted(p.name for p in TRACES.glob("*.txt")))
def test_trace_matches(script, tmp_path, assets):
    if script in NOT_YET:
        pytest.skip(f"the C game cannot play {NOT_YET[script]} yet")
    compare_with_original(TRACES / script, tmp_path, assets, start_files(script))


def test_after_the_last_island_the_game_ends(tmp_path, assets):
    """Only a cheat leads there, and the original looks for an island 11."""
    script = "island 10\nseed 1\n10 D 8\n11 U 8\n300 E\n"
    compiled = tmp_path / "script.txt"
    compiled.write_text(tf.compile_script(script))
    result = subprocess.run([built.program("isle_trace_main"), compiled, assets, tmp_path], capture_output=True, text=True,
                            timeout=60)
    assert result.returncode == 0, result.stderr
    records = tf.records(tmp_path / "STATE.BIN")
    assert len(records) < 30


def play(script, assets, out, *options):
    """Plays a script on the C game alone. Returns the folder with what it wrote."""
    out.mkdir()
    compiled, start = out / "script.txt", out / "start"
    compiled.write_text(tf.compile_script(script.read_text()))
    start.mkdir()
    for name, content in start_files(script.name).items():
        (start / name).write_bytes(content)
    result = subprocess.run([built.program("isle_trace_main"), *options, compiled, assets, out, start],
                            capture_output=True, text=True, timeout=300)
    assert result.returncode == 0, result.stderr
    return out


def assert_same_files(a, b, patterns):
    names = {p.name for folder in (a, b) for pattern in patterns for p in folder.glob(pattern)}
    assert "STATE.BIN" in names
    for name in sorted(names):
        assert (a / name).read_bytes() == (b / name).read_bytes(), name


@pytest.mark.parametrize("script", sorted(p.name for p in TRACES.glob("*.txt")))
def test_looking_ahead_changes_nothing(script, tmp_path, assets):
    plain = play(TRACES / script, assets, tmp_path / "plain")
    ahead = play(TRACES / script, assets, tmp_path / "ahead", "--ahead")
    assert_same_files(plain, ahead, ["*.BIN", "*.DAT", "*.SAV"])
    shutil.rmtree(plain)
    shutil.rmtree(ahead)


@pytest.mark.parametrize("script", sorted(p.name for p in TRACES.glob("*.txt")))
def test_the_improved_game_without_repairs_has_the_originals_rules(script, tmp_path, assets):
    plain = play(TRACES / script, assets, tmp_path / "plain")
    improved = play(TRACES / script, assets, tmp_path / "improved", "--improved")
    assert_same_files(plain, improved, ["STATE.BIN", "CALLS.BIN", "CHIP.BIN", "*.DAT", "*.SAV"])
    shutil.rmtree(plain)
    shutil.rmtree(improved)
