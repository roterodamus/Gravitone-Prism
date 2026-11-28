<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Hardware test

## M0

Back up the installed firmware's settings with its own tool. Open the extracted installer's `install/index.html` in Chrome or Edge and connect the FM-1 using USB. Keep the cable connected until the device reboots. Report each failure with what you saw or heard.

- [ ] From the working InfeKt fork, flash PRISM-FM1 using the updated offline installer. Leave m-bootloader unchecked for this first retry. If the transfer stops again, capture the page log and FM-1 screen before recovery.
- [ ] Confirm the PRISM-FM1 splash and the PLAY page appear.
- [ ] Play a panel key and let it go. Report the CPU percentage with a key held and whether XRUN appears.
- [ ] Confirm K1–K4 show names and values on PLAY. Turn them and confirm the values change.
- [ ] Turn MASTER down to silence and back up while playing.
- [ ] Send a USB MIDI note-on and note-off. Confirm a tone starts and stops.
- [ ] Press GLO to open Bluetooth MIDI pairing. If a BLE keyboard is available, select it, press SAVE and play a note.
- [ ] Return with HOME, change LEVEL, press SAVE and power cycle. Confirm the saved value returns.
- [ ] Optional on Puya flash, after the first install succeeds and you have a backup. Reinstall with **Also install m-bootloader** selected and check that holding PLAY at power-on opens its recovery menu.
- [ ] Use **Back to the stock firmware** in the installer with the downloaded M-VAVE .fwsc. Confirm stock boots.
