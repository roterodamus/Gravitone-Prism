#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render stereo audition clips with the firmware DSP."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[1]
MODELS = ("classic", "plate", "hall", "room")
FIXTURES = ("impulse", "chord", "drum", "pad")


def render_auditions(folder, models=MODELS):
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        renderer = Path(work) / "render-reverb"
        engine = ROOT / "firmware/engine"
        subprocess.run(
            [os.environ.get("CC", "cc"), "-std=c11", "-O2", "-ffp-contract=off", "-DPRISM_ALT_REVERB=1",
             "-I", str(engine), "-I", str(ROOT / "third_party/fm1-base/include"),
             str(ROOT / "host/render_reverb.c"), str(engine / "synth.c"),
             "-lm", "-o", str(renderer)], check=True)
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


if __name__ == "__main__":
    render_auditions(ROOT / "build/audition")
