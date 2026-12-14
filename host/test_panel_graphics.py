#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check waveform silhouettes and cross-column envelope plots on live panel pages."""
import json
from pathlib import Path
import sys

from test_banks import Client, ServeLink
from test_panel import ROOT, SIZE, panel


def main(executable, folder):
    folder.mkdir(parents=True, exist_ok=True)
    fields = {p["key"]: p for p in json.loads((ROOT / "web/params.json").read_text())["parameters"]}
    link = ServeLink([str(executable), "--serve", str(folder)])
    try:
        device = Client(link)
        link.run(750)

        def crop(label, x, y, width, height):
            name = label + ".png"
            link.cmd("shot " + name)
            pixels = panel(folder / name)
            return tuple(pixels[row * SIZE + col]
                         for row in range(y, y + height) for col in range(x, x + width))

        def set_value(key, value):
            assert device.set(fields[key]["id"], value) == value
            link.run(50)

        def tap(button):
            mask = {"SEL": 2, "ENV": 4, "LFO": 8}[button]
            link.cmd(f"buttons {mask}")
            link.run(40)
            link.cmd("buttons 0")
            link.run(40)

        def select(delta):
            link.cmd(f"turn 0 {delta}")
            link.run(50)

        for button, key, column in (("SEL", "OSC1_MODEL", 0), ("LFO", "SHAPE", 2)):
            tap(button)
            images = set()
            for model in range(fields[key]["max"] + 1):
                set_value(key, model)
                image = crop(f"{key}-{model}", 20 + column * 55, 107, 34, 23)
                assert len(set(image)) == 2, (key, model)
                images.add(image)
            assert len(images) == fields[key]["max"] + 1, key

        for lfo in range(1, 4):
            if lfo > 1:
                tap("LFO")
            select(3)
            before = crop(f"lfo{lfo}-env", 12, 75, 216, 87)
            set_value(f"LFO{lfo}_ENV_AMT", 100)
            assert before != crop(f"lfo{lfo}-env-amount", 12, 75, 216, 87)

        for group, attack, slope, pages in (
            ("amp", "ATTACK", "AMP_SLOPE_A", 4),
            ("filter", "FENV_ATTACK", "FENV_SLOPE_A", 4),
            ("env3", "ENV3_ATTACK", "ENV3_SLOPE_A", 4),
            ("env4", "ENV4_ATTACK", "ENV4_SLOPE_A", 4),
            ("env5", "ENV5_ATTACK", "ENV5_SLOPE_A", 5),
        ):
            tap("ENV")
            before = crop(group, 12, 75, 216, 87)
            set_value(attack, 93)
            attack_view = crop(group + "-attack", 12, 75, 216, 87)
            assert before != attack_view, group
            set_value(slope, 100)
            curve = crop(group + "-curve", 12, 75, 216, 87)
            assert attack_view != curve, group
            for i in range(1, pages):
                select(1)
                assert curve == crop(f"{group}-setup-{i}", 12, 75, 216, 87), (group, i)
        print("All oscillator and LFO icons, envelope edits and setup-page graphs passed")
    finally:
        link.close()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
