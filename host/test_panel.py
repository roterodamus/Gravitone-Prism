#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the panel mockup geometry, partial updates and both parameter types."""
from pathlib import Path
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / "docs/gravitone_ui_assets/reference/gravitone_mockup_240x240.png"
FOLDER = Path(sys.argv[1])
SIZE = 240


def panel(path):
    with Image.open(path) as img:
        assert img.size == (SIZE, SIZE)
        data = iter(img.convert("RGB").tobytes())
        return [((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3) for r, g, b in zip(data, data, data)]


def rectangle(pixels, x, y, w, h):
    return [pixels[row*SIZE + col] for row in range(y, y+h) for col in range(x, x+w)]


def segments(pixels, column):
    x = 17 + 55 * column
    lit = 0
    for i in range(12):
        sample = rectangle(pixels, x, 217 - 7*i, 14, 5)
        lit += all(p == 0x1082 for p in sample)  # #111111 in RGB565
    return lit


reference = panel(REFERENCE)
mixed = panel(FOLDER / "panel-reference.png")
percent = panel(FOLDER / "panel-percent.png")
choices = panel(FOLDER / "panel-enum.png")
assert panel(FOLDER / "panel-full.png") == panel(FOLDER / "panel-partial.png")
assert [segments(mixed, i) for i in range(4)] == [2, 10, 8, 0]
assert [segments(percent, i) for i in range(4)] == [2, 10, 8, 12]
assert [segments(choices, i) for i in range(4)] == [0, 0, 0, 0]
for i in range(4):
    x = 10 + 55*i
    for y in (66, 229):
        assert rectangle(mixed, x, y, 55, 1) == rectangle(reference, x, y, 55, 1)
    if i < 3:
        box = (x + 7, 140, 14, 82)
        assert rectangle(mixed, *box) == rectangle(reference, *box)
for x, expected in [(206, 0x18c3), (212, 0x18c3), (218, 0xb5b4)]:
    assert rectangle(mixed, x, 8, 5, 7) == [expected] * 35
diff = [a != b for a, b in zip(mixed, reference)]
mask = Image.frombytes("L", (SIZE, SIZE), bytes(255 if changed else 0 for changed in diff))
mask.save(FOLDER / "panel-diff.png")
print(f"Parameter panel reference: {sum(diff):,} of {len(diff):,} RGB565 pixels differ. "
      "Column bounds, battery cells, segments and partial refresh passed.")
