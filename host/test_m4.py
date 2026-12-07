#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check M4 envelopes and LFOs and report native modulation costs."""
from ctypes import POINTER, byref, c_float, c_uint
from pathlib import Path
from statistics import median
import sys
from test_audio import compile_probe

probe = compile_probe(Path(sys.argv[1]).resolve())
result = probe.probe_m4()
assert result == 0, result
print("M4 delay/attack/hold/decay/release, modulation curves and 10 s envelope/LFO stress passed")
result = probe.probe_velocity_amp()
assert result == 0, result
print("Velocity-only amp contour matches the reference through live edits and release at both rates")
probe.probe_m4_cost.argtypes = [c_uint, POINTER(c_float), POINTER(c_float)]
for kind, label in enumerate(("Extended envelope per sample", "LFO per control block", "Engine coefficient prep per patch or voice")):
    measurements = []
    for _ in range(3):
        ns, ticks = c_float(), c_float()
        probe.probe_m4_cost(kind, byref(ns), byref(ticks))
        measurements.append((ns.value, ticks.value))
    print(f"{label}: {median(x for x, _ in measurements):.1f} ns | {median(y for _, y in measurements):.1f} TSC")
