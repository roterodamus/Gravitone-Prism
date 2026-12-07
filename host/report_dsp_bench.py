#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Turn the diagnostic firmware's USB text report into per-operation measurements."""
import argparse
from pathlib import Path

NAMES = (
    "Loop and input", "Multiply-add", "Divide", "Float/int/float", "Square root",
    "Sine baseline", "Sine LUT", "Pitch ratio baseline", "Pitch ratio LUT",
    "Soft saturation baseline", "Cubic saturation", "Cutoff coefficient baseline", "Cutoff coefficient LUT",
    "Hard clip ADAA", "Hard clip 2x midpoint", "Three resonant ladders", "One shared resonant ladder",
    "Amp sustain", "Output limiter", "Extended envelope", "LFO control update", "Engine control preparation",
    *(f"Oscillator {name}" for name in (
        "sine", "triangle", "saw", "hybrid", "square", "pulse", "FM", "phase distortion", "fold", "sync",
        "white", "pink", "pink fast", "brown", "String", "Supersaw", "Formant", "Walker", "Morph", "Feedback")),
    *(f"Filter {name}" for name in ("Moog", "Polyvox", "Diode", "Biquad", "Sallen-Key", "Vowel", "Comb")),
    *(f"Distortion {name}" for name in ("Light", "Soft", "Middle", "Hard", "Digital", "Shaper", "Rectify",
                                        "Bits", "Rate", "Low pass", "High pass")),
    *(f"Effects {name}" for name in ("Chorus", "Phaser", "Delay", "Reverb", "Compressor", "All")),
)


PRIMITIVE_NAMES = (
    "int32 multiply-accumulate", "float multiply-accumulate", "int16 saturated add", "float clamped add",
    "int32 shift/or", "int32 counted loop", "int32 hardware rep", "Q15 linear four-pole ladder",
    "float linear four-pole ladder", "Q15 SVF", "float SVF", "normal multiply", "normal multiply and flush",
    "subnormal multiply", "subnormal multiply and flush",
)


def parse(path):
    rows = {}
    info = clock = None
    for line in path.read_text().splitlines():
        if line.startswith("GBENCH "):
            info = [int(x) for x in line.split()[1:]]
        elif line.startswith("GBR "):
            row, *results = (int(x) for x in line.split()[1:])
            if len(results) != 3 or row in rows:
                raise ValueError(f"Invalid or duplicate case {row}")
            rows[row] = results
        elif line.startswith("M5 CLK KHZ "):
            clock = int(line.split()[-1])
    if not info or not clock:
        raise ValueError("Benchmark header or CPU clock is missing")
    done, total, count, repeats = info
    if done != total or total not in (len(NAMES), len(PRIMITIVE_NAMES)) or set(rows) != set(range(total)):
        raise ValueError(f"Incomplete benchmark, got {len(rows)} of {total} cases")
    return rows, clock, count, repeats


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("report", type=Path)
    rows, clock, count, repeats = parse(cli.parse_args().report)
    print(f"{clock / 1000:g} MHz, {count} operations per pass, {repeats} passes per case.")
    print("| Primitive | Minimum | Median | Peak |")
    print("| --- | ---: | ---: | ---: |")
    for row, name in enumerate(PRIMITIVE_NAMES if len(rows) == len(PRIMITIVE_NAMES) else NAMES):
        values = " | ".join(f"{ticks * clock / (24000 * count):.2f}" if ticks >= 0 else "invalid" for ticks in rows[row])
        print(f"| {name} | {values} |")


if __name__ == "__main__":
    main()
