<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Hardware test

## M0

The owner confirmed the classic PRISM-FM1 install, the panel and persistence checks, Bluetooth pairing page access, and USB and TRS MIDI input. The CPU meter showed 1–2%. Their FM-1 reports `B36014` (UC25HQ80) and already runs m-bootloader. The website’s optional bootloader write is limited to Puya flash. The owner subsequently confirmed stock restore and the remaining M0 checks, with the Puya-only installation as the exception.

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
- [x] On a unit intended for stock restore, use the M-VAVE .fwsc and confirm stock boots. This also restores the M-VAVE bootloader.

## M1

Passed on the owner's `B36014` FM-1. The CPU meter showed 11–44% from one to eight notes. The diagnostic reported core 2 active, zero core failures and zero xruns. See [device measurements](BUDGET.md#m1-device-render-measurements).

Flash [the M1 package](../firmware/build/prism-fm1.fwsc) with m-bootloader unchecked. Keep the current bootloader by skipping stock restore. Start with MASTER low when raising resonance or drive. Report the CPU meter and any XRUN warnings.

- [x] Flash M1 and confirm the PRISM-FM1 splash and PLAY page. Confirm saved M0 LEVEL or OCTAVE values carry forward if present.
- [x] Play a four-note chord from the keys. Release notes individually and confirm the other notes keep sounding.
- [x] Try a five-note chord at the default four-voice limit. Confirm the oldest held note gives way and releasing the stolen note leaves the others playing.
- [x] Press SEL through OSC 1, OSC 2, OSC 3 and OSC WIDTH. Confirm four knob columns, SELECT navigation, ALGORITHM model selection and OCT+ fine adjustment.
- [x] Try all five oscillator shapes on OSC 1. Raise OSC 2 and OSC 3 LEVEL, tune them apart, and turn their pulse widths on OSC WIDTH.
- [x] Press ENV and try slow attack, low sustain and long release. Press SEQ and try the four filter modes, cutoff, resonance and drive on held notes.
- [x] With all three oscillators up and resonance at 75%, hold chords of one and four notes. If XRUN stays clear, try eight by setting VOICES to 8 on OSC WIDTH. Report CPU percentage for each and copy **Report a problem** from the installer after the run.
- [x] Check note-on and note-off from USB and TRS MIDI, and confirm GLO opens the Bluetooth MIDI page.
- [x] Save changed oscillator and envelope settings, power-cycle, and confirm the settings return.
