#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise M5 effects and compare the four evolving oscillator candidates."""
from ctypes import POINTER, byref, c_float, c_uint
from pathlib import Path
from statistics import median
import math
from array import array
import wave
import sys

from test_audio import RATE, compile_probe, fft


def main(path):
    probe = compile_probe(path)
    result = probe.probe_m5_fx()
    assert result == 0, result
    print("M5 bypass, ping-pong, reverb decay, linked compression, limiter and 10 s stress passed")
    probe.probe_m5_cost.argtypes = [c_uint, POINTER(c_float), POINTER(c_float)]
    for mask, name in ((0, "Limiter and fixture"), (1, "Chorus"), (2, "Phaser"), (4, "Delay"),
                       (8, "Classic reference"), (16, "Compressor"), (31, "Classic chain"),
                       (40, "Plate"), (72, "Hall"), (104, "Room"), (136, "Spring"), (168, "Space"), (95, "Hall chain"),
                       (296, "Plate max decay"), (328, "Hall max decay"), (360, "Room max decay"),
                       (392, "Spring max decay"), (424, "Space max decay"), (447, "Space max chain")):
        measures = []
        for _ in range(3):
            ns, ticks = c_float(), c_float()
            probe.probe_m5_cost(mask, byref(ns), byref(ticks))
            measures.append((ns.value, ticks.value))
        print(f"M5 {name:22} {median(ns for ns, _ in measures):6.1f} ns | {median(t for _, t in measures):6.1f} TSC/frame")

    probe.probe_evolving.argtypes = [c_uint, c_float, c_uint, POINTER(c_float), POINTER(c_float)]
    frames = 1 << 17
    test_bins = (6, 19, 41, 194, 775)
    audition = array("h")
    for model, name in ((18, "Walker"), (19, "Morphtable"), (20, "Feedback"), (21, "Spectral Drift")):
        times, leakage = [], []
        for pitch_bin in test_bins:
            samples, ns = (c_float * frames)(), c_float()
            probe.probe_evolving(model, pitch_bin * RATE / 4096, frames, samples, byref(ns))
            times.append(ns.value)
            assert all(math.isfinite(x) and abs(x) < 3.0 for x in samples)
            window = [samples[4096+i] * (0.5 - 0.5 * math.cos(2 * math.pi * i / 4096)) for i in range(4096)]
            power = [abs(x)**2 for x in fft(window)[:2049]]
            total = sum(power)
            off = sum(p for i, p in enumerate(power) if min(i % pitch_bin, (-i) % pitch_bin) > 1)
            leakage.append(10 * math.log10(max(off, 1e-30) / total))
        # Time-varying modulation itself produces off-harmonic energy. This is a residual check.
        bound = {18: -13, 19: -20, 20: -11, 21: -22}[model]
        assert max(leakage) < bound, (name, leakage)
        print(f"M5 {name:22} {median(times):6.1f} ns/frame | off-harmonic residual "
              + " / ".join(f"{x:.1f}" for x in leakage) + " dB")

        duration = RATE * 2
        clip, measured = (c_float * duration)(), c_float()
        probe.probe_evolving(model, 110.0, duration, clip, byref(measured))
        gain = 18000 / max(abs(x) for x in clip)
        audition.extend(int(x * gain * min(1.0, i / 1200, (duration - 1 - i) / 1200))
                        for i, x in enumerate(clip))
        audition.extend([0] * (RATE // 4))
    if sys.byteorder != "little":
        audition.byteswap()
    with wave.open(str(path / "m5-evolving-comparison.wav"), "wb") as wav:
        wav.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        wav.writeframes(audition.tobytes())


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
