"""The trace tools, and the C game compared with the original Pascal, update by update."""
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "skate"))
import trace_format as tf  # noqa: E402

TRACES = ROOT / "tests" / "skate" / "traces"
TOOLS = ROOT / "tools" / "skate"
sys.path.insert(0, str(ROOT / "tests" / "common"))
import built  # noqa: E402

# Scripts the C game cannot play yet, and why.
NOT_YET: dict[str, str] = {}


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


def write_trace(folder, records, dumps=(), chip=b"", planar=False):
    folder.mkdir()
    (folder / "STATE.BIN").write_bytes(b"".join(records))
    (folder / "PIX.BIN").write_bytes(b"".join(dumps))
    (folder / "CHIP.BIN").write_bytes(chip)
    return folder


def chip_write(tick, chip, reg, value):
    return tick.to_bytes(4, "little") + bytes([chip, reg]) + value.to_bytes(2, "little")


def test_fields_cover_the_record():
    at = 0
    for f in sorted(tf.fields(), key=lambda f: f.offset):
        assert f.offset == at, f"gap or overlap at {at} ({f.name})"
        at += f.size
    assert at == tf.RECORD_SIZE == 1 + 254 + 11212 + 4202 + 15


def test_compare_reports_first_difference(tmp_path):
    same = [record()] * 6
    ref = write_trace(tmp_path / "ref", [*same, record(**{"actors[31].x": -5}), record(game_level=2)], planar=True)
    ours = write_trace(tmp_path / "ours", [*same, record(**{"actors[31].x": 4}), record(game_level=3)])
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1
    assert "update 7" in result.stdout and "actors[31].x" in result.stdout
    assert "-5" in result.stdout and "game_level" not in result.stdout


def test_compare_names_a_map_cell(tmp_path):
    ref = write_trace(tmp_path / "ref", [record(map_h=100, **{"map[7216]": 5})])
    ours = write_trace(tmp_path / "ours", [record(map_h=100, **{"map[7216]": 4})])
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1
    assert "map[72][16]" in result.stdout


def test_compare_reports_a_chip_write(tmp_path):
    ref = write_trace(tmp_path / "ref", [record()], chip=chip_write(3, 0, 0xB0, 0x20) + chip_write(9, 0, 0xA0, 1))
    ours = write_trace(tmp_path / "ours", [record()], chip=chip_write(3, 0, 0xB0, 0x20) + chip_write(9, 0, 0xA0, 2))
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1
    assert "chip write 2" in result.stdout and "tick 9" in result.stdout


def test_compare_reports_a_pixel(tmp_path):
    ref = write_trace(tmp_path / "ref", [record()], [page_dump(1, (1, 17, 3, 9), planar=True)])
    ours = write_trace(tmp_path / "ours", [record()], [page_dump(1, (1, 17, 3, 8))])
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1
    assert "dump 1" in result.stdout and "page 1" in result.stdout and "x 17, y 3" in result.stdout


def test_compare_ignores_what_is_not_compared(tmp_path):
    ignored = {f.name: 1 for f in tf.fields() if not f.compared}
    assert {"tile_count", "pad_0ce9"} <= set(ignored)
    ref = write_trace(tmp_path / "ref", [record(**ignored)], [page_dump(planar=True)], chip_write(1, 0, 1, 1))
    ours = write_trace(tmp_path / "ours", [record()], [page_dump()], chip_write(1, 0, 1, 1))
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 0, result.stdout
    assert result.stdout.strip() == "same: 1 updates, 1 dumps, 1 chip writes"


def test_compare_notices_length(tmp_path):
    ref = write_trace(tmp_path / "ref", [record()] * 3)
    ours = write_trace(tmp_path / "ours", [record()] * 2)
    result = run_tool("trace_compare", ref, ours)
    assert result.returncode == 1 and "3" in result.stdout and "2" in result.stdout


def test_planar_pages():
    page = bytes((i * 7) % 251 for i in range(tf.PAGE_PIXELS))
    planar = tf.to_planar(page)
    assert planar[1 * tf.PLANE_BYTES + 5 * 80 + 2] == page[5 * 320 + 9]
    assert tf.from_planar(planar) == page


def test_scripts_compile():
    text = "seed 7\nsound speaker\nmute\ndetail 0\nlevel 3\nflag 4\nflag 9\nquiet\n# a comment\n" \
           "5 D 77\n5 W 28\n9 S score 70000\n9 S hp 31 3\n12 P\n20 E\n"
    lines = tf.compile_script(text).splitlines()
    assert lines[0] == "7 2 1 0 0 3 1 2 4 9"
    assert lines[1:] == ["5 D 77 0 0", "5 W 28 0 0", "9 S 3 70000 0", "9 S 5 31 3", "12 P 0 0 0", "20 E 0 0 0"]


@pytest.mark.parametrize("bad", ["sound piano\n1 E\n", "5 Q 1\n6 E\n", "5 D 1\n3 E\n", "1 D 1\n", "0 G 1 2\n1 E\n"])
def test_bad_scripts_are_refused(bad):
    with pytest.raises(ValueError):
        tf.compile_script(bad)


