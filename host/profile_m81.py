#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare M8.1's useful playing profiles through the host simulator."""
import argparse
import json
import os
from pathlib import Path
from statistics import median

from profile_m8 import ROOT, measure


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--single-core", action="store_true")
    args = parser.parse_args()
    exe = args.executable.resolve()
    os.chdir(exe.parent)
    schema = json.loads((ROOT / "web/params.json").read_text())["parameters"]
    fields = {p["key"]: p for p in schema}
    notes = range(48, 64)
    patches = {"Sine": {}}
    for name in ("SUPERSAW", "FORMANT", "STRING", "SAW"):
        patches[name] = {f"OSC{i}_{k}": value for i in range(1, 4)
                         for k, value in (("MODEL", name), ("LEVEL", 75))}
    patches["Coupled"] = patches.pop("SAW") | {"FM_2_1": 60, "FM_3_2": 45, "F2_MODEL": 3, "FILTER_ROUTE": 7}
    patches["Coupled + FX"] = patches["Coupled"] | {"F3_ENABLE": 1, "DIST_TYPE": 4,
                                                     "DIST_INTENSITY": 40, "REVERB_MIX": 45}
    print("Fixture | Full | Economy | Half-rate Economy (voices / ticks per block)")
    for name, patch in patches.items():
        row = []
        for half, economy in ((0, 0), (0, 1), (1, 1)):
            settings = patch | {"POLY": 6, "GLOBAL_CEILING": 10, "GLOBAL_RATE": half, "GLOBAL_QUALITY": economy}
            runs = [measure(exe, fields, settings, notes, False, args.single_core) for _ in range(5)]
            row.append(f"{int(median(r[1] for r in runs))} / {int(median(r[9] for r in runs))}")
        print(name + " | " + " | ".join(row))


if __name__ == "__main__":
    main()
