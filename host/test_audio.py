#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the simulator WAV and the pure C oscillator."""
from array import array
import cmath
from ctypes import CDLL, POINTER, Structure, byref, c_float, c_int, c_int32, c_uint32
import math
import os
from pathlib import Path
import random
import subprocess
import sys
import time
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 44_100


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


class Tone(Structure):
    _fields_ = [("phase", c_float), ("envelope", c_float), ("master", c_float)]


def test_panel_audio(build):
    samples = read_wave(build / "m0-tone.wav")
    voiced = sum(a <= 0 < b for a, b in zip(samples, samples[1:]))
    hz = voiced * RATE / len(samples)
    assert abs(hz - 440) < 6, hz
    assert 6500 < max(samples) < 7200
    assert max(map(abs, read_wave(build / "m0-muted.wav"))) <= 1
    print(f"Simulator WAV: {hz:.1f} Hz, MASTER mute within 1 int16 count")


def test_tone(build):
    library = build / "test_tone.so"
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O2", "-ffp-contract=off",
                    "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                    "-I", str(ROOT / "third_party/fm1-base/include"),
                    str(ROOT / "firmware/engine/tone.c"), "-o", str(library)], check=True)
    render = CDLL(str(library)).prism_tone_render
    render.argtypes = [POINTER(Tone), POINTER(c_int32), c_uint32, c_uint32,
                       c_int, c_uint32, c_int, c_int, c_int]
    render.restype = None
    n = 4096
    pixels = (c_int32 * (2 * n))()
    window = []
    for i in range(n):
        phase = 2 * math.pi * i / (n - 1)
        window.append(0.35875 - 0.48829 * math.cos(phase)
                      + 0.14128 * math.cos(2 * phase) - 0.01168 * math.cos(3 * phase))
    for note in (36, 57, 69, 96, 120):
        tone = Tone()
        for _ in range(2):
            render(byref(tone), pixels, n, 4096, note, 127, 100, 0, 0)
        samples = pixels[::2]
        assert abs(sum(samples) / (n * 8388608)) < 0.02
        spectrum = fft([sample * weight for sample, weight in zip(samples, window)])[:n // 2]
        expected = 440 * 2 ** ((note - 69) / 12) * n / RATE
        peak = max(range(len(spectrum)), key=lambda i: abs(spectrum[i]))
        assert abs(peak - expected) <= 1, (note, peak, expected)
        signal, residual = 0.0, 0.0
        for i, amplitude in enumerate(spectrum):
            if abs(i - peak) <= 5:
                signal += abs(amplitude) ** 2
            else:
                residual += abs(amplitude) ** 2
        db = 10 * math.log10(residual / signal)
        assert db < -75, (note, db)
        print(f"MIDI {note:3}: {db:.1f} dB out-of-fundamental energy")

    tone = Tone()
    prng = random.Random(81)
    block = (c_int32 * 512)()
    elapsed = 0
    for offset in range(0, RATE * 10, 256):
        count = min(256, RATE * 10 - offset)
        controls = (prng.randrange(4097), prng.randrange(128), prng.randrange(128),
                    prng.randrange(101), prng.randint(-100, 100), prng.randint(-100, 100))
        start = time.perf_counter_ns()
        render(byref(tone), block, count, *controls)
        elapsed += time.perf_counter_ns() - start
        assert all(abs(sample) <= 8388607 for sample in block)
        assert all(math.isfinite(value) for value in (tone.phase, tone.envelope, tone.master))
        assert -0.5 <= tone.phase < 0.5 and 0 <= tone.envelope <= 1
    print(f"10 s randomized tone controls: bounded, finite; {elapsed / (RATE * 10):.1f} ns/frame on host including call overhead")


if __name__ == "__main__":
    out = Path(sys.argv[1]).resolve()
    test_panel_audio(out)
    test_tone(out)
