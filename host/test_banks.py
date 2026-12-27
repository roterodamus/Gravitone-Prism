#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise real companion file requests and the A/B bank store in the host simulator."""
import os
from pathlib import Path
import struct
import sys
from time import perf_counter
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "third_party/fm1-base/tools"))
from fm1_companion import Client, CompanionError, ServeLink

SLOTS = 128
ROOM = 32736


def patch(name, values):
    params = sorted(values.items())
    data = struct.pack("<4sHH16sHH", b"PRP1", 1, 0, name.encode("ascii"), len(params), 0)
    data += b"".join(struct.pack("<Hh", k, v) for k, v in params)
    return data + struct.pack("<I", zlib.crc32(data))


def bank(slots):
    records = [slots.get(i, b"") for i in range(SLOTS)]
    return struct.pack("<4sHH128H", b"PRB1", 1, SLOTS, *map(len, records)) + b"".join(records)


def main(exe):
    os.chdir(exe.parent)
    link = ServeLink([str(exe), "--serve"])
    try:
        device = Client(link)
        link.run(750)
        info = device.hello()
        assert info["extras"]["patches"] == "prism/1" and info["extras"]["slots"] == "128"
        files = {f["name"]: f for f in device.files()}
        assert list(files) == ["settings", "bank-A", "bank-B", "bank-C", "bank-D"]
        print("M6 companion bank rooms", [files["bank-" + b]["room"] for b in "ABCD"])
        assert all(files["bank-" + b]["room"] == ROOM for b in "ABCD")
        a, d = files["bank-A"]["index"], files["bank-D"]["index"]
        full = bank({i: patch(f"FULL {i}", {k: i + 1 for k in range(800, 855)}) for i in range(SLOTS)})
        assert len(full) == 32520
        start = perf_counter()
        assert device.write(a, full) == 0
        assert device.read(a) == full
        print(f"M6 all 128 slots at 252 bytes each, host write + readback {(perf_counter()-start)*1000:.1f} ms")
        old = bank({0: patch("BELL", {1: 82, 9: 65, 999: 17}), 127: patch("LAST", {})})
        assert device.write(a, old, chunk=37) == 0
        assert device.read(a) == old
        assert device.write(d, old) == 0
        excepted = bytearray(old)
        excepted[-1] ^= 1
        try:
            device.write(a, excepted, chunk=43)
        except CompanionError:
            pass
        else:
            raise AssertionError("Invalid patch CRC accepted")
        assert device.read(a) == old
        # Crossing sector and frame boundaries in an incomplete transfer leaves the previous bank visible.
        wide = bank({i: patch(f"WIDE {i}", {k: i + 1 for k in range(800, 904)}) for i in range(64)})
        assert 4096 < len(wide) < ROOM
        device.write(a, wide, stop_after=4608)
        assert device.read(a) == old and device.read(d) == old
        assert device.write(a, wide) == 4608
        assert device.read(a) == wide and device.read(d) == old
        assert device.write(a, old) == 0
        link.cmd("midi 0x643c9009")
        link.run(30)
        try:
            device.write(a, wide)
        except CompanionError as error:
            assert error.code == "busy", error
        else:
            raise AssertionError("Bank write accepted while a note was held")
        link.cmd("midi 0x003c8008")
        link.run(30)
        assert device.read(a) == old
        assert device.get([1, 9]) == {1: 25, 9: 100}
        assert device.get([645])[645] == 1  # GLO Guard starts in Unsafe.
        assert device.set(645, 0) == 0
        assert device.set(646, 3) == 3
        link.cmd("turn 2 1")
        link.run(100)
        assert any("preset_bank == 0" in line for line in link.cmd("expect preset_bank 0"))
        assert device.get([645, 646]) == {645: 0, 646: 3}  # Patch recall leaves the live guard choice intact.
        assert device.get([650, 651]) == {650: 2, 651: 55}
        assert device.get([1, 9, 45]) == {1: 82, 9: 65, 45: 4}
        assert any("patch_slot == 0" in line for line in link.cmd("expect patch_slot 0"))
        device.set(1, 71)
        assert device.set(651, 77) == 77
        assert device.get([658, 659]) == {658: -2, 659: 2}
        assert device.set(658, -12) == -12 and device.set(659, 7) == 7
        for _ in range(2):
            link.cmd("buttons 128")
            link.run(100)
            link.cmd("buttons 0")
            link.run(100)
        image = device.read(a)
        assert image == bank({0: patch("BELL", {1: 71, 9: 65, 651: 77, 658: -12, 659: 7}), 127: patch("LAST", {})})
        assert device.read(d) == old
        device.delete(d)
        assert device.read(d) == bank({})
        assert device.read(a) == image
        link.cmd("turn 2 1")  # Reopen the preset browser on the saved patch.
        link.run(100)
        link.cmd("turn 2 -1")
        link.run(100)
        assert any("patch_slot == 127" in line for line in link.cmd("expect patch_slot 127"))
        assert device.get([1, 9]) == {1: 25, 9: 100}
        print("Patch banks passed sparse/dense reads, slot save, unknown IDs, CRC rejection, resume and clear")
    finally:
        link.close()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
