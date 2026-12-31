# SPDX-License-Identifier: GPL-3.0-only
"""Custom ON, TIE, TIE, REST, TIE at 120 BPM with a short gate."""
from pathlib import Path
import subprocess
import sys
import tempfile

from test_mpe import parameter

with tempfile.TemporaryDirectory() as temp:
    fixture = Path(temp) / "slide.txt"
    for mode, arp_type, slide in [(4, 0, True), (0, 0, False), (4, 6, False)]:
        settings = {45: 1, 76: mode, 81: 100, 82: 1, 613: 1, 614: arp_type, 617: 50,
                    622: 5, 626: 3, 627: 3, 628: 0, 629: 3}
        script = ["wait 750", *(parameter(k, v) for k, v in settings.items()), "wait 50",
                  "midi USB 90 3c 60", "midi USB 90 43 60", "wait 90", "expect arp_pitch 60",
                  "wait 65", f"expect arp_pitch {67 if slide else 60}", f"expect arp_gliding {int(slide)}",
                  "expect arp_notes 1", "wait 125", "expect arp_pitch 60",
                  f"expect arp_gliding {int(slide)}", "wait 130", "expect arp_notes 0",
                  "wait 125", "expect arp_notes 0", "wait 110", "expect arp_notes 1",
                  "expect arp_gliding 0", "midi USB 80 3c 00", "midi USB 80 43 00",
                  "wait 50", "expect arp_notes 0"]
        fixture.write_text("\n".join(script) + "\n")
        subprocess.run([Path(sys.argv[1]).resolve(), fixture, temp], check=True)
