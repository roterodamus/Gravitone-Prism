#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare the Save Patch references and verify real bank writes with the simulator."""
from pathlib import Path
import struct
import sys

from test_banks import Client, ServeLink, bank, patch
from test_panel import REFERENCE, compare


def main(executable, folder):
    folder.mkdir(parents=True, exist_ok=True)
    names = {0:"First Light", 1:"Glass Harp", 13:"Twin Comet", 14:"Pixel Whistle", 15:"Aftertouch Arc",
             16:"Wheel Anthem", 30:"StrottingBass", 31:"WWWWWWWWWWWWWWWW", 126:"Night Bells", 127:"Last Orbit"}
    image = bank({i: patch(name, {1:70}) for i, name in names.items()})
    link = ServeLink([str(executable), "--serve", str(folder)])
    try:
        link.run(750)
        device = Client(link)
        indices = [f["index"] for f in device.files()[1:]]
        for index in indices:
            device.write(index, image)

        def expect(field, value):
            assert f"  ok {field} == {value}" in link.cmd(f"expect {field} {value}")

        def turn(knob, n):
            link.cmd(f"turn {knob} {n}")
            link.run(45)

        def tap(mask, ms=45):
            link.cmd(f"buttons {mask}")
            link.run(ms)
            link.cmd("buttons 0")
            link.run(45)

        def shot(name, golden=None, full=False):
            expect("save_fixture_full" if full else "save_fixture", 1)
            path = folder / f"{name}_240x240.png"
            link.cmd(f"shot {path.name}")
            if golden:
                differences = compare(path, golden, folder / f"{name}-diff.png")
                assert differences == 0, f"{name} differs in {differences} pixels"
            return path

        def reference(suffix):
            name = "save_page_" + suffix
            return shot(name, REFERENCE / f"{name}_240x240.png")

        def record(slot, data):
            lengths = struct.unpack_from("<128H", data, 8)
            offset = 264 + sum(lengths[:slot])
            return data[offset:offset + lengths[slot]]

        turn(2, 1)
        turn(2, 30)
        tap(1 << 7, 550)
        expect("save_target", 30)
        turn(2, -15)
        turn(4, 8)
        for b, letter in enumerate("ABCD"):
            expect("save_target", b * 128 + 15)
            reference(f"bank_{letter}")
            tap(1 << 13)
        expect("save_target", 15)  # D wraps to A.
        tap(1 << 12)
        expect("save_target", 399)  # A wraps to D.
        tap(1 << 12)
        expect("save_target", 271)

        tap(1 << 7)
        expect("save_confirm", 1)
        assert device.read(indices[2]) == image
        confirm = reference("confirm")
        turn(2, 5)
        turn(3, 5)
        turn(4, 4)
        turn(5, 1)
        tap(1 << 13)
        tap(1 << 1)
        expect("save_target", 271)
        shot("confirm_inputs_ignored", confirm)
        tap(1 << 6)
        expect("save_confirm", 0)
        shot("confirm_cancelled", REFERENCE / "save_page_bank_C_240x240.png")
        turn(2, 2)
        reference("empty_slot")
        turn(4, 99)
        reference("cursor_end")
        turn(4, -5)
        turn(2, -18)
        expect("save_target", 383)
        reference("wrap_127")
        turn(2, 1)
        expect("save_target", 256)
        reference("wrap_000")
        turn(2, 17)
        turn(4, -99)
        turn(5, -1)  # No backspace at position zero.
        turn(5, 1)
        turn(3, 1)  # Change S to T after the inserted space.
        turn(5, -1)
        turn(4, 99)
        turn(3, 1)  # Append ! after the last letter.
        tap(1 << 7)
        expect("save_target", -1)
        expect("patch_slot", 273)
        updated = device.read(indices[2])
        assert record(17, updated) == patch("TtrottingBass!", {1:70})
        assert record(15, updated) == record(15, image)

        tap(1 << 7)  # Quick save still requires confirmation on the patch's own slot.
        expect("save_confirm", 1)
        tap(1 << 6)
        expect("save_confirm", 0)
        tap(1 << 6)
        expect("save_target", -1)
        assert device.read(indices[2]) == updated

        tap(1 << 7, 550)
        turn(2, -2)
        tap(1 << 7)
        expect("save_confirm", 1)
        assert device.read(indices[2]) == updated
        tap(1 << 7)
        expect("patch_slot", 271)
        after = device.read(indices[2])
        assert record(15, after) == record(17, updated)
        assert record(17, after) == record(17, updated)
        assert all(device.read(index) == image for index in (indices[0], indices[1], indices[3]))
        turn(2, 1)
        tap(1 << 12)
        tap(1 << 12)
        turn(2, 16)
        tap(1 << 7, 550)
        expect("save_target", 31)
        turn(4, 99)
        wide = shot("wide_name_at_end")
        turn(3, 1)
        turn(5, 1)
        shot("wide_name_still_full", wide)
        turn(5, -1)
        turn(3, 1)
        turn(2, 1)
        tap(1 << 7)
        assert record(32, device.read(indices[0])) == patch("WWWWWWWWWWWWWWW!", {1:70})
        # Writing settings with a dirty patch selected must leave that patch's bank byte-identical.
        saved_bank = device.read(indices[0])
        tap(1 << 1)  # SEL
        turn(4, 1)
        tap(1 << 5)  # GLO
        expect("global_menu", 1)
        turn(4, 1)
        tap(1 << 7)
        expect("global_menu", 1)
        assert device.read(indices[0]) == saved_bank
        print("Save controls, sparse and wrapped slots, cancel, confirmed bank write and Settings SAVE passed")
    finally:
        link.close()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
