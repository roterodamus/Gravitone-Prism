#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare second-pass performance firmware with the released DSP."""
from pathlib import Path
import sys

from profile_m89 import load_patches
from test_perf_candidates import fields, out, run


def stress_routes():
    targets = ("CUTOFF", "OSC1_FINE", "OSC1_P1", "OSC1_LEVEL", "RESONANCE", "OSC1_WIDTH",
               "OSC2_FINE", "OSC1_P2")
    patch = {"OSC1_MODEL": "PULSE", "OSC2_LEVEL": 25}
    sources = ("VELOCITY", "LFO1", "KEY", "RANDOM", "PRESSURE", "LFO2", "MACRO1", "BEND", "CONSTANT", "ENV3")
    for n, source in enumerate(sources, 1):
        dest = fields[targets[(n - 1) % len(targets)]]["id"]
        patch.update({f"MOD{n}_SRC": source, f"MOD{n}_DEST": dest,
                      f"MOD{n}_AMT": 13 * (-1 if n % 2 else 1)})
    patch["MOD2_VIA"] = "VELOCITY"
    for macro in range(1, 5):
        patch[f"MACRO{macro}"] = macro * 19
        for send, target in enumerate(targets, 1):
            patch[f"MAC{macro}_{send}_DEST"] = fields[target]["id"]
            patch[f"MAC{macro}_{send}_AMT"] = (macro + send) * (-1 if send % 2 else 1)
    return patch


def check(name, baseline, stored):
    exe = out / name / "build/host/gravitone prism_host"
    cases = []
    if name in ("diode", "phaser-split", "adaa-cache", "next-combined"):
        cases.append(("D016", stored["D016"], 2, [{"F2_FM_AMT": -20},
            {"F2_MODE": 1, "F1_ENV": 0}, {"F2_MODE": 0, "CUTOFF": 65}]))
        cases.append(("D015", stored["D015"], 2, [{"DIST_TYPE": "SHAPER"}, {"DIST_MIX": 51}]))
    if name in ("osc-tiles", "next-combined"):
        for slot in ("C034", "C087"):
            cases.append((slot, stored[slot], 6, [{"OSC1_P2": 18}, {"OSC2_LEVEL": 43}]))
        cases.append(("3-saw", {f"OSC{k}_{key}": val for k in (1, 2, 3)
                               for key, val in (("MODEL", "SUPERSAW"), ("LEVEL", 45))}, 5, []))
    if name in ("shared-sends", "next-combined"):
        for slot in ("C113", "C115"):
            cases.append((slot, stored[slot], 2, [{"MACRO1": 80}, {"MACRO2": 41}]))
        cases.append(("42-sends", stress_routes(), 6, [{"MACRO1": 100}, {"MOD2_VIA": "CONSTANT"}]))
    if name in ("fade-resume", "next-combined"):
        cases.append(("fade", {"OSC1_MODEL": "SUPERSAW", "OSC1_P2": 100}, 8,
                      [{"OSC1_MODEL": "FORMANT"}, {"OSC1_MODEL": "SUPERSAW"}]))
    for slot, setup, notes, edits in cases:
        for rate in (0, 1):
            patch = setup | {"GLOBAL_RATE": rate}
            label = f"{name}-{slot}-{rate}"
            reference, _ = run(baseline, label + "-reference", patch, notes, edits)
            current, _ = run(exe, label + "-trial", patch, notes, edits)
            assert reference == current, (label, max(abs(x - y) for x, y in zip(reference, current)))
            if slot == "D016" and rate == 0 and name in ("phaser-split", "next-combined"):
                replay, _ = run(exe, label + "-replay", patch, notes, edits, fail="output")
                assert current == replay, label
            print(label, "bit-identical", flush=True)


if __name__ == "__main__":
    bank_directory = Path(sys.argv[2])
    check(sys.argv[1], Path(sys.argv[3]).resolve(), dict(load_patches(bank_directory, fields)))
