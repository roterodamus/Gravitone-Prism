#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render stereo audition clips with the firmware DSP."""
import math
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[1]
LEGACY = ("classic", "plate", "hall", "room")
MODELS = LEGACY + ("spring", "space")
FIXTURES = ("impulse", "chord", "drum", "pad", "pluck")


def render_auditions(folder, models=MODELS, legacy=False):
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        renderer = Path(work) / "render-reverb"
        engine = ROOT / "firmware/engine"
        subprocess.run(
            [os.environ.get("CC", "cc"), "-std=c11", "-O2", "-ffp-contract=off", f"-DPRISM_ALT_REVERB={int(legacy)}",
             "-I", str(engine), "-I", str(ROOT / "third_party/fm1-base/include"),
             str(ROOT / "host/render_reverb.c"), str(engine / "synth.c"),
             "-lm", "-o", str(renderer)], check=True)
        if not legacy:
            long = folder / "extended"
            long.mkdir(exist_ok=True)
            for name in models[1:]:
                for source in ("pluck", "pad"):
                    pcm = subprocess.check_output([renderer, str(MODELS.index(name)),
                                                   str(FIXTURES.index(source)), "extended"])
                    with wave.open(str(long / f"{name}-{source}.wav"), "wb") as track:
                        track.setparams((2, 2, 44100, 0, "NONE", "not compressed"))
                        track.writeframes(pcm)
        for name in models:
            model = MODELS.index(name)
            for fixture, source in enumerate(FIXTURES):
                pcm = subprocess.check_output([renderer, str(model), str(fixture)])
                if source == "impulse":
                    # One common gain makes the quiet wet-only responses easy to hear.
                    pcm = b"".join(struct.pack("<h", max(-32768, min(32767, gain * 24)))
                                   for gain, in struct.iter_unpack("<h", pcm))
                with wave.open(str(folder / f"{name}-{source}.wav"), "wb") as track:
                    track.setparams((2, 2, 44100, 0, "NONE", "not compressed"))
                    track.writeframes(pcm)


def match_levels(folder):
    # A common RMS target per fixture, lowered if any comparison would clip.
    for source in FIXTURES:
        takes = {}
        for root in (folder, folder / "legacy"):
            for name in (MODELS if root == folder else LEGACY):
                path = root / f"{name}-{source}.wav"
                with wave.open(str(path), "rb") as track:
                    samples = list(struct.iter_unpack("<h", track.readframes(track.getnframes())))
                pcm = [value for value, in samples]
                rms = math.sqrt(sum(x*x for x in pcm) / len(pcm))
                takes[path] = pcm, rms
        target = min(3200, *(30000*rms/max(map(abs, pcm)) for pcm, rms in takes.values()))
        for path, (pcm, rms) in takes.items():
            dest = folder / "matched" / path.relative_to(folder)
            dest.parent.mkdir(parents=True, exist_ok=True)
            with wave.open(str(dest), "wb") as track:
                track.setparams((2, 2, 44100, 0, "NONE", "not compressed"))
                track.writeframes(b"".join(struct.pack("<h", round(x * target / rms)) for x in pcm))


if __name__ == "__main__":
    render_auditions(ROOT / "build/audition")
    render_auditions(ROOT / "build/audition/legacy", LEGACY, legacy=True)
    match_levels(ROOT / "build/audition")
