#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise real preset navigation with sparse banks and compare LCD pixels."""
from pathlib import Path
import sys

from test_banks import Client, ServeLink, bank, patch
from test_panel import REFERENCE, compare


def main(executable, folder):
    folder.mkdir(parents=True, exist_ok=True)
    records = {0: "First Light", 1: "Glass Harp", 13: "Twin Comet", 14: "Pixel Whistle",
               15: "Aftertouch Arc", 16: "Wheel Anthem", 126: "Night Bells", 127: "Last Orbit"}
    image = bank({index: patch(name, {1: 70}) for index, name in records.items()})
    link = ServeLink([str(executable), "--serve", str(folder)])
    try:
        link.run(750)
        device = Client(link)
        for bank_file in device.files()[1:]:
            device.write(bank_file["index"], image)
        assert device.get([1]) == {1: 25}

        def expect(field, value):
            assert f"  ok {field} == {value}" in link.cmd(f"expect {field} {value}")

        def turn(n):
            link.cmd(f"turn 2 {n}")
            link.run(45)

        def tap(mask):
            link.cmd(f"buttons {mask}")
            link.run(45)
            link.cmd("buttons 0")
            link.run(45)

        def shot(name, golden=None, full=False):
            expect("preset_fixture_full" if full else "preset_fixture", 1)
            path = folder / f"{name}_240x240.png"
            link.cmd(f"shot {path.name}")
            if golden:
                differences = compare(path, golden, folder / f"{name}-diff.png")
                assert differences == 0, f"{name} differs in {differences} pixels"
            return path

        turn(1)
        expect("patch_slot", 0)
        assert device.get([1]) == {1: 70}
        turn(15)
        for b, letter in enumerate("ABCD"):
            expect("preset_bank", b)
            expect("patch_slot", b * 128 + 15)
            name = f"preset_menu_bank_{letter}"
            shot(name, REFERENCE / f"{name}_240x240.png")
            if b < 3:
                tap(1 << 13)
        tap(1 << 12)
        expect("preset_bank", 2)
        turn(-15)
        for name, cursor in (("wrap_start", 0), ("wrap_end", 127), ("wrap_126", 126)):
            expect("patch_slot", 256 + cursor)
            stem = "preset_menu_bank_C_" + name
            gold = REFERENCE / f"{stem}_240x240.png"
            partial = shot(stem, gold)
            shot(stem + "_full", partial, full=True)
            if cursor != 126:
                turn(-1)
        turn(20)
        expect("patch_slot", 256 + 18)
        assert device.get([1, 45]) == {1: 25, 45: 8}
        stem = "preset_menu_bank_C_empty_selected"
        shot(stem, REFERENCE / f"{stem}_240x240.png")
        assert device.set(1, 63) == 63
        tap(1 << 6)
        expect("preset_bank", -1)
        turn(1)
        expect("patch_slot", 256 + 18)
        assert device.get([1]) == {1: 63}
        tap(1 << 13)
        expect("patch_slot", 384 + 18)
        assert device.get([1]) == {1: 25}
        print("Preset browsing, wrap, empty-slot recall, bank switching and partial redraws passed")
    finally:
        link.close()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
