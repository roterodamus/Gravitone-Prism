#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A dropped worker must replay its notes and delay writes from the same state."""
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from test_companion import ROOT
from fm1_companion import INST, PARAMS, PQ_SET


def main(executable, overlap_trial=False):
    fields = {p["key"]: p for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}

    def parameters(settings):
        defaults = {"GLOBAL_CPU2_FX": "INLINE", "GLOBAL_CEILING": "8",
                    "GLOBAL_ADAA": "REFERENCE", "GLOBAL_FX_PERF": "FULL"}
        for name, value in (defaults | settings).items():
            field = fields[name]
            if isinstance(value, str):
                value = field["min"] + field["enum"].index(value)
            packet = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, field["id"], value))
            yield "sysex " + packet.hex()

    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        # Vary when the post-FX worker finishes. With two busy polls the
        # secondary bus already contains one voice when replay starts.
        if not overlap_trial:
            prefix = ["wait 710", *parameters({"GLOBAL_CPU2_FX": "PIPELINE", "POLY": 6,
                      "GLOBAL_GUARD": "UNSAFE", "REVERB_MIX": 55, "CHORUS_MIX": 40,
                      "DELAY_MIX": 30, "COMP_ON": 1, "CUTOFF": 52, "MOD1_SRC": "LFO1",
                      "MOD1_DEST": fields["CUTOFF"]["id"], "MOD1_AMT": 28, "LFO1_POLY": 1,
                      "DEPTH": 70}), "wait 90", "usbwav take.wav"]
            for note in range(53, 59):
                prefix += [f"midi USB 90 {note:02x} 60", "wait 22"]
            reference = None
            for busy, fail in ((0, 0), (1, 0), (2, 1), (4, 0), (10, 0)):
                script = prefix + ["wait 120", "expect voices 6"]
                if fail:
                    script.append("expect worker_fail_once 1")
                script += ["wait 100", f"expect worker_replays {fail}", "midi USB 90 45 64",
                           "wait 150", "midi USB B0 7B 00", "wait 200", "usbwavstop"]
                fixture = folder / "pipeline.txt"
                fixture.write_text("\n".join(script) + "\n")
                result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True,
                                        text=True, env=dict(os.environ, FM1B_HOST_CPU2_BUSY=str(busy)))
                assert result.returncode == 0, result.stdout + result.stderr
                pcm = (folder / "take.wav").read_bytes()
                if reference is not None:
                    assert pcm == reference, (busy, fail)
                reference = pcm
        for voices in (7, 8):
            prefix = ["wait 710", *parameters({"POLY": 8, "GLOBAL_GUARD": "UNSAFE"}), "wait 90",
                      "usbwav take.wav"]
            for note in range(48, 48 + voices):
                prefix += [f"midi USB 90 {note:02x} 64", "wait 12"]
            reference = None
            for fail in (False, True):
                script = prefix + (["expect worker_fail_once 1"] if fail else [])
                script += ["wait 100", f"expect worker_replays {int(fail)}",
                           f"expect voices {voices}", "expect deadline_misses 0", "usbwavstop"]
                fixture = folder / "dry-replay.txt"
                fixture.write_text("\n".join(script) + "\n")
                result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
                assert result.returncode == 0, result.stdout + result.stderr
                pcm = (folder / "take.wav").read_bytes()
                if fail:
                    assert pcm == reference, voices
                reference = pcm
        for rate in range(2):
            settings = {"GLOBAL_RATE": rate, "GLOBAL_GUARD": "UNSAFE", "POLY": 8,
                        "OSC1_MODEL": "STRING", "OSC1_P1": 60, "F1_MODEL": "COMB", "CUTOFF": 52}
            prefix = ["wait 710", *parameters(settings), "wait 90", "usbwav take.wav",
                      "midi USB 90 35 64", "midi USB 90 3c 60", "midi USB 90 40 61", "wait 138"]
            wavs = []
            for fail in (False, True):
                script = prefix + (["expect worker_fail_once 1"] if fail else [])
                script += ["wait 295", f"expect worker_replays {int(fail)}",
                           "midi USB 80 35 00", "midi USB 80 3c 00", "midi USB 80 40 00",
                           "wait 200", "usbwavstop"]
                fixture = folder / "test.txt"
                fixture.write_text("\n".join(script) + "\n")
                result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
                assert result.returncode == 0, result.stdout + result.stderr
                wavs.append((folder / "take.wav").read_bytes())
            assert wavs[0] == wavs[1], f"worker replay changed PCM at rate option {rate}"
        for model in ("RECT SINE", "OCTAVE COLOR", "CHIP STEPS", "SKEW TRI", "CZ BEND",
                      "FEEDBACK SIN", "PULSE DIV", "GRAIN SWARM"):
            for rate in range(2):
                prefix = ["wait 710", *parameters({
                    "GLOBAL_RATE": rate, "GLOBAL_GUARD": "UNSAFE", "POLY": 6,
                    "OSC1_MODEL": model, "OSC1_P1": 95, "OSC1_P2": 85, "OSC1_P3": 80,
                    "F1_MODEL": "COMB",
                }), "wait 90", "usbwav take.wav"]
                for note in (0x35, 0x3c, 0x40, 0x43, 0x47, 0x49):
                    prefix += [f"midi USB 90 {note:02x} 60", "wait 15"]
                prefix += ["wait 100", "expect voices 6"]
                wavs = []
                for fail in (False, True):
                    script = prefix + (["expect worker_fail_once 1"] if fail else [])
                    script += ["wait 100", f"expect worker_replays {int(fail)}",
                               *parameters({"FM_2_1": 35}), "wait 50",
                               *parameters({"FM_TYPE_2_1": 1, "OSC1_P1": 10}), "wait 50",
                               *parameters({"OSC1_MODEL": "PULSE"}), "wait 80", "usbwavstop"]
                    fixture = folder / "audition.txt"
                    fixture.write_text("\n".join(script) + "\n")
                    result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
                    assert result.returncode == 0, (model, rate, result.stdout + result.stderr)
                    wavs.append((folder / "take.wav").read_bytes())
                assert wavs[0] == wavs[1], (model, rate)
    print("Worker rollback and replay match successful String/Comb and OSC1 audition output at both engine rates")

    dense = {f"OSC{k}_LEVEL": 72 for k in (1, 2, 3)}
    dense.update({f"FM_{i}_{j}": 60 for i in (1, 2, 3) for j in (1, 2, 3) if i != j})
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        for model in ("PLATE", "HALL") if overlap_trial else ("PLATE", "HALL", "ROOM", "SPRING", "SPACE"):
            settings = dense | {"GLOBAL_GUARD": "UNSAFE", "GLOBAL_CEILING": "8", "POLY": 6,
                                "REVERB_MODEL": model, "REVERB_MIX": 36}
            prefix = ["wait 710", *parameters(settings), "wait 90", "usbwav take.wav"]
            for note in range(53, 59):
                prefix.extend([f"midi USB 90 {note:02x} 60", "wait 8"])
            prefix += ["wait 90", "expect voices 6", "expect profile_start 1"]
            reference = None
            for chunk in range(5 if overlap_trial else 1):
                script = prefix + ([f"expect overlap_fail_{chunk} 1"] if chunk else [])
                script += ["wait 160", f"expect overlap_replays {int(bool(chunk))}", "expect profile_end 1"]
                script += [*parameters({"F3_ENABLE": 1, "GLOBAL_CPU2_FX": "PIPELINE"}), "expect profile_start 1", "wait 100", "expect profile_end 1"]
                script += ["midi USB B0 7B 00", "wait 250", "usbwavstop"]
                fixture = folder / "overlap.txt"
                fixture.write_text("\n".join(script) + "\n")
                result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
                assert result.returncode == 0, result.stdout + result.stderr
                overlaps = [int(n) for n in re.findall(r"FX OVERLAP BLOCKS (\d+)", result.stdout)]
                assert len(overlaps) == 2 and (overlaps[0] > 0) == overlap_trial and overlaps[1] == 0, overlaps
                wave = (folder / "take.wav").read_bytes()
                if not chunk:
                    reference = wave
                else:
                    assert wave == reference, (model, chunk)
    print("Plate and Hall replay match for every overlap slice" if overlap_trial else
          "All reverb models at six voices use the regular FX path")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), "--overlap" in sys.argv[2:])
