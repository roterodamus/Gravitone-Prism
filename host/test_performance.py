#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check M8.1 polyphony through MIDI, the actual renderer and recorded USB audio."""
from array import array
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

from test_companion import ROOT
from fm1_companion import INST, PARAMS, PQ_SET


def run(exe, folder):
    fields = {p["key"]: p for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}
    script = ["wait 700", "listen"]

    def setting(key, value):
        p = fields[key]
        if isinstance(value, str):
            value = p["min"] + p["enum"].index(value)
        frame = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, p["id"], value))
        script.extend(["sysex " + bytes(frame).hex(), "wait 12"])

    def chord(count=16):
        for note in range(55, 55 + count):
            script.extend([f"midi USB 90 {note:02x} 64", "wait 8"])

    script.extend(["tap GLO", "turn SELECT 4", "said GUARD UNSAFE", "tap GLO"])
    setting("GLOBAL_GUARD", 1)
    setting("GLOBAL_CEILING", 7)
    setting("POLY", 32)
    chord(32)
    for rate in (0, 1):
        setting("GLOBAL_RATE", rate)
        script.extend(["wait 300", "expect voices 32", f"usbwav chord-{rate}.wav", "wait 500", "usbwavstop"])
    setting("GLOBAL_CEILING", 3)
    setting("POLY", 16)
    for note in range(71, 87):
        script.extend([f"midi USB 80 {note:02x} 00", "wait 8"])
    for osc in range(1, 4):
        setting(f"OSC{osc}_MODEL", "STRING")
        setting(f"OSC{osc}_LEVEL", 80)
    setting("FILTER_ROUTE", "STEREO")
    for key in ("F1_MODEL", "F2_MODEL"):
        setting(key, 6)
    chord()
    script.extend(["wait 120", "expect voices 4"])
    setting("GLOBAL_QUALITY", 1)
    for model in ("SUPERSAW", "FORMANT", "STRING"):
        for osc in range(1, 4):
            setting(f"OSC{osc}_MODEL", model)
        chord()
        script.append("wait 60")
    script.append("midi USB B0 40 7F")
    script.extend(f"midi USB 80 {note:02x} 00" for note in range(55, 71))
    script.extend(["wait 200", "expect voices 4", "midi USB B0 40 00", "wait 500", "expect voices 0",
                   "wait 100"])
    setting("GLOBAL_GUARD", 0)
    script.extend(["tap SAVE", "reboot", "wait 700", "listen", "tap GLO", "turn SELECT 4",
                   "said PERFORMANCE CEILING 16, RATE 22.05 KHZ, OSC ECONOMY, GUARD UNSAFE"])
    # Measure one envelope and a low physical string through the complete voice/output chain.
    setting("FILTER_ROUTE", "SINGLE")
    setting("F1_MODEL", 0)
    for osc in (2, 3):
        setting(f"OSC{osc}_LEVEL", 0)
    setting("ATTACK", 22)
    setting("RELEASE", 17)
    setting("SUSTAIN", 100)
    for rate in (0, 1):
        setting("GLOBAL_RATE", rate)
        setting("OSC1_MODEL", "SINE")
        script.extend([f"usbwav env-{rate}.wav", "midi USB 90 45 64", "wait 400",
                       "midi USB 80 45 00", "wait 300", "usbwavstop"])
        setting("OSC1_MODEL", "STRING")
        script.extend(["midi USB 90 24 64", "wait 120", f"usbwav string-{rate}.wav",
                       "wait 110", "usbwavstop", "midi USB 80 24 00", "wait 400"])
    fixture = folder / "performance.txt"
    fixture.write_text("\n".join(script) + "\n")
    subprocess.run([exe, fixture, folder], cwd=folder, check=True)
    for rate in (0, 1):
        with wave.open(str(folder / f"chord-{rate}.wav")) as wav:
            assert wav.getframerate() == 44100
            samples = array("h", wav.readframes(wav.getnframes()))[::wav.getnchannels()]
        for note in range(55, 87):
            omega = 2 * math.pi * 440 * 2 ** ((note - 69) / 12) / 44100
            coeff = 2 * math.cos(omega)
            a = b = 0
            for x in samples:
                a, b = x + coeff*a - b, a
            amplitude = 2 * math.sqrt(a*a + b*b - coeff*a*b) / len(samples)
            assert amplitude > 80, (rate, note, amplitude)
    durations = []
    for rate in (0, 1):
        def audio(name):
            with wave.open(str(folder / f"{name}-{rate}.wav")) as wav:
                return array("h", wav.readframes(wav.getnframes()))[::wav.getnchannels()]

        env = audio("env")
        levels = [max(map(abs, env[i:i+220])) for i in range(0, len(env), 220)]
        peak = max(levels)
        rise = next(i for i, x in enumerate(levels) if x >= peak * 0.9)
        end = max(i for i, x in enumerate(levels) if x >= peak * 0.1)
        durations.append((rise, end))
        string = audio("string")
        def correlation(lag):
            u, v = string[900:3000], string[900-lag:3000-lag]
            return sum(a*b for a,b in zip(u,v)) / math.sqrt(sum(x*x for x in u)*sum(x*x for x in v))
        period = max(range(600, 750), key=correlation)
        assert abs(44100/period - 65.406) < 1.5, (rate, period)
    assert all(abs(a-b) <= 2 for a,b in zip(*durations)), durations
    print("Thirty-two distinct pitches at both rates, shared delay exhaustion, sustain and Unsafe reboot passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        run(Path(sys.argv[1]).resolve(), Path(folder))
