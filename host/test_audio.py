#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check simulator/renderer WAVs and measure the pure C synthesis paths."""
from array import array
import cmath
from ctypes import CDLL, POINTER, byref, c_float, c_int, c_int32, c_uint
import math
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 44_100
MODELS = ("Sine", "Triangle", "Saw", "Square", "Pulse")


def read_wave(path):
    with wave.open(str(path), "rb") as wav:
        assert (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) == (RATE, 2, 2)
        stereo = array("h", wav.readframes(wav.getnframes()))
    if sys.byteorder != "little":
        stereo.byteswap()
    assert stereo[::2] == stereo[1::2]
    return stereo[::2]


def fft(data):
    if len(data) == 1:
        return data
    even, odd = fft(data[::2]), fft(data[1::2])
    odd = [value * cmath.exp(-2j * math.pi * i / len(data)) for i, value in enumerate(odd)]
    return [x + y for x, y in zip(even, odd)] + [x - y for x, y in zip(even, odd)]


def test_wav_files(build):
    samples = read_wave(build / "m2-tone.wav")
    voiced = sum(a <= 0 < b for a, b in zip(samples, samples[1:]))
    hz = voiced * RATE / len(samples)
    assert abs(hz - 440) < 6, hz
    assert 5200 < max(samples) < 7500
    assert max(map(abs, read_wave(build / "m2-muted.wav"))) <= 1
    demo = read_wave(build / "m2-chord.wav")
    assert len(demo) == 2 * RATE
    assert 1000 < max(map(abs, demo)) < 32767
    assert max(map(abs, demo[-4000:])) == 0
    print(f"Simulator WAV: {hz:.1f} Hz and MASTER mute. Offline renderer: voice chord and clean tail.")


