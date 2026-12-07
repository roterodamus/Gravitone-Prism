#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise Safe's calibrated voice limits and their live fallbacks."""
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from test_companion import ROOT
from fm1_companion import INST, PARAMS, PQ_SET


def main(executable):
    fields = {p["key"]: p for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}

    def params(settings):
        for key, value in settings.items():
            field = fields[key]
            if isinstance(value, str):
                value = field["min"] + field["enum"].index(value)
            packet = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, field["id"], value))
            yield "sysex " + packet.hex()
        yield "wait 50"

    base = {"GLOBAL_GUARD": "SAFE", "GLOBAL_CEILING": "8", "POLY": 32, "SUSTAIN": 100,
            "GLOBAL_CPU2_FX": "INLINE", "GLOBAL_FX_PERF": "FULL", "GLOBAL_ADAA": "REFERENCE"}
    patches = [
        ("sine", 20, {}),
        ("triangle", 14, {"OSC1_MODEL": "TRI"}),
        ("pulse-sub", 12, {"OSC1_MODEL": "PULSE", "SUB_LEVEL": 18, "RESONANCE": 9}),
        ("keytracked-saw", 10, {"OSC1_MODEL": "SAW", "F1_KEY": 22, "F1_ENV": 46, "RESONANCE": 23}),
        ("stack", 8, {"OSC1_MODEL": "SAW", "OSC2_MODEL": "SAW BLEND", "OSC2_LEVEL": 40,
                      "F1_ENV": 32, "RESONANCE": 17}),
    ]

    def notes(first, count):
        return [f"midi USB 90 {note:02x} 60" for note in range(first, first + count)]

    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        for name, cap, patch in patches:
            cap = min(cap, 8)
            script = ["wait 700", *params(base | patch), f"expect effective {cap}",
                      *notes(48, cap + 4), "wait 90", f"expect voices {cap}",
                      *notes(84, 8), "wait 100", f"expect voices {cap}"]
            if name == "triangle":
                script += [*params({"REVERB_MIX": 20}), "expect effective 8", "expect voices 8",
                           *params({"REVERB_MIX": 0}), "expect effective 8", *notes(55, 22),
                           "wait 80", "expect voices 8", *params({"OSC1_MODEL": "SAW"}),
                           "expect effective 8", "expect voices 8",
                           *params({"OSC1_MODEL": "TRI", "GLIDE_MS": 100}),
                           "expect effective 8", "expect voices 8", *params({"GLIDE_MS": 0})]
                script += [*params({"OSC1_MODEL": "TRI", "GLOBAL_RATE": "22.05 KHZ"}),
                           "expect effective 8", *params({"GLOBAL_RATE": "44.1 KHZ", "POLY": 6}),
                           "expect effective 6", *params({"POLY": 32, "GLOBAL_CEILING": "8"}),
                           "expect effective 8", *params({"GLOBAL_CEILING": "8"}),
                           "expect profile_single 1", "wait 90", "expect effective 5"]
            fixture = folder / f"{name}.txt"
            fixture.write_text("\n".join(script) + "\n")
            result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
            assert result.returncode == 0, name + "\n" + result.stdout + result.stderr
    print("Safe dry limits, burst replacement, live FX/model changes, rate and worker fallback passed")

    dense = {"OSC1_LEVEL": 72, "OSC2_LEVEL": 72, "OSC3_LEVEL": 72, "REVERB_MIX": 48,
             "REVERB_PRE": 70, "REVERB_MODULATION": 100}
    dense.update({f"FM_{i}_{j}": 60 for i in (1, 2, 3) for j in (1, 2, 3) if i != j})
    calibrated = [
        ("formant", 10, 8, {"OSC1_MODEL": "FORMANT", "OSC1_P1": 43, "OSC1_P2": 67,
                           "RESONANCE": 30}, {"GLIDE_MS": 90}),
        ("parallel", 4, 2, {"OSC2_MODEL": "TRI", "OSC2_LEVEL": 52, "FM_2_1": 74,
                           "FM_1_2": 63, "FILTER_ROUTE": 5, "F1_KEY": 27}, {"F2_KEY": 15}),
    ]
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        for name, cap, fallback, patch, edit in calibrated:
            cap = min(cap, 8)
            script = ["wait 710", *params(base | patch), f"expect effective {cap}",
                      *notes(46, cap + 4), "wait 90", f"expect voices {cap}",
                      *notes(80, 8), "wait 100", f"expect voices {cap}",
                      "expect profile_start 1", "wait 70", "expect profile_end 1"]
            script += [*params(edit), f"expect voices {fallback}"]
            fixture = folder / f"{name}.txt"
            fixture.write_text("\n".join(script) + "\n")
            result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
            assert result.returncode == 0, name + "\n" + result.stdout + result.stderr
    print("Safe complex limits, replacement, live revocation, ceiling and worker fallback passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
