# SPDX-License-Identifier: GPL-3.0-only
"""Measure dry patch trim through the actual USB output, with compression off."""
from array import array
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

from test_mpe import parameter


def main(executable):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        script = ["wait 750", parameter(1, 8), parameter(550, 0), "midi USB 90 45 64", "wait 800"]
        gains = [0, -18, -6, 6, 18, 0]
        for i, gain in enumerate(gains):
            script += [parameter(666, gain), "wait 100", f"usbwav {i}.wav", "wait 400", "usbwavstop"]
        # Exercise every setting for over ten seconds with a sustained six-note chord.
        script += [f"midi USB 90 {key:02x} 70" for key in (48, 52, 55, 60, 64)]
        script += ["usbwav sweep.wav"]
        for db in range(-18, 19):
            script += [parameter(666, db), "wait 280"]
        script += ["usbwavstop", "midi USB b0 78 00", parameter(666, 0), "wait 100",
                   "tap FX", "turn SELECT 9", "turn K4 6", "wait 80", "tap SAVE", "wait 250",
                   "reboot", "wait 780", "listen", "tap FX", "turn SELECT 9", "wait 100",
                   "said COMP DYNAMICS ATTACK 12ms, RELEASE 100ms, KNEE 6dB, PATCH GAIN 6dB"]
        fixture = folder / "gain.txt"
        fixture.write_text("\n".join(script) + "\n")
        subprocess.run([executable, fixture, folder], cwd=folder, check=True)
        for i, gain in enumerate(gains):
            with wave.open(str(folder / f"{i}.wav")) as track:
                samples = array("h", track.readframes(track.getnframes()))
            if sys.byteorder != "little":
                samples.byteswap()
            power = sum(s*s for s in samples) / len(samples)
            if not i:
                reference = power
            measured = 10 * math.log10(power / reference)
            assert abs(measured - gain) < 0.15, (gain, measured)
        with wave.open(str(folder / "sweep.wav")) as track:
            samples = array("h", track.readframes(track.getnframes()))
        if sys.byteorder != "little":
            samples.byteswap()
        assert 0 < max(map(abs, samples)) < 32768
        assert abs(sum(samples) / len(samples)) < 100
        print("Dry patch gain and unity reset passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
