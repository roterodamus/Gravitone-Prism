#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check M8.1 polyphony through MIDI, the actual renderer and recorded USB audio."""
from array import array
import json
import math
import re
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

    script.extend(["tap GLO", "turn SELECT 1", "said DEVICE ALGORITHM BPM", "turn K1 5", "said CEILING 6",
                   "turn K2 -3", "said CEILING 3", "turn K2 2", "said CEILING 5",
                   "turn K2 1", "said CEILING 6", "turn K1 1", "said RATE 44.1 KHZ",
                   "turn K1 1", "said OSC FULL", "turn K1 1", "said GUARD UNSAFE",
                   "turn K1 1", "said FX MODE LITE+MERGE", "turn K1 1", "said CLIP FAST",
                   "turn K1 1", "said FX CPU2 PIPELINE", "turn K1 1", "said PM LOOP STANDARD",
                   "tap HOME"])
    setting("GLOBAL_FX_PERF", "FULL")
    setting("GLOBAL_ADAA", "REFERENCE")
    setting("GLOBAL_CPU2_FX", "INLINE")
    setting("GLOBAL_GUARD", 1)
    setting("GLOBAL_CEILING", 1)
    setting("POLY", 8)
    chord(8)
    for rate in (0, 1):
        setting("GLOBAL_RATE", rate)
        script.extend(["wait 300", "expect voices 8", f"usbwav chord-{rate}.wav", "wait 500", "usbwavstop"])
    setting("GLOBAL_CEILING", 1)
    setting("POLY", 8)
    for osc in range(1, 4):
        setting(f"OSC{osc}_MODEL", "STRING")
        setting(f"OSC{osc}_LEVEL", 80)
    setting("FILTER_ROUTE", "STEREO")
    for key in ("F1_MODEL", "F2_MODEL"):
        setting(key, 6)
    chord()
    script.extend(["wait 120", "expect voices 4"])
    setting("GLOBAL_QUALITY", 1)
    for model in ("FORMANT", "STRING"):
        for osc in range(1, 4):
            setting(f"OSC{osc}_MODEL", model)
        chord()
        script.append("wait 60")
    script.append("midi USB B0 40 7F")
    script.extend(f"midi USB 80 {note:02x} 00" for note in range(55, 71))
    script.extend(["wait 200", "expect voices 4", "midi USB B0 40 00", "wait 500", "expect voices 0",
                   "wait 100"])
    setting("GLOBAL_GUARD", 0)
    setting("GLOBAL_FX_PERF", "FULL")
    setting("GLOBAL_CPU2_FX", "INLINE")
    setting("GLOBAL_ADAA", "REFERENCE")
    setting("GLOBAL_PM_PERF", "BOTH")
    script.extend(["tap SAVE", "reboot", "wait 700", "listen", "tap GLO", "turn SELECT 1",
                   "said DEVICE ALGORITHM BPM", "turn K1 5", "said CEILING 8", "turn K1 1", "said RATE 22.05 KHZ",
                   "turn K1 1", "said OSC ECONOMY", "turn K1 1", "said GUARD SAFE",
                   "turn K1 1", "said FX MODE FULL", "turn K1 1", "said CLIP REFERENCE",
                   "turn K1 1", "said FX CPU2 INLINE", "turn K1 1", "said PM LOOP BOTH", "tap HOME"])
    setting("GLOBAL_GUARD", "UNSAFE")
    setting("GLOBAL_FX_PERF", "FULL")
    setting("GLOBAL_ADAA", "REFERENCE")
    setting("GLOBAL_CPU2_FX", "INLINE")
    setting("GLOBAL_PM_PERF", "STANDARD")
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
    setting("GLOBAL_RATE", 0)
    setting("FILTER_ROUTE", "PARA MIX")
    setting("F1_MODEL", "SALLEN-KEY")
    setting("F2_MODEL", "BIQUAD")
    setting("OSC1_MODEL", "FORMANT")
    script.extend(["midi USB B0 78 00", "wait 50", "midi USB 90 45 64", "wait 120",
                   "expect profile_start 1", "wait 250", "expect profile_end 1"])
    fixture = folder / "performance.txt"
    fixture.write_text("\n".join(script) + "\n")
    simulation = subprocess.run([exe, fixture, folder], cwd=folder, text=True, stdout=subprocess.PIPE)
    print(simulation.stdout, end="")
    simulation.check_returncode()
    coverage = re.findall(r"M89 COVERAGE (\d+) (\d+) (\d+) (\d+)", simulation.stdout)
    assert coverage and int(coverage[-1][2]) > 0 and int(coverage[-1][3]) == 0, coverage
    for rate in (0, 1):
        with wave.open(str(folder / f"chord-{rate}.wav")) as wav:
            assert wav.getframerate() == 44100
            samples = array("h", wav.readframes(wav.getnframes()))[::wav.getnchannels()]
        for note in range(55, 63):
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
    print("Eight distinct pitches at both rates, shared delay exhaustion, sustain and Device settings restore passed")


