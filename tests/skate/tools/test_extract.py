"""The extracted art against the decompilation's own decoder. Needs the player's files."""
import json
import re
import shutil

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
    assert (manifest["version"], manifest["game"]) == (1, "skate")
    assert [s["file"] for s in manifest["sheets"]] == [f"sprites/{name}.png" for name in ref.SHEETS]
    for name, sheet in zip(ref.SHEETS, manifest["sheets"]):
        picture, _ = ref.read_indexed(assets / sheet["file"])
        assert len(picture[0]) <= 320
        expected = ref.sprites(name)
        assert len(sheet["sprites"]) == len(expected)
        for number, (sprite, (dx, dy, rows)) in enumerate(zip(sheet["sprites"], expected)):
            where = f"{name} {number}"
            assert (sprite["dx"], sprite["dy"]) == (dx, dy), where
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
    assert [m["tiles"] for m in manifest["maps"]] == [f"tiles/{name}.png" for name in ref.MAPS]
    for name in ref.MAPS:
        picture, _ = ref.read_indexed(assets / f"tiles/{name}.png")
        tiles = ref.tile_map(name)[0]
        assert (len(picture[0]), len(picture)) == (256, (len(tiles) + 15) // 16 * 16)
        for number, rows in enumerate(tiles):
            assert ref.cut(picture, number % 16 * 16, number // 16 * 16, 16, 16) == rows, f"{name} {number}"


def test_attributes_and_maps_match(assets, manifest):
    for name, entry in zip(ref.MAPS, manifest["maps"]):
        _, attributes, width, height, cells = ref.tile_map(name)
        assert (entry["map"], entry["width"], entry["height"]) == (f"levels/{name}.txt", width, height)
        assert entry["attributes"] == attributes
        lines = [" ".join(f"{cells[x * height + y]:02x}" for x in range(width)) for y in range(height)]
        assert (assets / entry["map"]).read_bytes().decode() == "\n".join(lines) + "\n", name


def test_fonts_and_panel_match(assets, manifest):
    assert manifest["fonts"] == [{"file": "fonts/font0.png", "w": 8, "h": 8}, {"file": "fonts/font1.png", "w": 12, "h": 12}]
    for number, entry in enumerate(manifest["fonts"]):
        picture, _ = ref.read_indexed(assets / entry["file"])
        w, h = entry["w"], entry["h"]
        assert [ref.cut(picture, g % 16 * w, g // 16 * h, w, h) for g in range(ref.GLYPHS)] == ref.font(number)
    assert manifest["panel"] == "panel.png"
    assert ref.read_indexed(assets / "panel.png")[0] == ref.panel()


def test_songs_are_copies(data, assets):
    assert (assets / "song.mbk").read_bytes() == (data / "SONG.MBK").read_bytes()
    assert (assets / "speaker.mus").read_bytes() == (data / "SPEAKER.MUS").read_bytes()


def test_images_have_the_palette(assets):
    palettes = {str(p): ref.read_indexed(p)[1] for p in assets.rglob("*.png")}
    first = palettes[str(assets / "panel.png")]
    assert len(palettes) == 11 + 9 + 2 + 1
    assert len(first) == 256
    assert first[1] == (60, 60, 255)
    assert [path for path, palette in palettes.items() if palette != first] == []


def test_names_fit_dos_8_3(assets):
    names = [p.name for p in assets.rglob("*")]
    assert [n for n in names if not re.fullmatch(r"[a-z0-9]{1,8}(\.[a-z0-9]{1,3})?", n)] == []


def test_lower_case_data_names_work(data, assets, tmp_path):
    result = run_tool("extract", copy_data(data, tmp_path / "data", lower=True), tmp_path / "assets")
    assert result.returncode == 0, result.stderr
    assert contents(tmp_path / "assets") == contents(assets)


def test_a_missing_file_is_named(data, tmp_path):
    folder = copy_data(data, tmp_path / "data")
    (folder / "SONG.MBK").unlink()
    result = run_tool("extract", folder, tmp_path / "assets")
    assert result.returncode == 1
    assert "SONG.MBK" in result.stderr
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


@pytest.mark.parametrize("place", [".", "orig"])
def test_force_keeps_the_games_files(data, tmp_path, place):
    out = tmp_path / "assets"
    assert run_tool("extract", data, out).returncode == 0
    (out / place).mkdir(exist_ok=True)
    for name in ref.FILES[:3]:
        shutil.copyfile(data / name, out / place / name)
    for name in ref.FILES[3:]:
        shutil.copyfile(data / name, out / place / name.lower())
    before = contents(tmp_path)
    result = run_tool("extract", out / place, out, "--force")
    assert result.returncode == 1
    assert "the game's own files" in result.stderr
    assert contents(tmp_path) == before


def test_force_replaces_ours_only(data, assets, tmp_path):
    ours, other = tmp_path / "ours", tmp_path / "other"
    for folder, manifest in ((ours, '{"game": "skate"}'), (other, '{"version": 1}')):
        folder.mkdir()
        (folder / "manifest.jsn").write_text(manifest)
        (folder / "edited.png").write_text("mine")

    assert run_tool("extract", data, ours).returncode == 1
    assert (ours / "edited.png").exists()
    assert run_tool("extract", data, ours, "--force").returncode == 0
    assert contents(ours) == contents(assets)

    result = run_tool("extract", data, other, "--force")
    assert result.returncode == 1
    assert "another game" in result.stderr
    assert contents(other) == {"manifest.jsn": b'{"version": 1}', "edited.png": b"mine"}
    assert sorted(p.name for p in tmp_path.iterdir()) == ["other", "ours"]
