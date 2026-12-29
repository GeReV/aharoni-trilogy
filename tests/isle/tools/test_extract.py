"""The extracted art against the decompilation's own decoder. Needs the player's files."""
import json
import re
import shutil
import struct

import pytest

import data_reference as ref
from conftest import run_tool


@pytest.fixture(scope="module")
def manifest(assets):
    return json.loads((assets / "manifest.jsn").read_text())


def copy_data(data, folder, lower=False):
    folder.mkdir()
    for name in ref.FILES:
        shutil.copyfile(data / name, folder / (name.lower() if lower else name))
    return folder


def contents(folder):
    return {str(p.relative_to(folder)): p.read_bytes() for p in folder.rglob("*") if p.is_file()}


def test_every_sprite_matches(assets, manifest):
    assert (manifest["version"], manifest["game"]) == (1, "isle")
    assert [s["file"] for s in manifest["sheets"]] == [f"sprites/{name}.png" for name in ref.SHEETS]
    for name, sheet in zip(ref.SHEETS, manifest["sheets"]):
        picture, _ = ref.read_indexed(assets / sheet["file"])
        assert len(picture[0]) <= 320
        expected = ref.sprites(name)
        assert len(sheet["sprites"]) == len(expected)
        for number, (sprite, (dx, dy, rows)) in enumerate(zip(sheet["sprites"], expected)):
            where = f"{name} {number}"
            assert (sprite["dx"], sprite["dy"]) == (sprite["box_dx"], sprite["box_dy"]) == (dx, dy), where
            assert (sprite["w"], sprite["h"]) == (sprite["box_w"], sprite["box_h"]) == (len(rows[0]), len(rows)), where
            assert ref.cut(picture, sprite["x"], sprite["y"], sprite["w"], sprite["h"]) == rows, where


def test_sprites_do_not_touch(manifest):
    for sheet in manifest["sheets"]:
        used = set()
        for s in sheet["sprites"]:
            mine = {(x, y) for x in range(s["x"], s["x"] + s["w"]) for y in range(s["y"], s["y"] + s["h"])}
            around = {(x, y) for x in range(s["x"] - 2, s["x"] + s["w"] + 2)
                      for y in range(s["y"] - 2, s["y"] + s["h"] + 2)}
            assert not used & around, sheet["file"]
            used |= mine


