"""Shared code knows no game, and no game knows another."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SHARED = {"common", "host"}
GAMES = {p.name for p in (ROOT / "src").iterdir() if p.is_dir()} - SHARED
SHARED_FOLDERS = [ROOT / "src/common", ROOT / "src/host", ROOT / "tests/common"]


def sources(*folders):
    return [p for folder in folders for p in sorted(folder.rglob("*")) if p.suffix in (".c", ".h")]


def games_included(path):
    """Includes start from src/ ("superkof/game/game.h") or from the root ("tests/superkof/c/fake_assets.h")."""
    names = re.findall(r'^\s*#\s*include\s+[<"]([^>"]+)[>"]', path.read_text(encoding="utf-8"), re.M)
    return {part for name in names for part in name.split("/")[:-1]} & GAMES


def test_there_are_games():
    assert "superkof" in GAMES


def test_shared_code_includes_no_game():
    assert [str(p) for p in sources(*SHARED_FOLDERS) if games_included(p)] == []


def test_no_game_includes_another():
    assert [str(p) for game in GAMES for p in sources(ROOT / "src" / game, ROOT / "tests" / game)
            if games_included(p) - {game}] == []


def test_shared_code_names_no_game():
    named = re.compile("|".join([*GAMES, "super kof", r"\w+\.rsc"]), re.I)
    shared = [*sources(ROOT / "src/common", ROOT / "src/host"), *sorted((ROOT / "tools").glob("*.py"))]
    lines = [f"{p}:{number}" for p in shared
             for number, line in enumerate(p.read_text(encoding="utf-8").splitlines(), 1)
             if named.search(line) and '/* "' not in line]  # host.h gives an example
    assert lines == []
