import os
import subprocess
import sys
from pathlib import Path

import pytest

sys.path[:0] = [str(Path(__file__).parent), str(Path(__file__).resolve().parents[2] / "common")]
import built  # noqa: E402
import data_reference  # noqa: E402

QUIET = {**os.environ, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}


def run_tool(*args, **options) -> subprocess.CompletedProcess:
    return subprocess.run([str(built.program("skate_dump_tool")), *map(str, args)], capture_output=True, timeout=120,
                          env=QUIET, **{"text": True, **options})


@pytest.fixture(scope="session")
def data() -> Path:
    """The folder with the player's own files."""
    if data_reference.missing():
        pytest.skip(data_reference.missing())
    return data_reference.DATA


@pytest.fixture(scope="session")
def assets(data, tmp_path_factory) -> Path:
    out = tmp_path_factory.mktemp("extracted") / "assets"
    result = run_tool("extract", data, out)
    assert result.returncode == 0, result.stderr
    return out
