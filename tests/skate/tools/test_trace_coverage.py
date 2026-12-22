"""The key scripts, taken together, reach every part of the original that a player can reach.

The test reads the original's records of all scripts (tools/skate/pascal_trace keeps them, so this is quick once the
scripts have been played) and fails with a list of what none of them reached.
"""
import struct
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
TOOLS = ROOT / "tools" / "skate"
TRACES = ROOT / "tests" / "skate" / "traces"
sys.path.insert(0, str(TOOLS))
import trace_format as tf  # noqa: E402

F = {f.name: f for f in tf.fields()}
ACTOR0 = F["actors[1].x"].offset
STRIDE = F["actors[2].x"].offset - ACTOR0
SLOTS = 150

# The kinds of types.h; 30 is never stored. Those that have hit points and die of them, the boss and the flyer included.
KINDS = set(range(1, 35)) - {30}
DYING_KINDS = {7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21, 22, 24}
KIND_BOMBER, KIND_PROTECTOR, KIND_BOSS = 11, 28, 18
FLYER, POSE_HELD = 0xA3, 0x2B
KEYS = {0x53: "key 1", 0x52: "key 2", 0x56: "key 3", 0x54: "key 5"}
ITEMS = {**KEYS, 0x7B: "blast 8", 0x7C: "blast 7"}
HIT_KILL, HIT_HURT = 1, 2
RES_WON, RES_GAME_OVER = 6, 7
EFFECTS = range(17)


def in_rect(x, y, x1, y1, x2, y2):
    """ply_InRect: the player's box, 24 wide and 62 high above the wheels."""
    return x <= x2 and x + 24 >= x1 and y >= y1 and y - 62 <= y2


# Where Enter shows each hint (item_UseSelected), the first by the patroller of level 1.
HINTS = {
    1: (1, lambda r, x, y: y == 295 and abs(actor(r, 31, "x") - x) <= 32),
    2: (1, lambda r, x, y: y == 123 and 1062 <= x <= 1128),
    3: (3, lambda r, x, y: in_rect(x, y, 320, 1120, 368, 1152)),
    4: (3, lambda r, x, y: in_rect(x, y, 1232, 288, 1280, 320)),
    5: (5, lambda r, x, y: in_rect(x, y, 2032, 928, 2080, 960)),
}


def actor(record, slot, name):
    f = F[f"actors[{slot}].{name}"]
    return f.read(record)


def kinds(record):
    first = F["actors[1].kind"].offset
    return record[first:first + SLOTS * STRIDE:STRIDE]


def sound_mode(script):
    for line in script.read_text().splitlines():
        words = line.split("#")[0].split()
        if words[:1] == ["sound"]:
            return words[1]
    return "adlib"


# The level registers of the second and the first operator of channels 0 to 7 (snd_AdlibApplyVolume), and the
# release registers snd_AdlibSilence sets to 0Fh.
OP2_LEVELS = [0x43, 0x44, 0x45, 0x4B, 0x4C, 0x4D, 0x53, 0x54]
OP1_LEVELS = [0x40, 0x41, 0x42, 0x48, 0x49, 0x4A, 0x50, 0x51]
SILENCE = list(range(0x80, 0x96))
FADE_STEPS = (0x80 - 50) // 2  # snd_FadeOutSong: 2 less each song step, from 128 until 50 or less


def faded(chip):
    """A song ended by fading out. Every snd_SetMasterVolume writes the level of each channel in turn (the first
    operator only when the channel is additive), and every snd_AdlibSilence ends with its run of release writes. A
    song's writes from one silence to the next hold its first volume, a volume for each step of a fade, and the
    silence's own volume 0: a fade that ran to its end and silenced the song leaves FADE_STEPS + 2. One the next
    song cuts short (as leaving the menu does) leaves fewer."""
    writes = [struct.unpack_from("<IBBH", chip, at) for at in range(0, len(chip), tf.CHIP_WRITE_SIZE)]
    writes = [(reg, value & 0xFF) for tick, which, reg, value in writes if which == 0]
    volumes = 0
    i = 0
    while i < len(writes):
        if writes[i:i + len(SILENCE)] == [(reg, 0x0F) for reg in SILENCE]:
            if volumes >= FADE_STEPS + 2:
                return True
            volumes = 0
            i += len(SILENCE)
            continue
        j = i
        for op2, op1 in zip(OP2_LEVELS, OP1_LEVELS):
            if j == len(writes) or writes[j][0] != op2:
                break
            j += 1
            if j < len(writes) and writes[j][0] == op1:
                j += 1
        else:
            volumes += 1
            i = j
            continue
        i += 1
    return False


