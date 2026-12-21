"""Super Kof's Pascal reconstruction, superkof-decomp, and the DOSBox-X that comes with it."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import dosbox  # noqa: E402

DECOMP = Path(os.environ.get("SUPERKOF_DECOMP") or ROOT.parent / "superkof-decomp").resolve()
DOSBOX = dosbox.find(DECOMP / "toolchain" / "dosbox-x" / "dosbox-x")


def run_dos(folder: Path, *commands: str, **options) -> str:
    """dosbox.run with this DOSBox-X."""
    return dosbox.run(DOSBOX, folder, *commands, **options)
