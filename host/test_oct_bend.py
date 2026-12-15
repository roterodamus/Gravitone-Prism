# SPDX-License-Identifier: GPL-3.0-only
"""Exercise MIDI and panel key gating and measure the rendered pitch at both engine rates."""
from array import array
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

from test_mpe import parameter, amplitude


def main(executable):
    script = ["wait 710", "listen", "tap GLO", "turn SELECT 1", "turn K1 1",
              "said OCT BEND FAST", "turn K2 -1", "said OCT BEND VERY FAST", "tap SAVE",
              "wait 200", "reboot", "wait 710", "key 7 down", "press OCT+", "wait 70",
              "expect oct_bend 1000", "release OCT+", "key 7 up", "wait 200",
              parameter(658, -12), parameter(659, 7)]
    for rate in range(2):
        script += [parameter(643, rate), "wait 100", "key 7 down", "wait 80"]
        for speed, ms in enumerate((5, 50, 100, 250, 500, 1000, 2000), 1):
            script += [parameter(665, speed), "wait 30"]
            for button, goal in (("OCT+", 1000), ("OCT-", -1000)):
                script.append(f"press {button}")
                if ms >= 100:
                    script += [f"wait {ms//2}", "expect oct_moving 1"]
                script += [f"wait {ms+25-(ms//2 if ms >= 100 else 0)}", f"expect oct_bend {goal}"]
                if speed == 1:
                    script += [f"usbwav {rate}-{goal}.wav", "wait 250", "usbwavstop"]
                script += [f"release {button}", f"wait {ms+25}", "expect oct_bend 0", "expect octave 0"]
        script += ["key 7 up", "wait 100"]
    script += [parameter(665, 3), "wait 40", "key 7 down", "key 9 down", "press OCT-",
               "key 7 up", "wait 130", "expect oct_bend -1000", "key 9 up", "wait 130",
               "expect oct_bend 0", "release OCT-", "expect octave 0",
               "midi USB 90 45 64", "wait 50", "press OCT+", "wait 150", "expect pitch_wheel 16383",
               "midi USB E0 00 30", "wait 50", "expect pitch_wheel 16383", "release OCT+",
               "wait 140", "expect pitch_wheel 6144", "midi USB E0 00 40", "wait 50",
               "expect octave 0", "key 7 down", "press OCT+", "wait 25", "press OCT-",
               "wait 50", "expect voices 0", "expect oct_bend 0", "release OCT+", "release OCT-",
               "wait 90", "expect voices 0", "expect octave 0", "key 7 up", parameter(665, 0),
               "wait 50", "key 7 down", "tap OCT+", "expect octave 1", "tap GLO",
               "press OCT-", "press OCT+", "wait 40", "expect voices 0", "release OCT-",
               "release OCT+", "key 7 up", "expect octave 1"]
    script += ["tap HOME", "tap OCT-", parameter(665, 7), "wait 50", "key 7 down",
               "press OCT+", "wait 100", "release OCT+", "wait 180", "expect oct_bend 0",
               "key 7 up", "expect octave 0", "midi USB B0 40 7F", "midi USB 90 45 64",
               "wait 50", "midi USB 80 45 00", "wait 40", "tap OCT-", "expect octave -1",
               "press OCT-", "wait 20", "press OCT+", "wait 50", "expect voices 0",
               "release OCT-", "release OCT+", "expect octave -1", "tap OCT+"]
    for setup in (["tap PLAY"], ["tap PLAY", parameter(613, 1)]):
        script += [*setup, "wait 60", "key 7 down", "wait 80", "press OCT+", "press OCT-",
                   "wait 100", "release OCT-", "release OCT+", "wait 600", "expect voices 0",
                   "expect octave 0", "key 7 up"]
    script += [parameter(613, 0), parameter(539, 80), "wait 50", "key 7 down", "wait 600",
               "press OCT-", "press OCT+", "wait 100", "usbwav silence.wav", "wait 800",
               "usbwavstop", "release OCT+", "release OCT-", "key 7 up"]
    script += ["reboot", "wait 710", parameter(665, 1), "wait 50"]
    for enter, check in [
        (["tap GLO"], "expect global_menu 1"),
        (["press GLO", "wait 500", "release GLO"], "expect global_menu 5"),
        (["turn PRESET 1"], "expect preset_bank 0"),
        (["press SAVE", "wait 500", "release SAVE"], "expect save_target 0"),
    ]:
        script += [*enter, check, "midi USB 90 40 60", "wait 50", "press OCT-",
                   "wait 120", "expect pitch_wheel 0", check, "release OCT-", "wait 60",
                   "expect pitch_wheel 8192", "midi USB 80 40 00", "wait 80", "tap HOME"]
    # A BEND-to-level patch must respond identically to the button and a real wheel.
    script += ["reboot", "wait 710", parameter(665, 1), parameter(659, 0), parameter(350, 15),
               parameter(351, 22), parameter(352, -100), "wait 100", "key 7 down", "wait 200"]
    for name, action in [("dry", "wait 30"), ("panel", "press OCT+"),
                         ("wheel", "midi USB E0 7F 7F")]:
        script += [action, "wait 150", f"usbwav {name}.wav", "wait 200", "usbwavstop"]
        if name == "panel":
            script += ["release OCT+", "wait 100"]
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        fixture = folder / "bend.txt"
        fixture.write_text("\n".join(script) + "\n")
        result = subprocess.run([executable, fixture, folder], cwd=folder, capture_output=True, text=True)
        assert not result.returncode, result.stdout + result.stderr
        def peak(name):
            with wave.open(str(folder / f"{name}.wav")) as wav:
                return max(map(abs, array("h", wav.readframes(wav.getnframes()))))
        assert peak("dry") > 100 and peak("panel") == peak("wheel") == 0, [peak(k) for k in ("dry", "panel", "wheel")]
        with wave.open(str(folder / "silence.wav")) as wav:
            assert not any(wav.readframes(wav.getnframes())), "panic left an audible tail"
        for rate in range(2):
            for goal, note in ((-1000, 48), (1000, 67)):
                with wave.open(str(folder / f"{rate}-{goal}.wav")) as wav:
                    samples = array("h", wav.readframes(wav.getnframes()))[::wav.getnchannels()]
                assert amplitude(samples, 440 * 2 ** ((note-69)/12)) > 5 * amplitude(samples, 261.63)
    print("OCT bend speeds, pitch, persistence, release, key gating and panic passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
