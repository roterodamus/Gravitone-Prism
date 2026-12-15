#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise all four sculpt actions from the FM-1 panel."""
from pathlib import Path
import subprocess
import sys
import tempfile


def main(executable):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        test = folder / "sculpt.txt"
        test.write_text("""wait 710
listen
tap GLO
turn SELECT -1
said RANDOMIZE DEPTH 50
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
tap PLAY
tap HOME
""")
        run = subprocess.run([executable, test, folder], cwd=folder, capture_output=True, text=True)
        assert not run.returncode, run.stdout + run.stderr
    print("Panel Randomize, Mutate, A/B Compare, and Morph passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
