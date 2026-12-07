#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Verify M3 routing, filters, distortion and modulation and measure native render cost."""
from ctypes import POINTER, byref, c_float, c_uint
from pathlib import Path
from statistics import median
import sys

from test_audio import compile_probe


def main(build):
    probe = compile_probe(build)
    for check in ("units", "comb_backup", "coupling", "stress", "xmod_models", "delay_voices"):
        result = getattr(probe, "probe_m3_" + check)()
        assert result == 0, (check, result)
    print("M3 filter modes, distortion DC, stereo routing, ENV5 gates, comb replay, delayed coupling and 10 s stress passed")
    print("Triangle, Pulse, FM 2OP, Phase Distortion and Fold matched generic XMOD samples and state over 10 s each")
    print("String and Comb block state matched the sample renderer over 10 s of retuning and ring refill")

    filters = ("Moog", "Polyvox", "Diode", "Biquad", "Sallen-Key", "Vowel", "Comb")
    distortion = ("Off", "Light", "Soft", "Middle", "Hard", "Digital", "Shaper", "Rectify",
                  "Bit reduction", "Rate reduction", "Low pass", "High pass")
    routes = ("Single", "Serial4", "Serial6", "Serial", "Parallel", "Blend", "Split", "Stereo", "LP/HP")
    matrix = ("Uncoupled", "One FM send", "XMOD and feedback", "Coupled with F2, F3, distortion")
    probe.probe_m3_cost.argtypes = [c_uint, c_uint, POINTER(c_float), POINTER(c_float), POINTER(c_uint)]
    for kind, (label, variants) in enumerate(zip(("F1", "Dist", "F3", "Route", "At cap"),
                                                  (filters, distortion, filters, routes, matrix))):
        for option, name in enumerate(variants):
            time, cycles = [], []
            limit = c_uint()
            for _ in range(3):
                ns, ticks = c_float(), c_float()
                probe.probe_m3_cost(kind, option, byref(ns), byref(ticks), byref(limit))
                time.append(ns.value)
                cycles.append(ticks.value)
            print(f"{label:6} {name:32} {median(time):6.1f} ns/frame | {median(cycles):6.1f} TSC/frame"
                  f" | cap {limit.value}")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
