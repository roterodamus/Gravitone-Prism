#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Capture the four isolated M8 DSP trials and report TSC ticks and null residuals."""
from array import array
import math
import os
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory

from test_audio import fft

ROOT = Path(__file__).resolve().parents[1]
FLAGS = ("PRISM_M8_TILE_32=1", "PRISM_M8_FILTER_RAMP", "PRISM_M8_PM_2X", "PRISM_M8_HARD_2X")


def build(out, *flags):
    subprocess.run([os.environ.get("CC", "cc"), "-O2", "-ffp-contract=off", "-std=c11",
                    "-I", ROOT / "firmware/engine", "-I", ROOT / "third_party/fm1-base/include",
                    *(f"-D{name}" for name in flags), ROOT / "host/m8_trial_probe.c",
                    ROOT / "firmware/engine/synth.c", "-o", out], check=True)


def run(exe, case, *args):
    return subprocess.check_output([exe, str(case), *map(str, args)])


def db(amplitude):
    return 20 * math.log10(amplitude) if amplitude else float("-inf")


def alias_residual(exe, case, fundamental):
    signal = array("i", run(exe, case, "spectrum", fundamental))[::2]
    energy = [abs(x)**2 for x in fft(signal)[:2049]]
    other = sum(value for k, value in enumerate(energy) if k % fundamental)
    return 10 * math.log10(other / sum(energy[1:]))


def main():
    with TemporaryDirectory() as temporary:
        base = Path(temporary) / "base"
        trial = Path(temporary) / "trial"
        build(base)
        for case, flag in enumerate(FLAGS):
            build(trial, flag)
            native = [[], []]
            for _ in range(3):
                for runs, exe in zip(native, (base, trial)):
                    runs.append(list(map(float, run(exe, case).split())))
            timings = [tuple(round(median(stage), 2) for stage in zip(*runs)) for runs in native]
            a, b = (array("i", run(exe, case, "pcm")) for exe in (base, trial))
            assert len(a) == len(b)
            delta = [x - y for x, y in zip(a, b)]
            peak = db(max(map(abs, delta)) / 8388607)
            rms = db(math.sqrt(sum(x*x for x in delta) / len(delta)) / 8388607)
            print(flag, "voice/output/total", *timings, "peak/RMS dBFS", peak, rms, flush=True)
            if case == 0:
                assert a == b, "oscillator tile retiming changed PCM"
            if case >= 2:
                for fundamental in (173, 257, 359):
                    print("  off-harmonic dBc", fundamental,
                          *(round(alias_residual(exe, case, fundamental), 2) for exe in (base, trial)))


if __name__ == "__main__":
    main()
