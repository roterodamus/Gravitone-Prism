# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the actual preset encoder while carrying six sounding notes."""
from pathlib import Path
import sys
import tempfile

from test_banks import Client, ServeLink
from test_companion import ROOT


def main(executable):
    with tempfile.TemporaryDirectory() as folder:
        link = ServeLink([str(Path(executable).resolve()), "--serve", folder])

        def turn(delta):
            link.cmd(f"turn 2 {delta}")
            link.run(90)

        def expect(field, count):
            answer = link.cmd(f"expect {field} {count}")
            assert f"  ok {field} == {count}" in answer, answer

        try:
            link.run(750)
            device = Client(link)
            bank = next(f for f in device.files() if f["name"] == "bank-A")
            device.write(bank["index"], (ROOT / "patches/factory/bank-A.prb").read_bytes())
            device.set(645, 1)  # Unsafe
            device.set(642, 10)  # Six copies
            turn(1)
            turn(63)
            turn(3)  # First empty slot after the factory bank
            for slot in (4, 36, 43, 44, 63, 65):
                for note in range(53, 59):
                    link.cmd(f"midi 60{note:02x}9009")
                link.run(150)
                expect("voices", 6)
                turn(slot - 66)
                expect("effective", 4)
                expect("voices", 4)
                link.cmd("midi 0078b00b")
                link.run(80)
                expect("voices", 0)
                turn(66 - slot)
                expect("effective", 6)
            assert device.get([642, 645]) == {642: 10, 645: 1}
        finally:
            link.close()


if __name__ == "__main__":
    main(sys.argv[1])
