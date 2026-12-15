#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare the firmware's RGB565 output and partial redraws with the panel goldens."""
from pathlib import Path
from struct import iter_unpack
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / "docs/design/gravitone_ui_assets/reference"
SIZE = 240


def panel(path):
    with Image.open(path) as img:
        assert img.size == (SIZE, SIZE)
        rgb = iter_unpack("BBB", img.convert("RGB").tobytes())
        return [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r, g, b in rgb]


def compare(actual, expected, diff):
    changes = [a != b for a, b in zip(panel(actual), panel(expected))]
    Image.frombytes("L", (SIZE, SIZE), bytes(255 * changed for changed in changes)).save(diff)
    print(f"{actual.name}: {sum(changes):,} differing RGB565 pixels")
    return sum(changes)


def main(folder):
    cases = (
        ("panel-reference", REFERENCE / "gravitone_mockup_240x240.png"),
        ("panel-percent", REFERENCE / "page_all_percent_240x240.png"),
        ("panel-enum", REFERENCE / "page_all_enum_240x240.png"),
        ("panel-partial", folder / "panel-full.png"),
        ("panel-enum-partial", folder / "panel-enum-full.png"),
    )
    differences = [compare(folder / f"{name}.png", expected, folder / f"{name}-diff.png")
                   for name, expected in cases]
    assert not any(differences), differences


if __name__ == "__main__":
    main(Path(sys.argv[1]))
