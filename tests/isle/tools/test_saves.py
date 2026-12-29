"""The saved games of the original's players, read and written again by the C game."""
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "tools" / "isle"), str(ROOT / "tests" / "common")]
import built  # noqa: E402
import decomp  # noqa: E402

SAVES = decomp.DECOMP / "orig"


@pytest.mark.skipif(not (SAVES / "SLOT1.SAV").is_file(), reason=f"no saved games in {SAVES}")
def test_the_originals_saved_games_come_back_the_same(tmp_path):
    result = subprocess.run([built.program("isle_test_saves"), tmp_path / "work", SAVES], capture_output=True, text=True,
                            timeout=300)
    assert result.returncode == 0, result.stdout + result.stderr
