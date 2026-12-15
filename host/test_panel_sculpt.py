#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise all four sculpt actions from the FM-1 panel."""
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image


def main(executable):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        test = folder / "sculpt.txt"
        test.write_text("""wait 710
listen
press GLO
wait 100
expect global_menu 0
wait 400
expect global_menu 5
release GLO
said RANDOMIZE DEPTH 50
turn PRESET 2
said MORPH TARGET A002
shot sculpt-a.png
tap OCT+
said MORPH TARGET B002
shot sculpt-b.png
tap PLAY
wait 50
turn K1 1
said MUTATE PLAY TO APPLY
tap PLAY
wait 50
turn K1 1
tap PLAY
said COMPARE A/B STORED B
tap PLAY
said COMPARE A/B EDIT A
turn K1 1
tap PLAY
turn K2 50
said MORPH AMOUNT 50
turn PRESET 1
said MORPH TARGET B003
tap OCT-
said MORPH TARGET A003
tap PLAY
tap HOME
turn PRESET 1
shot preset-a.png
tap OCT+
shot preset-b.png
tap HOME
tap GLO
turn SELECT -1
expect global_menu 4
""")
        run = subprocess.run([executable, test, folder], cwd=folder, capture_output=True, text=True)
        assert not run.returncode, run.stdout + run.stderr
        for bank in ("a", "b"):
            with Image.open(folder / f"sculpt-{bank}.png") as sculpt, Image.open(folder / f"preset-{bank}.png") as preset:
                assert sculpt.getpixel((11, 225)) == preset.getpixel((11, 225)), bank
    print("Panel Randomize, Mutate, A/B Compare, and Morph passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