def test_spectra(probe):
    n = 4096
    samples = (c_float * n)()
    for model, name in enumerate(MODELS):
        measurements = []
        for note in (36, 57, 69, 96, 120):
            hz = 440 * 2 ** ((note - 69) / 12)
            bin_ = (round(hz * n / RATE) // 2) * 2 + 1
            probe.probe_wave(model, n, bin_, 0.32, samples)
            assert abs(sum(samples) / n) < 1e-4, (name, note, "DC")
            assert max(map(abs, samples)) < 2, (name, note, "peak")
            spectrum = fft(list(samples))[:n // 2 + 1]
            harmonics = (bin_,) if model == 0 else range(bin_, n // 2 + 1, bin_)
            in_band = sum(abs(spectrum[k]) ** 2 for k in harmonics)
            folded = sum(abs(x) ** 2 for k, x in enumerate(spectrum) if k not in harmonics)
            db = 10 * math.log10(max(folded, 1e-30) / in_band)
            limit = (-90, -25, -17, -18, -17)[model]
            assert db < limit, (name, note, db, limit)
            measurements.append(f"{db:.1f}")
        print(f"{name}: {' / '.join(measurements)} dB relative to harmonic energy")


def test_pm_table(sample, name, threshold):
    n = 4096
    output = (c_float * n)()
    results = []
    for note in (36, 57, 69, 96, 120):
        hz = 440 * 2 ** ((note - 69) / 12)
        bin_ = (round(hz * n / RATE) // 2) * 2 + 1
        sample(n, bin_, output)
        angles = [2 * math.pi * i * bin_ / n for i in range(n)]
        reference = [math.sin(x + math.pi * 0.15625 * math.sin(3 * x)) for x in angles]
        assert abs(sum(output) / n) < 1e-5
        assert max(map(abs, output)) <= 1.0
        spectrum = fft([a - b for a, b in zip(output, reference)])
        error = sum(abs(v) ** 2 for v in spectrum) / n
        db = 10 * math.log10(error / sum(v * v for v in reference))
        assert db < threshold, (note, db)
        results.append(round(db, 1))
    print(f"{name} PM sine table residual at five pitches: {results} dB")


def compile_probe(build):
    library = build / "dsp_probe.so"
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O2", "-ffp-contract=off",
                    "-D_POSIX_C_SOURCE=200809L", "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                    "-I", str(ROOT / "third_party/fm1-base/include"),
                    str(ROOT / "host/dsp_probe.c"), "-o", str(library)], check=True)
    probe = CDLL(str(library))
    probe.probe_wave.argtypes = [c_uint, c_uint, c_uint, c_float, POINTER(c_float)]
    probe.probe_wave.restype = None
    probe.probe_pm_sine.argtypes = [c_uint, c_uint, POINTER(c_float)]
    probe.probe_pm_sine.restype = None
    probe.probe_ram_pm_sine.argtypes = [c_uint, c_uint, POINTER(c_float)]
    probe.probe_ram_pm_sine.restype = None
    probe.probe_filter.argtypes = [c_uint, c_int, c_int, c_int, c_float]
    probe.probe_filter.restype = c_float
    probe.probe_cost.argtypes = [c_uint, c_uint, POINTER(c_float), POINTER(c_float)]
    probe.probe_cost.restype = None
    return probe


def test_fx_variants(probe, out):
    probe.probe_fx_variant.argtypes = [c_uint, c_uint, c_uint, POINTER(c_int32), c_uint]
    probe.probe_fx_variant.restype = None
    blocks = 256
    render = c_int32 * (2 * 256 * blocks)
    for parallel in (0, 1):
        reference, candidate = render(), render()
        probe.probe_fx_variant(0, parallel, blocks, reference, 0)
        for flags in (1, 3, 33, 257, 513, 769):
            probe.probe_fx_variant(flags, parallel, blocks, candidate, 0)
            assert bytes(candidate) == bytes(reference), (parallel, flags)
        probe.probe_fx_variant(1, parallel, blocks, candidate, 80)
        assert bytes(candidate) == bytes(reference), (parallel, "compressor and limiter")
        for flags, diagnostic, options in ((17, 0, 1), (1, 81, 2), (1, 80, 4), (1, 82, 6)):
            expected = render()
            probe.probe_fx_variant(flags, parallel, blocks, expected, diagnostic)
            probe.probe_fx_variant(1, parallel, blocks, candidate, 100 + options)
            assert bytes(candidate) == bytes(expected), (parallel, options)
        if not parallel:
            peak = max(map(abs, reference))
            assert peak > 10000 and peak <= 8388607
            for flags, name in ((0, "reference"), (5, "int16"), (9, "halfband"),
                                (17, "block-lfo"), (65, "shared-decimator"), (1, "lite")):
                probe.probe_fx_variant(flags, parallel, blocks, candidate, 81 if name == "lite" else 0)
                assert max(map(abs, candidate)) <= 8388607
                if flags:
                    ratio = (sum((a - b) ** 2 for a, b in zip(candidate, reference))
                             / sum(b * b for b in reference))
                    assert ratio > 0
                    print(f"FX {name} residual {10 * math.log10(ratio):.1f} dB")
                with wave.open(str(out / f"fx-{name}.wav"), "wb") as wav:
                    wav.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
                    samples = array("h", (v >> 8 for v in candidate))
                    if sys.byteorder != "little":
                        samples.byteswap()
                    wav.writeframes(samples.tobytes())
    print("FX block dispatch, tap hoisting and RAM phaser match the reference output exactly.")

def report_cost(probe):
    print("Host DSP ns/frame | TSC ticks/frame")
    cases = [
        *((0, model, name) for model, name in enumerate(MODELS)),
        (1, 0, "Ladder, resonance off"), (1, 75, "Ladder, resonance 75%"),
        (2, 0, "Amp sustain"), (3, 0, "Zero voices + output"),
        *((3, count, f"{count} voices + output (3 oscillators each)") for count in (1, 4, 8)),
    ]
    for kind, option, name in cases:
        all_ns, all_ticks = [], []
        for _ in range(5):
            ns, ticks = c_float(), c_float()
            probe.probe_cost(kind, option, byref(ns), byref(ticks))
            all_ns.append(ns.value)
            all_ticks.append(ticks.value)
        print(f"{name:35} {median(all_ns):6.1f} | {median(all_ticks):6.1f}")


if __name__ == "__main__":
    out = Path(sys.argv[1]).resolve()
    test_wav_files(out)
    dsp = compile_probe(out)
    test_fx_variants(dsp, out)
    assert dsp.probe_fx2_fusion() == 0
    reverb = dsp.probe_reverb_models()
    assert reverb == 0, reverb
    assert dsp.probe_voice_allocation() == 0
    assert dsp.probe_churn() == 0
    shared = dsp.probe_m83_unison()
    assert shared == 0, shared
    assert dsp.probe_m84_ladder() == 0
    fm_profile = dsp.probe_fm_profile()
    assert fm_profile == 0, fm_profile
    assert dsp.probe_pm_feedback() == 0
    assert dsp.probe_sine_xmod() == 0
    options = dsp.probe_pm_and_clip_options()
    assert options == 0, options
    voice_blocks = dsp.probe_ram_voice_blocks()
    assert voice_blocks == 0, voice_blocks
    trial_voice_blocks = dsp.probe_m89_voice_blocks()
    assert trial_voice_blocks == 0, trial_voice_blocks
    split_output = dsp.probe_split_output()
    assert split_output == 0, split_output
    ram_render = dsp.probe_ram_render()
    assert ram_render == 0, ram_render
    assert dsp.probe_filter(0, 60, 45, 20, 110) > 10 * dsp.probe_filter(0, 60, 45, 20, 8000)
    assert dsp.probe_filter(2, 100, 100, 100, 0) < 0.001
    assert dsp.probe_filter(1, 100, 100, 100, 0) < 0.001
    print("Voice allocation, 10 s randomized DSP, filter response and DC passed")
    test_spectra(dsp)
    test_pm_table(dsp.probe_pm_sine, "Float", -110)
    test_pm_table(dsp.probe_ram_pm_sine, "RAM int16", -85)
    report_cost(dsp)
