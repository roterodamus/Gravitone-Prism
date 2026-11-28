<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Hardware test

## M0

The owner confirmed the classic PRISM-FM1 install, the panel and persistence checks, Bluetooth pairing page access, and USB and TRS MIDI input. The CPU meter showed 1–2%. Their FM-1 reports `B36014` (UC25HQ80) and already runs m-bootloader. The website’s optional bootloader write is limited to Puya flash. Stock restore is deferred on this unit to preserve the installed bootloader.

Back up the installed firmware's settings with its own tool. Open the extracted installer's `install/index.html` in Chrome or Edge and connect the FM-1 using USB. Keep the cable connected until the device reboots. Report each failure with what you saw or heard.

- [x] From the working InfeKt fork, flash PRISM-FM1 with the classic-transfer installer.
- [x] Confirm the PRISM-FM1 splash and PLAY page appear.
- [x] Play a panel key and let it go. Observe the CPU meter.
- [x] Confirm K1–K4 show names and values on PLAY and update when turned.
- [x] Turn MASTER down to silence and back up while playing.
- [x] Confirm note-on and note-off over USB and TRS MIDI.
- [x] Press GLO to open Bluetooth MIDI pairing.
- [x] Return with HOME, change LEVEL, press SAVE and power cycle. Confirm the saved value returns.
- [ ] Optional on Puya flash, after the first install succeeds and you have a backup. Reinstall with **Also install m-bootloader** selected and check that holding PLAY at power-on opens its recovery menu.
- [ ] On a unit intended for stock restore, use the M-VAVE .fwsc and confirm stock boots. This also restores the M-VAVE bootloader.