def check_pipeline(exe, folder):
    def setting(key, value):
        frame = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, key, value))
        return "sysex " + bytes(frame).hex()

    tracks = []
    for pipeline in (0, 1):
        script = [
            "wait 700", setting(648, pipeline), "wait 12",
            "usbwav pipeline.wav", "wait 30", "midi USB 90 45 64", "wait 120",
            "midi USB 80 45 00", "wait 120", "usbwavstop",
            setting(648, 0), "wait 30", "midi USB 90 45 64", "wait 50", "expect voices 1",
        ]
        run_dir = folder / f"pipeline-{pipeline}"
        run_dir.mkdir()
        fixture = run_dir / "pipeline.txt"
        fixture.write_text("\n".join(script) + "\n")
        result = subprocess.run([exe, fixture, run_dir], cwd=run_dir, text=True, capture_output=True)
        assert result.returncode == 0, result.stdout + result.stderr
        with wave.open(str(run_dir / "pipeline.wav")) as wav:
            mono = array("h", wav.readframes(wav.getnframes()))[::wav.getnchannels()]
            assert wav.getframerate() == 44100
            tracks.append(mono)
    start = [next(i for i, sample in enumerate(track) if sample != 0) for track in tracks]
    assert start[1] - start[0] == 256, start
    assert tracks[0][start[0]:start[0] + 8000] == tracks[1][start[1]:start[1] + 8000]
    print("Output pipeline adds one 256-frame block and returns to inline rendering")


def check_core_balancing(exe, folder):
    fields = {p["key"]: p["id"] for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}
    script = ["wait 710"]

    def setting(key, value):
        frame = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, fields[key], value))
        script.extend(["sysex " + bytes(frame).hex(), "wait 14"])

    def profile():
        script.extend(["expect profile_start 1", "wait 60", "expect profile_end 1"])

    setting("GLOBAL_GUARD", 1)
    setting("GLOBAL_CPU2_FX", 0)
    setting("GLOBAL_CEILING", 1)
    setting("POLY", 8)
    for osc in range(1, 4):
        setting(f"OSC{osc}_LEVEL", 72)
        for source in range(1, 4):
            if source != osc:
                setting(f"FM_{source}_{osc}", 60)
    for copies in range(1, 9):
        script.extend([f"midi USB 90 {40 + copies:02x} 60", "wait 10"])
        if copies >= 5:
            profile()
    script.extend(["midi USB 80 30 00", "midi USB 80 2f 00", "wait 120", "expect voices 6"])
    setting("GLOBAL_RATE", 1)
    profile()
    setting("GLOBAL_RATE", 0)
    profile()
    setting("FM_TYPE_2_1", 1)
    profile()
    script.extend(["midi USB B0 78 00", "wait 100"])
    for osc in range(1, 4):
        for source in range(1, 4):
            if source != osc:
                setting(f"FM_{source}_{osc}", 0)
    setting("OSC2_LEVEL", 0)
    setting("OSC3_LEVEL", 0)
    for note in range(55, 60):
        script.extend([f"midi USB 90 {note:02x} 60", "wait 10"])
    profile()
    setting("REVERB_MIX", 45)
    profile()

    fixture = folder / "core-balance.txt"
    fixture.write_text("\n".join(script) + "\n")
    result = subprocess.run([exe, fixture, folder], cwd=folder, text=True, capture_output=True)
    assert result.returncode == 0, result.stdout + result.stderr
    splits = [tuple(map(int, pair)) for pair in re.findall(r"M90 SPLIT (\d+) (\d+)", result.stdout)]
    assert [sum(pair) for pair in splits] == [5, 6, 7, 8, 6, 6, 6, 5, 5], splits
    assert splits[1] == (3, 3), splits
    print("Core splits at the eight-voice ceiling and live eligibility changes passed")


def check_dry_deadline(exe, folder):
    settings = ((645, 1), (648, 1), (642, 1), (45, 8))
    def parameter(key, value):
        packet = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, key, value))
        return "sysex " + bytes(packet).hex()

    for voices in (7, 8):
        prefix = ["wait 710", *(parameter(*item) for item in settings), "wait 90"]
        chord = [f"midi USB 90 {note:02x} 64" for note in range(48, 48 + voices)]
        for fault in (False, True):
            script = prefix + [line for note in chord[:-1] for line in (note, "wait 12")]
            if fault:
                script.append("expect late_at_seven 1" if voices == 7 else "expect late_at_eight 1")
            script += [chord[-1], "wait 90", f"expect deadline_misses {int(fault)}"]
            if fault:
                script.append(f"expect effective {voices - 1}")
            else:
                script += [f"expect voices {voices}", "midi USB B0 78 00", "wait 25",
                           *chord, "wait 120", f"expect voices {voices}", "expect deadline_misses 0"]
            fixture = folder / "dry-deadline.txt"
            fixture.write_text("\n".join(script) + "\n")
            result = subprocess.run([exe, fixture, folder], cwd=folder, text=True, capture_output=True)
            assert result.returncode == 0, result.stdout + result.stderr
    print("Dry seven/eight voice ramp, burst and injected deadline backoff passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(sys.argv[1]).resolve()
        run(exe, Path(folder))
        check_pipeline(exe, Path(folder))
        check_core_balancing(exe, Path(folder))
        check_dry_deadline(exe, Path(folder))
