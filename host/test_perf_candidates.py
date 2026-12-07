#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check prepared performance candidates at matched loads and inject overlap failures."""

from array import array
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import wave

from fm1_companion import INST, PARAMS, PQ_SET
from profile_m89 import load_patches

root = Path(__file__).resolve().parents[1]
out = root / "build/perf-next"
fields = {p["key"]: p for p in json.loads((root / "web/params.json").read_text())["parameters"]}
dense = {f"OSC{k}_LEVEL": 72 for k in (1, 2, 3)}
dense.update({f"FM_{i}_{j}": 60 for i in (1, 2, 3) for j in (1, 2, 3) if i != j})

def settings(params):
    for name, value in params.items():
        field = fields[name]
        if isinstance(value, str):
            value = field["min"] + field["enum"].index(value)
        packet = INST.frame(PARAMS, struct.pack("<BHi", PQ_SET, field["id"], value))
        yield "sysex " + packet.hex()

def run(exe, tag, patch, copies, edits, fail=0):
    folder = out / "audio" / tag
    folder.mkdir(parents=True, exist_ok=True)
    sequence = ["wait 710", *settings(patch | {"GLOBAL_CEILING": 7, "GLOBAL_GUARD": patch.get("GLOBAL_GUARD", 1), "POLY": copies}),
                "wait 90", "usbwav take.wav"]
    for note in range(53, 53 + copies):
        sequence.extend([f"midi USB 90 {note:02x} 60", "wait 8"])
    sequence.extend(["wait 90", f"expect voices {copies}", "expect profile_start 1"])
    if fail == "output":
        sequence.append("expect output_fail_once 1")
    elif fail:
        sequence.append(f"expect overlap_fail_{fail} 1")
    sequence += ["wait 140", "expect profile_end 1"]
    if fail == "output":
        sequence.append("expect output_replays 1")
    elif fail:
        sequence.append("expect overlap_replays 1")
    for edit in edits:
        sequence += [*settings(edit), "wait 107"]
    sequence += ["midi USB 90 44 66", "wait 111", "midi USB B0 7B 00", "wait 400", "usbwavstop"]
    fixture = folder / "test.txt"
    fixture.write_text("\n".join(sequence) + "\n")
    result = subprocess.run([exe, fixture, folder], cwd=folder, text=True, capture_output=True)
    assert result.returncode == 0, (tag, result.stdout[-3000:], result.stderr)
    with wave.open(str(folder / "take.wav")) as audio:
        return array("h", audio.readframes(audio.getnframes())), result.stdout

def compare(candidate, label, patch, copies, edits, tolerance=0, overlap=False):
    a, _ = run(baseline, label + "-baseline", patch, copies, edits)
    b, sb = run(candidate, label + "-trial", patch, copies, edits)
    assert len(a) == len(b), label
    delta = max(abs(x-y) for x,y in zip(a,b))
    assert delta <= tolerance, (label, delta)
    print(label, "peak PCM delta", delta, re.findall(r"M8 FAST .*|M87 KERNEL .*|FX OVERLAP BLOCKS .*", sb), flush=True)
    if label == "mixed-D016":
        assert any(int(samples) > 0 for samples in re.findall(r"M8 PERF FAST \d+ (\d+)", sb))
    if overlap:
        assert int(re.search(r"FX OVERLAP BLOCKS (\d+)", sb)[1]) > 0
        for fail in range(1, 1 + 256 // int(name.removeprefix("overlap"))):
            faulty, _ = run(candidate, label + f"-fail-{fail}", patch, copies, edits, fail)
            assert b == faulty, (label, fail)

if __name__ == "__main__":
    stored = dict(load_patches(Path(sys.argv[2]), fields)) if len(sys.argv) > 2 else {}
    name = sys.argv[1]
    candidate = out / name / "build/host/gravitone prism_host"
    baseline = out / "baseline/build/host/gravitone prism_host"
    if name == "mixed":
        compare(candidate, name + "-D016", stored["D016"], 2, [{"F1_FM_SRC": 7, "F1_FM_AMT": 45}, {"OSC3_MODEL": "SINE"},
                                                               {"OSC3_MODEL": "PHASE DIST", "F1_FM_AMT": 0}])
    elif name == "osc":
        for model in ("SUPERSAW", "FORMANT"):
            for note_shape in (0, 100):
                compare(candidate, name + model + str(note_shape), {"OSC1_MODEL": model, "OSC1_P1": note_shape,
                        "OSC1_P2": 100}, 8, [{"OSC1_P2": 0}, {"OSC1_P2": 64}])
    elif name == "reverb":
        for model in ("PLATE", "HALL"):
            for voices in (4, 20):
                compare(candidate, f"{name}-{model}-{voices}", dense | {"REVERB_MODEL": model, "REVERB_MIX": 36,
                        "REVERB_MODULATION": 48}, voices, [{"REVERB_MODULATION": 0}, {"REVERB_SIZE": 81}])
    elif name == "compact":
        for patch in ("C017", "C097", "C113", "D016"):
            compare(candidate, name + patch, stored[patch], 2, [{"MACRO1": 90}, {"CUTOFF": 65}])
    else:
        for model in ("CLASSIC", "PLATE", "HALL"):
            compare(candidate, name + model, dense | {"F3_ENABLE": 1, "F3_CUTOFF": 67, "F3_ENV": 18,
                    "F3_RESONANCE": 45, "DIST_TYPE": "HARD", "DIST_INTENSITY": 55, "DIST_MIX": 60,
                    "REVERB_MIX": 36, "REVERB_MODEL": model}, 20, [{"F3_CUTOFF": 48}, {"REVERB_MODULATION": 100}], 2, True)