def test_every_tile_matches(assets, manifest):
    tiles, table = ref.tiles()
    assert manifest["tiles"]["file"] == "tiles.png"
    assert [tuple(entry) for entry in manifest["tiles"]["table"]] == table
    assert len(tiles) == 219
    picture, _ = ref.read_indexed(assets / "tiles.png")
    assert (len(picture[0]), len(picture)) == (256, 14 * 16)
    for number, rows in enumerate(tiles):
        assert ref.cut(picture, number % 16 * 16, number // 16 * 16, 16, 16) == rows, number


def test_font_matches(assets, manifest):
    assert manifest["font"] == {"file": "font.png", "w": 8, "h": 8}
    picture, _ = ref.read_indexed(assets / "font.png")
    assert (len(picture[0]), len(picture)) == (128, 64)
    assert [ref.cut(picture, g % 16 * 8, g // 16 * 8, 8, 8) for g in range(128)] == ref.glyphs()


def object_bytes(o):
    """The 44 bytes of the original's record."""
    return struct.pack("<hhBbb4hBhhBbhh16sh", o["x"], o["y"], o["owner"], o["kind"], o["order"], *o["step"], *o["dest"],
                       o["mode"], o["image"], o["frame"], o["building"], o["facing"], o["full_hp"], o["hp"],
                       bytes.fromhex(o["extra"]), o["strength"])


def test_islands_match(assets, manifest):
    assert len(manifest["islands"]) == 10
    for number, entry in enumerate(manifest["islands"], 1):
        island = ref.island(number)
        assert entry == {"map": f"islands/island{number}.txt", "start": f"islands/island{number}.jsn",
                         "width": island.w, "height": island.h}
        lines = [" ".join(f"{island.cells[x * island.h + y]:02x}" for x in range(island.w)) for y in range(island.h)]
        assert (assets / entry["map"]).read_bytes().decode() == "\n".join(lines) + "\n", number

        text = (assets / entry["start"]).read_text()
        start = json.loads(text)
        assert [object_bytes(o) for o in start["objects"]] == [o.raw for o in island.objects], number
        assert start["sides"] == [{"grow_limit": s["grow_limit"], "home": [s["home_x"], s["home_y"]],
                                   "count": s["count"]} for s in island.sides]
        assert len(text.splitlines()) == len(island.objects) + 5  # each object and side has its line


def test_music_is_a_copy(data, assets):
    assert (assets / "music.mbk").read_bytes() == (data / "MUSIC.MBK").read_bytes()


def test_images_have_their_palette(assets):
    palettes = {str(p.relative_to(assets)): ref.read_indexed(p)[1] for p in assets.rglob("*.png")}
    screen = {"sprites/scenes.png", "sprites/title.png"}
    assert len(palettes) == 8 + 2
    assert ref.palette(True)[0x90] == (255, 255, 0) != ref.palette()[0x90]
    for name, palette in palettes.items():
        assert palette == ref.palette(name in screen), name


def test_names_fit_dos_8_3(assets):
    names = [p.name for p in assets.rglob("*")]
    assert [n for n in names if not re.fullmatch(r"[a-z0-9]{1,8}(\.[a-z0-9]{1,3})?", n)] == []


def test_lower_case_data_names_work(data, assets, tmp_path):
    result = run_tool("extract", copy_data(data, tmp_path / "data", lower=True), tmp_path / "assets")
    assert result.returncode == 0, result.stderr
    assert contents(tmp_path / "assets") == contents(assets)


def test_setup_and_exe_are_not_needed(data, assets, tmp_path):
    folder = copy_data(data, tmp_path / "data")
    assert sorted(p.name for p in folder.iterdir()) == sorted(ref.FILES)
    result = run_tool("extract", folder, tmp_path / "assets")
    assert (result.returncode, result.stderr) == (0, "")
    assert contents(tmp_path / "assets") == contents(assets)


def test_a_missing_file_is_named(data, tmp_path):
    folder = copy_data(data, tmp_path / "data")
    (folder / "MUSIC.MBK").unlink()
    result = run_tool("extract", folder, tmp_path / "assets")
    assert result.returncode == 1
    assert "MUSIC.MBK" in result.stderr
    assert [p.name for p in tmp_path.iterdir()] == ["data"]


@pytest.mark.parametrize("name", ref.FILES)
def test_a_changed_file_is_refused(data, tmp_path, name):
    path = copy_data(data, tmp_path / "data") / name
    changed = bytearray(path.read_bytes())
    changed[100] ^= 1
    path.write_bytes(changed)
    result = run_tool("extract", path.parent, tmp_path / "assets")
    assert result.returncode == 1
    assert "sha256" in result.stderr and name in result.stderr
    assert [p.name for p in tmp_path.iterdir()] == ["data"]


@pytest.mark.parametrize("lower", [False, True])
@pytest.mark.parametrize("place", [".", "orig"])
def test_force_keeps_the_games_files(data, tmp_path, place, lower):
    out = tmp_path / "assets"
    assert run_tool("extract", data, out).returncode == 0
    (out / place).mkdir(exist_ok=True)
    for name in ref.FILES:
        shutil.copyfile(data / name, out / place / (name.lower() if lower else name))
    before = contents(tmp_path)
    result = run_tool("extract", out / place, out, "--force")
    assert result.returncode == 1
    assert "the game's own files" in result.stderr
    assert contents(tmp_path) == before


def test_force_replaces_ours_only(data, assets, tmp_path):
    ours, other = tmp_path / "ours", tmp_path / "other"
    for folder, text in ((ours, '{"game": "isle"}'), (other, '{"game": "skate"}')):
        folder.mkdir()
        (folder / "manifest.jsn").write_text(text)
        (folder / "edited.png").write_text("mine")

    assert run_tool("extract", data, ours).returncode == 1
    assert (ours / "edited.png").exists()
    assert run_tool("extract", data, ours, "--force").returncode == 0
    assert contents(ours) == contents(assets)

    result = run_tool("extract", data, other, "--force")
    assert result.returncode == 1
    assert "another game" in result.stderr
    assert contents(other) == {"manifest.jsn": b'{"game": "skate"}', "edited.png": b"mine"}
    assert sorted(p.name for p in tmp_path.iterdir()) == ["other", "ours"]
