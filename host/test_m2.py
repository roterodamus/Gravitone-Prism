#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measure the expanded M2 models and verify unison, glide and resource limits."""
from ctypes import POINTER, byref, c_float, c_int, c_uint
import math
from pathlib import Path
from statistics import median
import sys

from test_audio import RATE, compile_probe, fft

MODELS = (
    "Sine", "Triangle", "Saw", "Saw blend", "Square", "Pulse", "FM 2OP", "Phase distortion",
    "Fold", "Hard sync", "White", "Pink", "Pink fast", "Brown", "String", "Supersaw",
    "Formant", "Evo walker", "Evo table", "Evo feedback", "Spectral",
    "Rectified Sine", "Octave Color", "Chip Steps", "Skew Triangle", "CZ Bend", "Pulse Divider", "Grain Swarm",
)
PITCHES = (36, 57, 69, 96, 120)


def model_spectrum(probe, model, sample_count, bin_):
    frames = (c_float * sample_count)()
    probe.probe_model(model, sample_count, bin_, frames)
    assert all(math.isfinite(x) and abs(x) < 3.5 for x in frames), (MODELS[model - 1], bin_)
    return list(frames), fft(list(frames))[:sample_count // 2 + 1]


def evaluate(probe):
    n = 4096
    limits = {4: -17, 7: -20, 8: -18, 9: -10, 10: -13, 16: -16, 17: -65, 18: -20, 19: -32, 20: -13, 22: -17, 23: -45, 24: -34, 25: -17, 26: -17}
    for model, title in enumerate(MODELS, 1):
        metrics = []
        if model not in limits:
            continue  # Base waves have their tighter stationary checks in test_audio.py.
        if 11 <= model <= 15:
            continue
        for note in PITCHES:
            hz = 440 * 2 ** ((note - 69) / 12)
            bin_ = (round(hz * n / RATE) // 2) * 2 + 1
            samples, spectrum = model_spectrum(probe, model, n, bin_)
            assert abs(sum(samples) / n) < 0.045, (title, note, "DC")
            power = [abs(x) ** 2 for x in spectrum]
            harmonic = sum(power[bin_::bin_])
            remainder = sum(x for i, x in enumerate(power) if i % bin_ or not i)
            db = 10 * math.log10(max(remainder, 1e-30) / harmonic)
            metrics.append(db)
        print(f"{title:18} " + " / ".join(f"{db:.1f}" for db in metrics) + " dB")
        assert max(metrics) < limits[model], (title, metrics, limits[model])


def audition_half_rate(probe):
    n = 4096
    for model, limit in zip(range(22, 27), (-17, -45, -34, -17, -17)):
        results = []
        for note in PITCHES:
            hz = 440 * 2 ** ((note - 69) / 12)
            bin_ = (round(hz * n / (RATE / 2)) // 2) * 2 + 1
            samples, spectrum = model_spectrum(probe, model, n, bin_)
            assert abs(sum(samples) / n) < 0.045
            power = [abs(x) ** 2 for x in spectrum]
            harmonic = sum(power[bin_::bin_])
            remainder = sum(x for i, x in enumerate(power) if i % bin_ or not i)
            results.append(10 * math.log10(max(remainder, 1e-30) / harmonic))
        assert max(results) < limit, (model, results)
        print(f"Half-rate {MODELS[model - 1]} residual dB", [round(db, 1) for db in results])


def divider_and_grains(probe):
    n = 4096
    # The probe uses Divide 3. Bin 123 keeps both carrier and subharmonic coherent.
    samples, spectrum = model_spectrum(probe, 27, n, 123)
    assert abs(sum(samples) / n) < 0.01
    assert 0.05 < abs(spectrum[41]) / abs(spectrum[123]) < 0.50
    for bin_ in (6, 44, 80, 194, 778):
        samples, spectrum = model_spectrum(probe, 28, n, bin_)
        assert abs(sum(samples) / n) < 0.045
        assert abs(spectrum[bin_]) > n * 0.1
        again, _ = model_spectrum(probe, 28, n, bin_)
        assert samples == again


def economy_spectra(probe):
    n = 4096
    for model in (16, 17):
        results = []
        for note in PITCHES:
            bin_ = (round(440 * 2 ** ((note - 69) / 12) * n / RATE) // 2) * 2 + 1
            frames = (c_float * n)()
            probe.probe_model_profile(model, n, bin_, frames, 1)
            assert all(math.isfinite(x) and abs(x) <= 1.2 for x in frames)
            assert abs(sum(frames) / n) < 0.005
            power = [abs(x)**2 for x in fft(list(frames))[:n//2+1]]
            residual = sum(x for i, x in enumerate(power) if i % bin_ or not i)
            results.append(10 * math.log10(max(residual, 1e-30) / sum(power[bin_::bin_])))
        print(f"Economy {MODELS[model-1]} residual dB", [round(db, 1) for db in results])
        assert max(results) < -28, results


def noise_and_string(probe):
    band_ratios = []
    for model in (11, 12, 13, 14):
        samples, spectrum = model_spectrum(probe, model, 8192, 81)
        assert abs(sum(samples) / len(samples)) < 0.12
        bass = sum(abs(x) ** 2 for x in spectrum[5:90])
        treble = sum(abs(x) ** 2 for x in spectrum[600:685])
        band_ratios.append(bass / treble)
    assert 0.4 < band_ratios[0] < 2.5
    assert min(band_ratios[1:]) > 2.0
    assert band_ratios[3] > max(band_ratios[:3])
    probe.probe_string.restype = c_float
    probe.probe_string.argtypes = [c_int]
    for note in PITCHES:
        hz = probe.probe_string(note)
        expect = 440 * 2 ** ((note - 69) / 12)
        assert abs(hz - expect) / expect < 0.13, (note, hz, expect)
    print("Noise spectra, DC and string tuning passed")


def cost(probe):
    cases = [(4, model, MODELS[model - 1]) for model in (*range(1, 21), *range(22, 29))]
    cases += [(5, model, MODELS[model - 1] + " at cap") for model in (1, 7, 15, 16, 17)]
    cases += [(6, i, name) for i, name in enumerate(
        ("Stereo baseline", "Sub pulse", "Colored noise", "Ring", "Glide", "Drift", "Unison x3")
    )]
    for kind, option, name in cases:
        values, cycles = [], []
        for _ in range(3):
            ns, ticks = c_float(), c_float()
            probe.probe_cost(kind, option, byref(ns), byref(ticks))
            values.append(ns.value)
            cycles.append(ticks.value)
        print(f"Cost {name:22} {median(values):6.1f} ns/frame | {median(cycles):6.1f} TSC/frame")


if __name__ == "__main__":
    probe = compile_probe(Path(sys.argv[1]).resolve())
    probe.probe_model.argtypes = [c_uint, c_uint, c_uint, POINTER(c_float)]
    probe.probe_model.restype = None
    performance = probe.probe_performance()
    assert performance == 0, performance
    checkpoint = probe.probe_string_checkpoint()
    assert checkpoint == 0, checkpoint
    evaluate(probe)
    audition_half_rate(probe)
    divider_and_grains(probe)
    economy_spectra(probe)
    noise_and_string(probe)
    cost(probe)
