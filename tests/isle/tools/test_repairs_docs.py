"""Every repair of the improved game is told in both documents, by the number of its defect in the reconstruction."""
import re
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
REPAIRED = {1, 3, 4, 5, 6, 7, 8, 9, 11, 13, 14, 15, 16, 18, 24}


def section(name, title):
    """The text below a heading, up to the next one of its level or above."""
    text = (ROOT / "docs" / "isle" / name).read_text(encoding="utf-8")
    match = re.search(rf"^(#+) {re.escape(title)}\n(.*?)(?=^#{{1,2}} |\Z)", text, re.M | re.S)
    assert match, f"{name} has no section \"{title}\""
    return match[2]


def defects(text):
    """Of the rows of a table, whose first column is the defect's number."""
    numbers = [int(n) for n in re.findall(r"^\| (\d+) \|", text, re.M)]
    assert len(numbers) == len(set(numbers))
    return set(numbers)


def test_the_code_has_them():
    code = (ROOT / "src/isle/game/repairs.c").read_text(encoding="utf-8")
    assert {int(n) for n in re.findall(r"\[REPAIR_\w+\] = \{(\d+),", code)} == REPAIRED


@pytest.mark.xfail(strict=True, reason="the documents of the improved game are not written yet")
@pytest.mark.parametrize("name", ["README.md", "DEVIATIONS.md"])
def test_the_documents_have_them(name):
    assert defects(section(name, "Fixed in the improved game")) == REPAIRED
