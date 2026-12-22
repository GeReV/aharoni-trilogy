"""The Skateboard Kid's Pascal reconstruction, skate-decomp, the DOSBox-X that comes with it, and the game's files."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import dosbox  # noqa: E402

DECOMP = Path(os.environ.get("SKATE_DECOMP") or ROOT.parent / "skate-decomp").resolve()
DATA = Path(os.environ.get("SKATE_DATA") or DECOMP / "orig").resolve()
DOSBOX = dosbox.find(DECOMP / "toolchain" / "dosbox-x" / "dosbox-x")
DATA_FILES = ("DATA1.RSC", "DATA2.RSC", "DATA3.RSC", "SONG.MBK", "SPEAKER.MUS")


def data_file(name: str) -> Path:
    """The player's file of that name, in upper or lower case."""
    for candidate in (DATA / name, DATA / name.lower()):
        if candidate.is_file():
            return candidate
    return DATA / name


def missing() -> str:
    """What is missing for reference traces, or "" if nothing is."""
    needed = [DECOMP / "src" / "SKATE.PAS", DECOMP / "scripts" / "pasbuild", DOSBOX,
              *(data_file(name) for name in DATA_FILES)]
    for path in needed:
        if not path.exists():
            return f"{path} not found (set SKATE_DECOMP and SKATE_DATA)"
    return ""


def run_dos(folder: Path, *commands: str, **options) -> str:
    """dosbox.run with this DOSBox-X."""
    return dosbox.run(DOSBOX, folder, *commands, **options)