class Coverage:
    def __init__(self):
        self.seen = set()

    def add(self, *what):
        self.seen.add(what)

    def take(self, script, records, chip):
        mode = sound_mode(script)
        if mode == "adlib" and faded(chip):
            self.add("fade")
        prev = None
        stalled = 0
        for r in records:
            self.take_record(r, mode)
            if prev is not None:
                stalled = stalled + 1 if F["frame_count"].read(r) == F["frame_count"].read(prev) else 0
                self.take_step(prev, r, stalled)
            prev = r

    def take_record(self, r, mode):
        get = lambda name: F[name].read(r)  # noqa: E731
        level = get("game_level")
        self.add("level", level)
        self.add("state", get("ply_state"))
        self.add("weapon", get("wpn_weapon"))
        self.add("detail", get("game_detail"))
        self.add("effect", mode, get("game_event"))
        self.add("result", get("result"))
        self.add("slots", sum(1 for k in kinds(r) if k))
        for slot, kind in enumerate(kinds(r), start=1):
            if kind:
                self.add("kind", kind)
            if kind == KIND_PROTECTOR:
                self.add("protector", actor(r, slot, "value"))
            if kind == KIND_BOSS and actor(r, slot, "state") == 4:
                self.add("dying", KIND_BOSS)
            if kind == KIND_BOMBER and actor(r, slot, "hp") <= 0 and actor(r, slot, "frame") >= 6:
                self.add("dying", KIND_BOMBER)
        if get("result") == RES_WON:
            self.add("dying", 24)
        if level == 4 and actor(r, 31, "sprite") == FLYER and get("actor_top") == 41:
            self.add("scene", "flight")
        elif level == 4 and get("ply_pose") == POSE_HELD and get("ply_x") > 4320:
            self.add("scene", "pick-up")

    def take_step(self, a, b, stalled):
        get_a = lambda name: F[name].read(a)  # noqa: E731
        get_b = lambda name: F[name].read(b)  # noqa: E731
        if get_b("game_level") == get_a("game_level") + 1 and get_a("game_level") > 0:
            self.add("result", 4)
        if get_b("ply_lives") < get_a("ply_lives"):
            self.add("result", 5)
        if stalled == 10 and get_b("place") == 0:
            for hint, (level, here) in HINTS.items():
                if get_b("game_level") == level and here(b, get_b("ply_x"), get_b("ply_y")):
                    self.add("hint", hint)
        self.take_deaths(a, b)
        self.take_items(a, b, get_a, get_b)

    def take_deaths(self, a, b):
        """A death turns the actor into another kind with its hit points spent, or frees it and leaves something
        (points, debris, a key) where it was. (A bomber, the boss and the flyer are seen dying in take_record.)"""
        before, after = kinds(a), kinds(b)
        if before == after:
            return
        born = [(actor(b, s, "x"), actor(b, s, "y")) for s, (k0, k1) in enumerate(zip(before, after), start=1)
                if k1 and k1 != k0]
        for slot, (k0, k1) in enumerate(zip(before, after), start=1):
            if k0 not in DYING_KINDS or k1 == k0:
                continue
            if k1 and actor(b, slot, "hp") <= 0:
                self.add("dying", k0)
            x, y = actor(a, slot, "x"), actor(a, slot, "y")
            if not k1 and any(abs(bx - x) <= 48 and abs(by - y) <= 48 for bx, by in born):
                self.add("dying", k0)

    def take_items(self, a, b, get_a, get_b):
        if get_a("ply_lives") != get_b("ply_lives") or get_a("game_level") != get_b("game_level"):
            return
        cursor = get_a("hud_cursor")
        item = get_a(f"hud_slot[{cursor}]")
        if cursor == 0 or item not in ITEMS:
            return
        if get_b(f"hud_slot[{cursor}]") == 0:
            self.add("item works", item)
        elif get_b("msg_timer") > get_a("msg_timer") and get_b(f"hud_slot[{cursor}]") == item:
            self.add("item fails", item)

    def missing(self):
        wanted = [("level", n) for n in range(8)]
        wanted += [("kind", k) for k in sorted(KINDS)]
        wanted += [("dying", k) for k in sorted(DYING_KINDS)]
        wanted += [("state", s) for s in range(11)]
        wanted += [("weapon", w) for w in range(1, 6)]
        wanted += [("item works", i) for i in ITEMS]
        wanted += [("item fails", i) for i in KEYS]
        wanted += [("protector", HIT_KILL), ("protector", HIT_HURT)]
        wanted += [("hint", h) for h in HINTS]
        wanted += [("scene", "pick-up"), ("scene", "flight")]
        wanted += [("result", r) for r in range(4, 8)]
        wanted += [("effect", mode, e) for mode in ("adlib", "speaker") for e in EFFECTS]
        wanted += [("detail", d) for d in range(3)]
        wanted += [("fade",)]
        return [w for w in wanted if w not in self.seen]


def reference_tools_missing():
    import decomp
    return decomp.missing()


@pytest.fixture(scope="module")
def coverage(tmp_path_factory):
    import decomp
    scores = decomp.data_file("HISCORES")
    result = Coverage()
    for script in sorted(TRACES.glob("*.txt")):
        out = tmp_path_factory.mktemp(script.stem)
        run = subprocess.run([sys.executable, str(TOOLS / "pascal_trace"), str(script), "--out", str(out),
                              "--scores", str(scores)], capture_output=True, text=True, timeout=900)
        assert run.returncode == 0, f"{script.name}: {run.stderr}"
        result.take(script, tf.records(out / "STATE.BIN"), (out / "CHIP.BIN").read_bytes())
    return result


def name(want):
    if want[0] in ("kind", "dying"):
        return f"{want[0]} {want[1]}"
    if want[0] in ("item works", "item fails"):
        return f"{ITEMS[want[1]]} {want[0].split()[1]}"
    return " ".join(map(str, want))


@pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")
def test_scripts_reach_everything(coverage):
    missing = coverage.missing()
    assert not missing, "no script reaches: " + ", ".join(map(name, missing))


@pytest.mark.skipif(bool(reference_tools_missing()), reason=f"no reference: {reference_tools_missing()}")
def test_report_the_most_actors_at_once(coverage):
    """All 150 slots are never in use at once in play: random enemies leave as fast as they come (8,000 updates
    standing on level 1 never use more than 16), so the most comes from a level's own actors and what they leave
    when they die. This says how many the scripts reach, and keeps it from falling far."""
    most = max(n for kind, *rest in coverage.seen if kind == "slots" for n in rest)
    print(f"most actor slots in use at once: {most} of {SLOTS}")
    assert most >= 75
