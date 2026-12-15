#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare the three heavy oscillator fixtures at six active copies."""
import argparse
from array import array
from pathlib import Path
import re
from statistics import median
import subprocess
from tempfile import TemporaryDirectory
import wave

from test_perf_candidates import settings

MODELS = ("FM 2OP", "FORMANT", "STRING")
NOTES = (48, 59, 52, 55, 62, 65)
BASE = dict(POLY=6, GLOBAL_CEILING=10, GLOBAL_GUARD=1, GLOBAL_CPU2_FX=0,
            ATTACK=0, SUSTAIN=100, CUTOFF=83, RESONANCE=75, DRIVE=25,
            DETUNE=18, SPREAD=60, UNI_PHASE=100)


def fixture(exe, model, unison, rate=0, transitions=False, replay=False):
    patch = BASE | {"UNISON": unison, "GLOBAL_RATE": rate}
    for k in (1, 2, 3):
        patch.update({f"OSC{k}_MODEL": model, f"OSC{k}_LEVEL": 45,
                      f"OSC{k}_P1": 58, f"OSC{k}_P2": 72})
    notes = NOTES[:6 // unison]
    script = ["wait 710", *settings(patch), "wait 100", "usbwav take.wav"]
    for note in notes:
        script += [f"midi USB 90 {note:02x} 64", "wait 15"]
    script += ["wait 300", "expect voices 6", "expect profile_start 1"]
    if replay:
        script.append("expect worker_fail_once 1")
    script += ["wait 1100", "expect voices 6", "expect profile_end 1"]
    if replay:
        script.append("expect worker_replays 1")
    if transitions:
        script += [*settings({"OSC1_P1": 20, "OSC2_FINE": 12}), "wait 100",
                   *settings({"OSC1_MODEL": "SINE", "FM_2_1": 22}), "wait 100",
                   *settings({"OSC1_MODEL": model, "FM_2_1": 0}), "wait 100"]
        script.extend(f"midi USB 90 {note + 12:02x} 64" for note in notes)
        script += ["wait 100", "midi USB B0 7B 00", "wait 300"]
    script.append("usbwavstop")
    with TemporaryDirectory() as temporary:
        folder = Path(temporary)
        test = folder / "test.txt"
        test.write_text("\n".join(script) + "\n")
        result = subprocess.run([exe, test, folder], cwd=folder, capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError(result.stdout[-4000:] + result.stderr)
        with wave.open(str(folder / "take.wav")) as audio:
            pcm = array("h", audio.readframes(audio.getnframes()))
    coverage = re.search(r"M89 COVERAGE (\d+) (\d+)", result.stdout)
    assert coverage and tuple(map(int, coverage.groups())) == (len(notes), 6), result.stdout
    timing = re.search(r"M8 PERF BLOCKS (.*)", result.stdout)
    assert timing, result.stdout
    return pcm, tuple(map(int, timing[1].split()[1:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--runs", type=int, default=7)
    args = parser.parse_args()
    base, trial = args.baseline.resolve(), args.candidate.resolve()
    print("model, unison, total A/B, output A/B (host 24 MHz ticks/block)", flush=True)
    for model in MODELS:
        for unison in (1, 3):
            times = [[], []]
            for _ in range(args.runs):
                a, at = fixture(base, model, unison)
                b, bt = fixture(trial, model, unison)
                assert a == b, (model, unison, "held")
                times[0].append(at)
                times[1].append(bt)
            print(model, unison, *[(median(t[-1] for t in run), median(t[-2] for t in run))
                                     for run in times], flush=True)
            for rate in (0, 1):
                a, _ = fixture(base, model, unison, rate, transitions=True)
                b, _ = fixture(trial, model, unison, rate, transitions=True)
                assert a == b, (model, unison, rate, "transitions")
                if model == "STRING":
                    replay, _ = fixture(trial, model, unison, rate, transitions=True, replay=True)
                    assert b == replay, (model, unison, rate, "replay")
    print("USB PCM matched across held, edits, replacement, release, and worker replay fixtures.")


if __name__ == "__main__":
    main()
