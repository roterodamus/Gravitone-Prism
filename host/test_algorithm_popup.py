#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the ALGORITHM modal palette and horizontal RGB565 meter."""
from pathlib import Path
import sys

from test_panel import SIZE, panel


def rgb(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def main(folder):
    palettes = ((242, 140, 40), (58, 120, 184), (63, 155, 74), (181, 83, 63))
    ghosts = ((213, 124, 37), (53, 107, 162), (57, 137, 67), (160, 74, 57))
    for label in ("bpm", "wheel", "wheel-empty", "wheel-half", "wheel-full",
                  "macro-1", "macro-2", "macro-3", "macro-4"):
        pixels = panel(folder / f"algorithm-{label}.png")
        macro = int(label[-1]) - 1 if label.startswith("macro-") else None
        paper = rgb(*palettes[macro]) if macro is not None else rgb(0, 0, 0)
        ink = rgb(26, 26, 26) if macro is not None else rgb(255, 255, 255)
        assert pixels[83 * SIZE + 25] == paper, label
        assert pixels[85 * SIZE + 27] == ink, label
        assert ink in pixels[91 * SIZE + 35:112 * SIZE + 205], label
        lit = rgb(17, 17, 17) if macro is not None else ink
        ghost = rgb(*ghosts[macro]) if macro is not None else rgb(65, 65, 65)
        filled = {"wheel": 3, "wheel-empty": 0, "wheel-half": 6, "wheel-full": 12,
                  "macro-1": 3, "macro-2": 3, "macro-3": 3, "macro-4": 3}.get(label)
        for i in range(12):
            x = 79 + 7 * i
            expected = paper if filled is None else lit if i < filled else ghost
            assert pixels[140 * SIZE + x:140 * SIZE + x + 5] == [expected] * 5, label
            if i < 11:
                assert pixels[140 * SIZE + x + 5] == paper, label
    before = panel(folder / "algorithm-before.png")
    dismissed = panel(folder / "algorithm-dismissed.png")
    assert before[82 * SIZE:158 * SIZE] == dismissed[82 * SIZE:158 * SIZE]
    print("ALGORITHM modal colors, inset borders, meters and dismissal passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
