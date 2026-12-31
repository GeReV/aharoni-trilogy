"""tools/package: what a player downloads."""
import re
import subprocess
import tarfile
import zipfile
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools/package"
SYSTEMS = {"linux-x64": ".tar.gz", "windows-x64": ".zip", "macos-universal": ".tar.gz", "dos": ".zip"}
PROGRAMS = {"superkof": ["superkof", "superkof_view"], "skate": ["skate", "skate_view"],
            "isle": ["isle", "isle_view"]}
DOWNLOADS = [(game, system) for game in PROGRAMS for system in SYSTEMS]


def program_names(game, system):
    names = PROGRAMS[game][:1] if system == "dos" else PROGRAMS[game]
    return [name + (".exe" if system in ("windows-x64", "dos") else "") for name in names]


def run(*arguments):
    return subprocess.run([TOOL, *map(str, arguments)], capture_output=True, text=True, timeout=60)


def contents(path):
    """{name: (bytes, whether it can be executed or None)}"""
    if path.suffix == ".zip":
        with zipfile.ZipFile(path) as file:
            assert file.testzip() is None
            return {name: (file.read(name), None) for name in file.namelist()}
    with tarfile.open(path) as file:
        return {m.name: (file.extractfile(m).read(), m.mode) for m in file.getmembers()}


@pytest.fixture(scope="module")
def built(tmp_path_factory):
    """Stand-ins for the programs of each system, with what else lies in a build folder."""
    root = tmp_path_factory.mktemp("built")
    for system in SYSTEMS:
        for game in PROGRAMS:
            folder = root / system / game if system == "dos" else root / system
            folder.mkdir(parents=True, exist_ok=True)
            for name in program_names(game, system):
                (folder / name).write_bytes(f"{system} {name}".encode())
            for junk in ("trace.exe", "MONKEY.RSC", "score.dat", "hiscores", "DATA1.RSC", "IMAGES.RSC", "GSMALL.FNT",
                         "MUSIC.MBK", "slot1.sav"):
                (folder / junk).write_text("junk")
            (folder / "assets").mkdir(exist_ok=True)
            (folder / "assets/manifest.jsn").write_text("{}")
    return root


@pytest.fixture(scope="module")
def downloads(built, tmp_path_factory):
    out = tmp_path_factory.mktemp("out") / "dist"
    for system in SYSTEMS:
        result = run(system, built / system, out)
        assert result.returncode == 0, result.stderr
    return out


def test_every_download_has_its_name(downloads):
    assert {p.name for p in downloads.iterdir()} == {f"{game}-{system}{SYSTEMS[system]}" for game, system in DOWNLOADS}


@pytest.mark.parametrize("game, system", DOWNLOADS)
def test_a_download_is_one_folder_with_exactly_these_files(downloads, game, system):
    files = contents(downloads / f"{game}-{system}{SYSTEMS[system]}")
    programs = program_names(game, system)
    assert sorted(files) == sorted(f"{game}/{name}" for name in [*programs, "README.md", "LICENSE", "LICENSES.txt"])
    for name, (data, mode) in files.items():
        is_program = Path(name).name in programs
        if is_program:
            assert data == f"{system} {Path(name).name}".encode()
        if mode is not None:
            assert mode == (0o755 if is_program else 0o644)


@pytest.mark.parametrize("game, system", DOWNLOADS)
def test_the_licences_of_what_is_inside_come_along(downloads, game, system):
    files = contents(downloads / f"{game}-{system}{SYSTEMS[system]}")
    text = files[f"{game}/LICENSES.txt"][0].decode()
    assert files[f"{game}/LICENSE"][0] == (ROOT / "LICENSE").read_bytes()
    expected = {"cjson": True, "emu8950": game != "superkof" and system != "dos", "dos32a": system == "dos",
                "sdl": system != "dos"}
    for part, is_inside in expected.items():
        licence = (ROOT / "third_party" / part / "LICENSE").read_text(encoding="utf-8").strip()
        assert (licence.replace("\r", "") in text.replace("\r", "")) == is_inside, part
    assert ('"This product uses DOS/32 Advanced DOS Extender technology."' in text) == (system == "dos")


def test_the_notices_are_those_of_the_sdl_we_build():
    """Another version of SDL may have other parts by others: look through its source before changing the notices."""
    version = re.search(r"SDL\.git GIT_TAG release-([\d.]+)", (ROOT / "CMakeLists.txt").read_text())[1]
    assert f"SDL {version}" in (ROOT / "third_party/sdl/LICENSE").read_text(encoding="utf-8").splitlines()[0]


@pytest.mark.parametrize("game", PROGRAMS)
def test_the_page_works_outside_the_repository(downloads, game):
    files = contents(downloads / f"{game}-linux-x64.tar.gz")
    page = files[f"{game}/README.md"][0].decode()
    links = re.findall(r"\]\(([^)]+)\)", page)
    assert links
    headings = {re.sub(r"[^a-z0-9 -]", "", line.lstrip("# ").lower()).replace(" ", "-")
                for line in page.splitlines() if line.startswith("#")}
    for link in links:
        if link.startswith("#"):
            assert link[1:] in headings, link
            continue
        assert link.startswith("https://") or f"{game}/{link}" in files, link
        ours = re.match(r"https://github\.com/GeReV/aharoni-trilogy/(?:blob|raw)/main/([^#]+)", link)
        if ours:
            assert (ROOT / ours[1]).is_file(), link


@pytest.mark.parametrize("game", PROGRAMS)
def test_the_page_is_for_a_player_with_a_download(downloads, game):
    """They have no build folder, and may well have more than one game."""
    page = contents(downloads / f"{game}-linux-x64.tar.gz")[f"{game}/README.md"][0].decode()
    assert "build/" not in page and "build\\" not in page
    assert all(program in page for program in PROGRAMS[game])
    assert "a folder of its own" in page


def test_one_game_alone(built, tmp_path):
    assert run("dos", built / "dos", tmp_path, "--game", "skate").returncode == 0
    assert [p.name for p in tmp_path.iterdir()] == ["skate-dos.zip"]


def test_a_missing_program_makes_nothing(built, tmp_path):
    programs = tmp_path / "programs"
    programs.mkdir()
    for name in ("superkof", "superkof_view", "skate", "isle", "isle_view"):
        (programs / name).write_text("x")
    result = run("linux-x64", programs, tmp_path / "out")
    assert result.returncode == 1
    assert "skate_view" in result.stderr and "Traceback" not in result.stderr
    assert not (tmp_path / "out").exists() or not list((tmp_path / "out").iterdir())


def test_usage(tmp_path):
    result = run("--help")
    assert result.returncode == 0 and "usage:" in result.stdout and result.stderr == ""
    for wrong in ([], ["amiga", tmp_path, tmp_path], ["dos", tmp_path, tmp_path, "--game", "pong"]):
        result = run(*wrong)
        assert result.returncode == 2 and "usage:" in result.stderr
