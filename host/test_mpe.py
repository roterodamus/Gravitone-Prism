#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise lower-zone MIDI through the simulator and inspect rendered pitch."""
from array import array
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "third_party/fm1-base/tools"))
from fm1_companion import INST, PARAMS, PQ_SET


def parameter(pid, value):
    body = struct.pack("<BHi", PQ_SET, pid, value)
    return "sysex " + INST.frame(PARAMS, body).hex()


def amplitude(signal, hz):
    factor = 2 * math.cos(2 * math.pi * hz / 44100)
    a = b = 0
    for sample in signal:
        a, b = sample + factor * a - b, a
    return math.sqrt(max(0, a*a + b*b - factor*a*b))


def main(executable):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        script = [
            "wait 710", parameter(663, 1), parameter(664, 12),
            "wait 30", "midi USB 91 45 64", "midi USB 92 40 64", "wait 90",
            "expect voices 2", "usbwav center.wav", "wait 200", "usbwavstop",
            "midi USB E1 7F 7F", "wait 90", "usbwav bent.wav", "wait 200", "usbwavstop",
            parameter(350, 26), parameter(351, 22), parameter(352, -80),
            parameter(355, 27), parameter(356, 22), parameter(357, -20),
            "wait 90", "usbwav expression-base.wav", "wait 200", "usbwavstop",
            "midi USB D1 70 00", "wait 90", "usbwav pressure.wav", "wait 200", "usbwavstop",
            "midi USB B2 4A 7F", "wait 90", "usbwav slide.wav", "wait 200", "usbwavstop",
            "expect voices 2",
            "midi USB B0 7B 00", "wait 300", "expect voices 0",
            parameter(663, 0), "wait 30", "midi USB 90 45 64", "wait 100", "expect voices 1",
        ]
        fixture = folder / "test.txt"
        fixture.write_text("\n".join(script) + "\n")
        result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
        assert result.returncode == 0, result.stdout + result.stderr

        def audio(name):
            with wave.open(str(folder / name)) as capture:
                return array("h", capture.readframes(capture.getnframes()))[::capture.getnchannels()]

        center = audio("center.wav")
        bent = audio("bent.wav")
        assert amplitude(center, 440) > 5 * amplitude(center, 880)
        assert amplitude(bent, 880) > 5 * amplitude(bent, 440)
        assert 0.8 < amplitude(bent, 329.63) / amplitude(center, 329.63) < 1.2
        expression = audio("expression-base.wav")
        pressure = audio("pressure.wav")
        slide = audio("slide.wav")
        assert amplitude(pressure, 880) < 0.5 * amplitude(expression, 880)
        assert 0.85 < amplitude(pressure, 329.63) / amplitude(expression, 329.63) < 1.15
        assert amplitude(slide, 329.63) < 0.93 * amplitude(pressure, 329.63)
        assert 0.85 < amplitude(slide, 880) / amplitude(pressure, 880) < 1.15
    print("MPE member bend, pressure, slide, note isolation, master panic and legacy note-on passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