@pytest.mark.parametrize("name", ["trace_compare", "pascal_trace"])
def test_help(name):
    result = run_tool(name, "--help", timeout=60)
    assert (result.returncode, result.stderr) == (0, "")
    assert result.stdout.startswith("usage: ")
    result = run_tool(name, "--nonsense", timeout=60)
    assert result.returncode == 2 and result.stdout == "" and "usage: " in result.stderr


def reference_tools_missing():
    sys.path.insert(0, str(TOOLS))
    import decomp
    return decomp.missing()


@pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")
def test_reference_is_deterministic(tmp_path):
    runs = []
    for cycles in ("max", "20000"):
        out = tmp_path / cycles
        result = run_tool("pascal_trace", TRACES / "ride.txt", "--out", out, "--no-cache", "--cycles", cycles)
        assert result.returncode == 0, result.stderr
        runs.append([(out / name).read_bytes() for name in ("STATE.BIN", "PIX.BIN", "CHIP.BIN")])
    assert runs[0] == runs[1]
    records = tf.records(tmp_path / "max" / "STATE.BIN")
    fields = {f.name: f for f in tf.fields()}
    assert fields["game_level"].read(records[-1]) == 1
    assert fields["ply_x"].read(records[-1]) > fields["ply_x"].read(records[len(records) // 2]) > 0
    assert len(tf.dumps(tmp_path / "max" / "PIX.BIN", planar=True)) >= 6


def test_instruments_are_the_originals():
    import re
    sys.path.insert(0, str(TOOLS))
    import decomp
    source = decomp.DECOMP / "src" / "SOUND.PAS"
    if not source.exists():
        pytest.skip(f"{source} not found")
    original = re.findall(r"\(([\d, ]+)\),?\s*\{ \d+ \}", source.read_text(encoding="latin-1"))
    ours = re.findall(r"\{([\d, ]+)\}, /\* \d+ \*/", (ROOT / "src/common/adlib_instruments.c").read_text())
    assert len(original) == 152
    assert [r.replace(" ", "") for r in ours] == [r.replace(" ", "") for r in original]


@pytest.fixture(scope="session")
def original_assets(tmp_path_factory):
    """The art as skate_view extracts it from the original files, unedited."""
    sys.path.insert(0, str(TOOLS))
    import decomp
    folder = tmp_path_factory.mktemp("assets") / "assets"
    result = subprocess.run([built.program("skate_view"), "--extract", decomp.DATA, "--assets", folder],
                            capture_output=True, text=True, timeout=300)
    assert result.returncode == 0, result.stderr
    return folder


def compare_with_original(script, tmp_path, original_assets):
    """Plays the script on the original and on the C game, and checks that they did the same."""
    sys.path.insert(0, str(TOOLS))
    import decomp
    scores = decomp.data_file("HISCORES")
    ref, ours = tmp_path / "ref", tmp_path / "ours"
    ours.mkdir()
    compiled = tmp_path / "script.txt"
    compiled.write_text(tf.compile_script(script.read_text()))
    result = run_tool("pascal_trace", script, "--out", ref, "--scores", scores, timeout=900)
    assert result.returncode == 0, result.stderr
    result = subprocess.run([built.program("skate_trace_main"), compiled, original_assets, ours, scores],
                            capture_output=True, text=True, timeout=300)
    assert result.returncode == 0, result.stderr
    result = run_tool("trace_compare", ref, ours, timeout=300)
    assert result.returncode == 0, result.stdout + result.stderr
    saved = (ref / "HISCORES").read_bytes() if (ref / "HISCORES").exists() else scores.read_bytes()
    assert (ours / "HISCORES").read_bytes() == saved


@pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")
@pytest.mark.parametrize("script", sorted(p.name for p in TRACES.glob("*.txt")))
def test_trace_matches(script, tmp_path, original_assets):
    if script in NOT_YET:
        pytest.skip(f"the C game cannot play {NOT_YET[script]} yet")
    compare_with_original(TRACES / script, tmp_path, original_assets)


@pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")
@pytest.mark.parametrize("level", range(8))
def test_level_entry_matches(level, tmp_path, original_assets):
    """Each level as a game starts on it: its first two records and both pages, before any actor moves."""
    script = tmp_path / f"level{level}.txt"
    script.write_text(f"level {level}\nquiet\n2 P\n2 E\n")
    compare_with_original(script, tmp_path, original_assets)


@pytest.mark.skipif(not (ROOT / "build" / "assets" / "skate" / "manifest.jsn").exists(), reason="no extracted art")
@pytest.mark.parametrize("script", sorted(p.name for p in TRACES.glob("*.txt")))
def test_looking_ahead_changes_nothing(script, tmp_path):
    compiled = tmp_path / "script.txt"
    compiled.write_text(tf.compile_script((TRACES / script).read_text()))
    for name, options in (("plain", []), ("ahead", ["--ahead"])):
        (tmp_path / name).mkdir()
        result = subprocess.run([built.program("skate_trace_main"), *options, compiled,
                                 ROOT / "build" / "assets" / "skate", tmp_path / name],
                                capture_output=True, text=True, timeout=300)
        assert result.returncode == 0, result.stderr
    for name in ("STATE.BIN", "PIX.BIN", "CHIP.BIN", "HISCORES"):
        assert (tmp_path / "plain" / name).read_bytes() == (tmp_path / "ahead" / name).read_bytes(), name
