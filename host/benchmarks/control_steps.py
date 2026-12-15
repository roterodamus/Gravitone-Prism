# SPDX-License-Identifier: GPL-3.0-only
"""Compare six-note block boundaries against the same renders at four updates."""
from array import array
from pathlib import Path
from statistics import median
from subprocess import run
from tempfile import TemporaryDirectory
import os

root = Path(__file__).resolve().parents[2]
with TemporaryDirectory() as tmp:
    builds = []
    for steps in (1, 4):
        exe = Path(tmp) / str(steps)
        run([os.getenv("CC", "cc"), "-std=c11", "-O2", "-ffp-contract=off",
             "-I", "firmware/engine", "-I", "third_party/fm1-base/include",
             f"-DPRISM_CONTROL_STEPS={steps}", str(Path(__file__).resolve().with_suffix(".c")), "firmware/engine/synth.c",
             "-o", exe], cwd=root, check=True)
        builds.append(exe)
    for mode, name in enumerate(("cutoff", "macro level", "member pressure level")):
        results = [[], []]
        for _ in range(3):
            for exe, rows in zip(builds, results):
                result = run([exe, str(mode)], capture_output=True, check=True)
                samples = array("i", result.stdout)[::2]
                assert len(samples) == 992 * 256 and any(samples)
                # Compare 256-frame boundaries and the three internal quarter points.
                jumps = [abs(samples[i]-samples[i-1]) for i in range(64, len(samples), 64)]
                rows.append([*map(float, result.stderr.split()), max(jumps)/8388608,
                             (sum(x*x for x in jumps)/len(jumps))**0.5/8388608])
        for steps, rows in zip((1, 4), results):
            print(name, steps, *[round(median(col), 6) for col in zip(*rows)])
