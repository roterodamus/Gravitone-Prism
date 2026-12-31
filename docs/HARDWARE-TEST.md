<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Hardware test


## Gravitone Prism 1.0.0 release checks

The owner reported both round trips on the previous build. The second firmware was from The Firmware Hub and its name was not recorded.

- [x] Gravitone → official V15 → Gravitone, normal operation reported.
- [x] Gravitone → another Hub firmware → Gravitone, normal operation reported.
- [x] After the owner installed the offline package, a read-only USB MIDI companion query returned Gravitone Prism, FM-1_77476, version 1.0.0.
- [ ] Confirm patch persistence and repeat both round trips on that package.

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

Passed on the owner's `B36014` FM-1. The CPU meter showed 11–44% from one to eight notes. The diagnostic reported core 2 active, zero core failures and zero xruns. See [device measurements](benchmarks/history.md#m1-device-render-measurements).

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

## M2

The owner confirmed all M2 checks. With eight requested voices, triple Supersaw gave 2 effective voices at 40%, triple Formant gave 3 at 66%, and triple String gave 1 at 26%. The diagnostic showed core 2 available, zero core failures and zero xruns.

Use [the M2 offline installer](../build/prism-fm1-m2-offline.zip) with m-bootloader unchecked. Start with MASTER low when enabling new model mixes.

- [x] Flash M2 and confirm saved M1 settings and waveform choices carry forward.
- [x] On OSC 1, sweep through the twenty model choices while holding a note. Try P1–P3 on the SHP page and change key tracking and reset on the KEY page.
- [x] Try STRING on bass and high notes, and FORMANT, SUPERSAW and the three EVO models on sustained notes.
- [x] Play SUB by itself at −1 and −2 octaves, try both shapes, and sweep NOISE COLOR from brown through white to blue.
- [x] Enable RING with OSC 1 and OSC 2 at different pitches. Change PAIR and sweep MIX from dry to wet.
- [x] On VOICE, try unison 3 with stereo headphones, and confirm last, low, high and legato mono priorities with overlapping notes.
- [x] Try all four GLIDE types. Compare ALWAYS and LEGATO with both separated and overlapping notes. Turn up DRIFT and per-oscillator depth on a held note.
- [x] Compare CPU with eight requested voices on the M1-style patch and then three active SUPERSAW, FORMANT or STRING oscillators. Check EFFECTIVE VOICES, XRUN and the installer’s **Report a problem**.
- [x] Save a new oscillator model, sub level and voice setup, power-cycle, and confirm the values return.

## M2.1

The owner confirmed all six checks on the B36014 FM-1. With eight voices requested, triple Supersaw held 4 effective voices at 61% CPU, triple Formant held 5 at 76%, and triple String held 4 at 45%. The diagnostic recorded no crash, core failures or xruns. See [device render measurements](benchmarks/history.md#m21-device-render-measurements).

Use [the M2.1 offline installer](../build/prism-fm1-m2.1-offline.zip) with m-bootloader unchecked. Set VOICES to 8 for the three audio checks.

- [x] Flash M2.1 and confirm it boots with your saved settings.
- [x] From OSC 1, turn SELECT through FILTER 1 and back. Check that the top counter tracks the full list, the counter beneath each page name tracks its section, and the list wraps.
- [x] Press SEL repeatedly to confirm the oscillator bookmarks still work. Open GLO and confirm the global counter is absent and GLO is skipped when turning SELECT through parameter pages.
- [x] Hold notes with three Supersaw oscillators active. Report EFFECTIVE VOICES and CPU.
- [x] Repeat with three Formant oscillators active.
- [x] Repeat with three String oscillators active and send **Report a problem** from the installer after the run.

## M3

USB smoke test completed on the connected B36014 unit. The device reported six uncoupled voices and two coupled voices with zero xruns and zero core failures. The owner confirmed the panel, sound, and power-cycle checks. [Device timings](benchmarks/history.md#m3-usb-hardware-smoke-test)

Use [the M3 offline installer](../build/prism-fm1-m3-offline.zip) with **Also install m-bootloader** unchecked. Start with MASTER low when trying new routes and distortion. Send **Report a problem** from the installer after the CPU checks.

- [x] Flash M3, check that saved M2.1 settings return, and play a familiar patch in SINGLE with distortion and F3 off.
- [x] Press SEQ through F1, F2, ROUTING, DISTORTION and F3. Check that SELECT reaches their setup and FM pages, with section and global page counters.
- [x] Hold a note and try the seven filter models on F1. Change cutoff and resonance, morph the FORMANT shape, and compare POS and NEG on COMB.
- [x] Compare SERIAL4, SERIAL6, PARALLEL and SPLIT. In headphones, try STEREO with low F1 cutoff and high F2 cutoff. Turn LINK and confirm F2 changes.
- [x] On FM TO OSC1, raise the OSC2 send with OSC2 LEVEL at zero. Compare FM and XMOD, try negative amounts and add a filter FM source.
- [x] Set HARD distortion, raise INTENSITY and compare dry and wet using MIX. Enable F3, lower its cutoff and confirm it filters the distorted sound.
- [x] Give F3 a positive ENV AMT and set a slow ENV5 attack. Try EVERY NOTE, FIRST NOTE and LEGATO ONLY using isolated and overlapping notes, then try LAST and HIGH key priority.
- [x] With VOICES at 8, compare an uncoupled three-oscillator patch against FM/XMOD plus F2, F3 and distortion. Record effective voices, peak audio block time and xruns over USB.
- [x] Save a changed route and matrix amount, power-cycle, and confirm both values return.

## M4

The owner confirmed the remaining physical-key and persistence checks. USB MIDI and audio tests verified the M4 build, all 440 live parameters, envelopes, LFOs, matrix curves and VIA, macro assignments, and MIDI aftertouch. The sessions completed with zero xruns or core failures. Live settings were restored and the saved settings file matched its pre-test contents. [Device measurements](benchmarks/history.md#m4-usb-hardware-smoke-test)

Use [the M4 offline installer](../build/prism-fm1-m4-offline.zip) with **Also install m-bootloader** unchecked.

- [x] Confirm the saved M3 patch carried forward and play both sensed and top-row panel keys. M4 boot was verified over USB.
- [x] Try AMP and FILTER ENV delay, hold, slope and AD loop, and route ENV3 and ENV4 to cutoff.
- [x] Give F3 a positive envelope amount and confirm ENV5 still responds to its gate settings.
- [x] Route LFO1 to cutoff on MOD 1, raise its depth, then try every waveform, note reset and MIDI-clock divisions.
- [x] Compare a VOICE-scope LFO patch and modulation bypass with eight voices requested. Record effective voices and peak block time over USB.
- [x] Compare LINEAR, EXP and STEP. A second source in VIA passed over USB audio.
- [x] Assign MACRO1 to cutoff and oscillator tuning. Verify that one macro changes both over USB audio.
- [x] Hold REC, turn the cutoff knob, then send a MIDI CC. Press SAVE, power cycle and confirm the mapping still works.
- [x] Use PRESSURE as a source with the analog panel keys. MIDI aftertouch passed over USB audio.

## M5

The owner confirmed the remaining M5 checks, including physical SAVE and power-cycle persistence.

USB tests verified the saved M4 patch, FX navigation, effects audio and Spectral switching. The dry polyphony trial logged one xrun as the timing guard reduced the cap to six. With all effects enabled, the cap settled at four with zero additional xruns. Core 2 reported zero failures. All 470 live parameters and the starting page were restored. The saved settings file matched its pre-test contents. [M5 device measurements](benchmarks/history.md#m5-usb-hardware-test)

Use [the M5 offline installer](../build/prism-fm1-m5-offline.zip) with **Also install m-bootloader** unchecked. Start with MASTER low.

- [x] Confirm M5 boots and the saved M4 patch plays with all effects bypassed.
- [x] Verify FX bookmarks and setup pages using the device screen reader. Verify SELECT counters in the host simulator.
- [x] Verify stereo chorus and compare 4-, 6- and 8-stage phaser over USB audio.
- [x] Use a short note with delay SPREAD at 100%. Confirm left/right repeats and try free time, internal tempo and MIDI clock.
- [x] Listen to the reverb tail after release. Compare small and large SIZE, DAMP and PRE DELAY.
- [x] Toggle the compressor on a loud patch. Try THRESHOLD, attack, release and makeup. Confirm MASTER still mutes the full effect tail.
- [x] Select EVO TABLE and switch TABLE from MORPH to SPECTRAL on the oscillator's KEY page. Compare sustained notes and check for clicks when switching.
- [x] With eight voices requested, compare all effects bypassed against all effects active. The owner accepted the result. The initial dry ramp logged one xrun at seven active voices on both M5 and M5.3.
- [x] Save an effect setting and a Spectral-table variant. Power cycle the FM-1 and confirm both return.

## M5.1 Macro menu

M5.2 and M5.3 superseded the M5.1 gestures. See the checks below for the current behavior.

## M5.2 Macro controls

- [x] Verify the four macro knobs are on global page 1 and SELECT reaches PLAY in one step. The simulator also confirmed startup on page 1.
- [x] Hold HOME to open Macro 1 assignments. Turn SELECT to another assignment, then tap HOME to jump to Macro 2. Repeat through Macro 4 and verify the wrap.
- [x] Press SEQ to leave the assignment menu. Tap HOME to return to the four macro knobs.

## M5.3 HOME hold

- [x] Hold HOME to enter Macro assignments. Tap HOME to jump to the next macro, then hold HOME to return to global page 1. Release HOME and confirm the four macro knobs stay visible.

## M6

The owner confirmed the remaining M6 checks.

The B36014 unit reported M6, five companion files, and 32,736 bytes per bank. USB testing verified both directions of parameter updates through the companion protocol, a learned CC, bank transfers, resume, and CRC rejection. The offline Chromium tests verified editing and interchange. The saved settings and all four banks matched their original bytes after testing. A panel-test error interrupted restoration of the original live edit buffer. The saved B001 patch was reloaded and FILTER 1 restored. Unsaved values could not all be recovered.

Use [the M6 offline installer](../build/prism-fm1-m6-offline.zip) with **Also install m-bootloader** unchecked. Back up device banks before testing a restore. Use spare slots and stop playing before writing banks.

- [x] Verify M6 starts with saved settings and that an existing MIDI learn mapping works over USB.
- [x] Turn PRESETS through occupied and empty slots, then hold OCT+ and turn PRESETS to switch banks. Confirm empty slots play INIT.
- [x] Hold SAVE, name a patch and choose a spare slot in a different bank. Tap SAVE, power cycle and verify the name, slot and sound. The dialog was verified on the FM-1. The full SAVE and reboot sequence passed in the host simulator.
- [x] Open the extracted Patch Manager from disk in Chrome or Edge. Edit, name and store an offline slot, then copy it to a different slot.
- [x] Connect over USB and enable Live Edit. Change a parameter on the web and on the panel. Confirm updates in both directions. Both directions also passed over USB using the companion client.
- [x] Send a patch to a spare device slot, browse to it on the FM-1, and read it back. Check the name and settings match.
- [x] Back up banks A–D. Restore a test bank from its ZIP, then verify its first and last used slots.
- [x] Stop a transfer before it completes, reconnect, and read the bank. Confirm the previous bank is still present, then retry.
- [x] Export a patch as JSON and SysEx, re-import both, and check that the same edits return.

## M6.1 Gravitone name and preset menu

The owner confirmed the remaining M6.1 checks.

Use [the Gravitone installer](../build/gravitone-m6.1-offline.zip) with **Also install m-bootloader** unchecked.

- [x] Confirm the boot logo and Gravitone USB name after installing over M6. Verify the previous banks and MIDI learn mapping.
- [x] Turn PRESETS once and confirm the menu opens with the current sound. Turn again and confirm it browses INIT and occupied slots within the bank.
- [x] Tap OCT− and OCT+ with the menu open. Confirm the bank changes, including empty banks, without changing the octave.
- [x] Press SEQ to leave the menu. Confirm OCT− and OCT+ transpose normally again.

## M7 Chords, arpeggiator and global settings

USB follow-up confirmed M7 on the B36014 FM-1. All 511 live parameters and the original preset screen were restored. The saved settings and four banks matched their pre-test bytes. See [device measurements](benchmarks/history.md#m7-usb-hardware-follow-up).

Use [the M7 offline installer](../build/gravitone-m7-offline.zip) with **Also install m-bootloader** unchecked.

- [x] Flash M7 and confirm the Gravitone splash, saved patch, four banks and learned MIDI CC carry forward.
- [x] With GLO → ACCEL off, turn CUTOFF one detent each way. Confirm each detent changes it by one percentage point, including a quick turn of several detents.
- [x] Enable ACCEL. Compare slow and fast turns, then hold OCT+ while turning quickly. Press SAVE, switch patches and power-cycle. Confirm ACCEL stays on until you turn it off.
- [x] On GLO, try velocity curve, LED dim and tuning. On GLOBAL MIDI, try channel filtering, transpose and sustain on USB or TRS. USB audio verified MIDI filtering, transpose, sustain and tuning. The velocity and LED settings responded to panel controls over USB. The owner confirmed physical key response and LED dimming.
- [x] Under GLO, use SELECT to reach CPU and About, then BT MIDI. Pair a keyboard and verify notes. Check the GLO pages are skipped in the synth page sequence. USB verified navigation and wraparound. The owner confirmed Bluetooth keyboard pairing and note input.
- [x] Press PLAY and play white keys alone, then with an upper chord form. Try HELD and LATCHED, rightmost upper-key HOLD, and glide. Compare held, selected, root and tonic LED levels.
- [x] Compare OFF, ROOTS and FULL with a different tonic and scale. Open SEL and PRESETS while playing, then use PLAY to return to Chord and PLAY again to exit.
- [x] Enable ARP. Try direction, octaves, step rest/accent/tie, swing, latch, hold and key track. Check the pattern LEDs and that releases stop notes.
- [x] Drive ARP with external MIDI clock, start and stop. Check optional MIDI OUT, observe CPU and xruns under an eight-voice patch, and capture the USB diagnostic after the run. At 120 BPM, the arp returned 13 matching note-on/off pairs. The sine patch reached eight voices at 58% CPU with zero xruns.

## M7.1 Side layout and chord combinations

Use [the M7.1 offline installer](../build/gravitone-m7.1-offline.zip) with **Also install m-bootloader** unchecked.

- [x] Press PLAY and turn ALGORITHM through Top Latched, Top Held, Side Latched and Side Held. Change LAYOUT under Chord Setup, press SAVE and confirm it survives a restart and preset change.
- [x] In Top Latched, hold M6 and M9 together and play a root. Verify both additions are audible and remain selected when the buttons are released. Add m7 during the gesture and verify the two major buttons win.
- [x] In Side Held, hold the leftmost black key with the first four white keys, then play a root. Verify the major chord with added 2, 4, flat 7 and 9 with quantize off. Set VOICES high enough for all seven notes on a light patch.
- [x] In Side, play a black root beyond the three quality keys. Verify it plays its printed pitch with quantize off and snaps to the scale in ROOTS. Switch between Held and Latched and verify the chord and LEDs follow or retain the combined selection.

## M8 Performance and dual-core profiling

Use [the M8 offline installer](../build/gravitone-m8-offline.zip) with **Also install m-bootloader** unchecked.

USB verified M8 on the B36014 unit. The tests restored all 512 live parameters and the original MACROS page. Saved settings and banks A–D matched their pre-test bytes. See [device measurements](benchmarks/history.md#m8-usb-hardware-follow-up).

- [ ] Confirm the splash and Bluetooth keyboard pairing on M8. USB verified the installed build, bank contents, the carried-forward learned CC and all 498 patch parameters recalled from A001 SATCH.
- [x] Request eight voices on a single sine. The FM-1 held eight voices at 19% CPU with zero xruns. Both render lanes were active.
- [x] Repeat with triple Supersaw, Formant and String. The unit settled at 2, 4 and 4 effective voices respectively, with zero xruns. Supersaw repeated at 2.
- [ ] Run two FM sends and stereo F1/F2 with F3, distortion and reverb. USB confirmed the signal path settings, both cores and zero xruns. M8 truncates the output-stage timing field. The M8.1 follow-up below captured both output and total timing.
- [x] Sweep MASTER, LEVEL, PAN and cutoff on a held note. USB audio verified stereo pan, filter response and mute. The sine sweep produced no abrupt jumps above the test bound.
- [x] Overlap releases with new notes and play arp chords. USB audio verified decaying tails, short note response, arp gates and silence after release.
- [x] Switch between heavy and light patch settings and repeat a chord. The sine fixture returned to eight voices at 19% CPU with zero core failures and xruns.

## M8.1 polyphony and performance settings

Install [M8.1 offline](../build/gravitone-m8.1-offline.zip) with **Also install m-bootloader** unchecked on the B36014 device. Open GLO and turn SELECT four steps to Performance. Change the patch request on VOICE LIMIT and the instrument ceiling on Performance.

- [x] The owner confirmed the color Gravitone boot splash on the FM-1.
- [ ] Recall an existing Bank D patch and verify its stored voice request. USB recall verified all 498 parameters on D010 Vowel Drift, including its request for eight voices. Confirm the Performance controls from the connected website.
- [x] Sustain 16 distinct MIDI notes on a single sine. USB verified all 16 fundamentals at both rates. Two Full-rate runs read 37% CPU with zero added xruns and both render lanes active.
- [ ] With 16 requested, repeat triple Supersaw, Formant and String in Full, Economy and half-rate Economy. USB measured limits of 3/4/6 for Supersaw, 4/4/6 for Formant and 4/4/8 for String. Full-rate Formant added an xrun in each of two runs. Confirm a repeatable zero-xrun setting and listen for aliasing, octave jumps or clicks.
- [x] USB verified coupled saws dry and with distortion, F3 and reverb. Captured M81 OUTPUT and TOTAL under load. Tempo-synced delay and arp timing matched at both engine rates.
- [ ] While sustaining a chord, introduce new notes after a heavy attack. USB verified the held Formant cap recovered from four to five at half rate. Supersaw stayed at three in its shorter recovery test. A captured sine switch had no larger adjacent sample change than the steady tone. Listen to rate and oscillator-quality changes on complex patches.
- [ ] Unsafe added one xrun on triple Supersaw and offered no gain over its Safe Full cap. USB restored Safe. Check SAVE and power cycle retain ceiling, quality and rate and always restart the guard in Safe.

## M8.2 parameter display

Install [M8.2 offline](../build/gravitone-m8.2-offline.zip) with **Also install m-bootloader** unchecked.

- [ ] Boot and check all four colors, LCDDot legibility and battery cells. Verify low-battery outline blink when the device reaches zero cells.
- [ ] Turn SELECT across groups and use section bookmarks. Confirm title, current patch, global counter and within-group counter follow the displayed page.
- [ ] Turn one continuous knob, one named-choice knob and one numeric knob with units. Verify only the relevant value and indicator change and the screen reader still names the actual value.
- [ ] Open Performance, Chord Setup, Presets, SAVE and Bluetooth MIDI, then return to parameter pages. Verify each transition fills the display and leaves no stale graphics.

## M8.3 DSP efficiency

Install [M8.3 offline](../build/gravitone-m8.3-offline.zip) with **Also install m-bootloader** unchecked.

- [ ] On centered three-copy sine unison, compare a two-note chord with spread off and on. Check resonance, release and rapid retriggering for clicks.
- [ ] Sustain 16 sine notes at 44.1 kHz and check CPU and xruns on the final build. The A/B comparison held all 16 pitches and measured a drop from 38.15% to 35.04% of the block.
- [ ] Sweep cutoff on a resonant patch with key tracking and filter envelope. Try mono glide at both rates and listen for stepping or pitch errors.
- [ ] Recall a patch with Hard distortion and reverb. Check its tone, reverb tail and transition to a dry patch.

## M8.4 guard default and ladder shortcut

Install [M8.4 offline](../build/gravitone-m8.4-offline.zip) with **Also install m-bootloader** unchecked.

- [ ] Verify the final build boots in Unsafe after upgrading. Select Safe, recall a patch, then power-cycle. Confirm recall preserves Safe for the session and the next boot selects Unsafe.
- [ ] Play a low-cutoff patch with resonance high. Sweep cutoff and drive at both engine rates and listen for steps or changes in the filter ring.
- [ ] On a heavy patch in Unsafe, add notes until the guard reduces polyphony. Release the chord and check that the engine responds normally to the next notes. Record any xruns.

## M8.5 FM and XMOD

Install [M8.5 offline](../build/gravitone-m8.5-offline.zip) with **Also install m-bootloader** unchecked. The fixture settings and measured capacities are in [BUDGET.md](benchmarks/history.md#m85-fm-render-profiling-and-capacity).

- [ ] Install the app-only image and check the Gravitone splash, boot into Unsafe, and bank recall.
- [x] USB confirmed eight sustained notes with zero new xruns on both six-cell variants.
- [x] USB confirmed eight notes on the dual-filter patch and a two-note bipolar sweep of both cutoff-FM amounts without new xruns.
- [ ] Listen for stable pitch, stereo spread and clean release in the seven-copy unison patch. USB confirmed one note with seven active copies and zero new xruns.
- [x] USB diagnostics captured uncoupled, oscillator-FM, XMOD and filter-FM counters on both lanes.

## M8.6 RAM voice rendering

Install [M8.6 offline](../build/gravitone-m8.6-offline.zip) with **Also install m-bootloader** unchecked. USB verified the following capacities in Unsafe at 44.1 kHz. See the [fixture settings](benchmarks/history.md#m85-fm-render-profiling-and-capacity).

- [ ] Check the splash and recall a saved patch after installing.
- [x] Both six-cell patches and the dual-filter FM patch sustained 16 notes with zero xruns on USB.
- [x] Two notes with seven-copy PM unison sustained 14 copies with zero xruns on USB.
- [ ] Listen to deep cross-PM feedback and seven-copy unison for the fixed-point tone and beating.

## M8.7 voice ceilings and integer XMOD

Install [M8.7 offline](../build/gravitone-m8.7-offline.zip) with **Also install m-bootloader** unchecked. Set the patch voice request and Global → Performance ceiling to 32 for the capacity checks.

- [ ] Check splash and recall a stored patch after installing.
- [x] USB confirmed 28 dense PM notes, 22 mixed notes and four full seven-copy unison notes in Unsafe at 44.1 kHz with zero new xruns.
- [x] USB confirmed 32 uncoupled notes and clean replacement tests at 26 PM notes, 18 mixed notes and four unison groups.
- [x] Collected kernel and general renderer counts from all 19 stored test patches.
- [ ] Listen to strong mixed XMOD and note replacements for the fixed-point tone and attack.

## M8.8 RAM voice blocks and stereo output

Install [M8.8 offline](../build/gravitone-m8.8-offline.zip) with **Also install m-bootloader** unchecked.

- [ ] Confirm the splash and recall a saved patch after installation.
- [x] USB benchmarked all 19 stored slots at 8 and 16 requested notes on M8.7, then verified the clean release loads in the budget table.
- [x] The release sustained 22 dense PM notes with dynamic Moog F3, distortion and reverb in Unsafe with zero new xruns.
- [ ] Listen to a filter-envelope sweep, a stereo Fold patch and the F3/distortion fixture on the physical outputs.

## M8.9 mixed render and Safe budget A/B

The [M8.9 offline installer](../build/gravitone-m8.9-offline.zip) contains the normal build. Leave **Also install m-bootloader** unchecked. The [diagnostic app package](../build/gravitone-m89/gravitone.fwsc) is separate. In that build, use Global **LED DIM** values 64 for baseline, 65 for voice specialization, 66 for the extra F3 split, 68 for lane balancing, 72 for Safe sparse-PM credit, or 79 for all four. For the new voice paths, add 16 to use a two-point credit. The existing sparse-PM credit stays at 25%. Set the patch request and global ceiling to 32. Measure with the original patch sound and FX settings.

- [x] Installed and booted the app-only diagnostic package over USB. Verified all 516 live values and the settings and bank files against the pre-flash snapshots.
- [x] Captured all 19 stored patches at 8 and 16 requested keys in both modes on M8.8. Verified the clean boundaries, unison copies, gated arp, and restoration of live settings and stored banks.
- [x] Repeated all 19 patches in both modes on M8.9 Diagnostic. All 36 previously verified clean stored-patch boundaries reproduced with the combined flags.
- [x] Compared A001–C001 at 64 and 72 in Safe. Each held three notes with the credit enabled through the repeated-chord test, with zero new xruns.
- [x] Compared D010, D012, D013 and D014 at 64 and 65. D014 held four steady Unsafe notes and fell back to two after a live model edit. D010 and D012 held four through their edits.
- [x] Compared D015 and D016 at 64 and 66 with their stored effects. F3 splitting reduced output ticks and both patches held two notes.
- [x] Measured the M8.8 dense PM, mixed XMOD and seven-copy unison baseline in both guard modes at both rates. Full-rate Unsafe mixed XMOD recorded one xrun during replacement at 22 notes.
- [x] Repeated the diagnostic stress fixtures at both rates. At full rate, dense PM and mixed XMOD each recorded an xrun during note replacement near the held boundary.
- [ ] Verify the physical splash, listen to the transitions on the analog outputs, and verify physical single-core fallback.

## M8.9.1 selected performance changes

Install [M8.9.1 offline](../build/gravitone-m8.9.1-offline.zip) with **Also install m-bootloader** unchecked.

- [ ] Verify splash, boot, and stored patch recall.
- [ ] Confirm A001–C001 each hold three Safe notes with USB audio active at 44.1 kHz.
- [ ] Confirm D014 holds four steady Unsafe notes with zero new xruns at 44.1 kHz, and listen through a live oscillator-model edit.
- [ ] Confirm existing guard behavior at half rate and in the physical single-core fallback.

## M8.9.2 FX chain

The [M8.9.2 offline installer](../build/gravitone-m8.9.2-offline.zip) packages the verified app image.

- [x] Installed M8.9.2 to the app slot and checked that saved settings and all four banks match the pre-test backup.
- [x] Measured dry, each effect alone, and the full output chain at 44.1 kHz.
- [x] A/B tested the block effects, RAM phaser, and F3 channel split with USB audio active.
- [x] Confirmed 22 dense PM notes with F3, hard distortion and reverb in Unsafe with zero new xruns.
- [x] Confirmed D011 at eight notes and D015 and D016 at two notes each in Unsafe with zero new xruns at those loads.
- [ ] Compare the reference WAV with the four diagnostic audition WAVs if evaluating the tone-changing experiments.

## M8.9.3 FX plumbing and dense PM replacement

The [M8.9.3 offline installer](../build/gravitone-m8.9.3-offline.zip) packages the app update. Leave **Also install m-bootloader** unchecked. The separate [FX2 diagnostic](../build/gravitone-fx2/gravitone.fwsc) uses Global **LED DIM** values 60 for the float benchmark, 64–69 for output plumbing and fusion, 72–75 for replacement, and 80–83 for Lite FX, the merged compressor, and the unison comparison. See BUDGET.md for the individual controls.

- [x] Measure identity plumbing, the fused phaser, and dependent versus independent float chains on the FM-1.
- [x] Capture the 22-note replacement traces and confirm the first late baseline block was still in the PM kernel.
- [x] Sweep D006–D016 in Economy and both Half-rate quality modes, and confirm the settings and bank files are restored.
- [x] A/B Lite FX, the merged compressor, and existing centered unison filter sharing at matched loads.
- [x] Boot the M8.9.3 app-only update and verify saved settings and all four banks against the original backup.
- [x] Hold 22 dense PM notes through all twelve replacement runs in Unsafe with F3, hard distortion and reverb. Confirm zero xruns and worker failures.
- [x] Verify the shipped phaser at 1, 8 and 16 notes in Unsafe with USB audio active.
- [x] Verify D011 at eight notes and D015 and D016 at two each with zero xruns.
- [ ] Listen to D010/D014 Formant and D015 Supersaw in Full, Economy and Half rate. Compare Lite FX with the reference only if evaluating the reduced reverb/phaser sound.

## M8.9.4 performance options

Install the [M8.9.4 offline package](../build/gravitone-m8.9.4-offline.zip) with **Also install m-bootloader** unchecked. In GLO, turn SELECT one step past **Performance** to reach **Perf Options**.

- [ ] Verify app boot, patch recall, and the four default Perf Options after reboot.
- [ ] Compare D012 at four and five requested notes, and D010 and D015 at their previous clean loads. Record total ticks, sounding notes and xruns.
- [ ] Compare Full, Block LFO, Lite, Lite+Merge and Comp Merge on D015 or D016 at two notes. Record ticks and listen for changes in modulation and tails.
- [ ] Compare Reference and Fast clip on the dense PM + F3 + distortion + reverb fixture at 22 notes, including an eight-note replacement burst.
- [ ] Compare Inline and Pipeline at a matched load with the whole output chain active. Check MASTER, turn Pipeline off during playback, and verify automatic inline operation at half rate.
- [ ] Exercise Standard, Integer, Unrolled and Both on D012 or a patch using the PM fallback renderer. Compare ticks and listen to strong feedback.

## M8.9.5 selectable reverb

The [M8.9.5 offline installer](../build/gravitone-m8.9.5-offline.zip) packages the verified app image. In FX → Reverb, turn ALGORITHM to select the model. SELECT reaches Decay and the texture controls.

- [x] Installed M8.9.5 to the app slot and verified the four banks, saved settings and original live values.
- [x] Confirmed that the original stored patches omit the new IDs and that Classic matches the previous PCM on four fixtures.
- [x] Measured dry and all four models at one note in Unsafe with USB audio active and zero xruns.
- [x] Measured held dense PM boundaries and verified staggered replacement two notes below each boundary with zero xruns.
- [ ] Listen on the FM-1 analog outputs while switching models, adjusting the Reverb Tone controls and recalling a saved Hall patch.

## M8.9.6 Tiny5 parameter panel

The [M8.9.6 offline installer](../build/gravitone-m8.9.6-offline.zip) packages the app update.

- [ ] Verify the color splash and the four colored columns on the physical LCD.
- [ ] Turn several knobs on percentage and enum pages. Check that the value and bar or option refresh cleanly.
- [ ] Turn SELECT and recall a long patch name. Check that the title, both page counters and patch name stay legible.
- [ ] Check the CPU highlight, battery indicator and screen-reader announcements on the device.

## M8.9.7 preset browser

The [M8.9.7 offline installer](../build/gravitone-m8.9.7-offline.zip) packages the app update.

- [ ] Turn PRESETS. Check that the selected patch is highlighted on the center row and loads while browsing.
- [ ] Scroll from 127 to 000 and back. Check the dashed wrap marker and scrollbar.
- [ ] Switch banks with OCT− and OCT+. Check that the color changes and the slot number stays the same.
- [ ] Select an empty slot. Check that it displays just its number, plays INIT, and opens SAVE at that slot.
- [ ] Listen to the screen reader while browsing and check the CPU and battery display.

## M8.9.8 Save Patch

The [M8.9.8 offline installer](../build/gravitone-m8.9.8-offline.zip) packages the app update.

- [ ] Hold SAVE and check the selected name, bank color, slot and screen-reader announcement.
- [ ] Edit the name with K1, move the cursor with K2 and insert or delete with K3. Check that long names scroll with the cursor.
- [ ] Turn PRESETS across 127/000 and switch banks with OCT−/OCT+. Check that bank changes keep the slot number.
- [ ] Save into an empty slot and recall it. Check the name and sound.
- [ ] Target the same slot again. Press SAVE and check the overwrite prompt. Press HOME to return to the editor, then HOME to exit. Verify the patch is unchanged.
- [ ] Confirm an overwrite in a test slot by pressing SAVE twice. Power-cycle and recall the updated patch.

## M8.9.9 list-style Settings

The [M8.9.9 offline installer](../build/gravitone-m8.9.9-offline.zip) packages the app update.

- [ ] Press GLO and use SELECT to visit all four tabs. Check the titles, row alignment and footer on the LCD.
- [ ] Use K1 to highlight rows and K2 to edit MIDI and Performance values, including the rows below FX Mode.
- [ ] Press SAVE from Settings and power-cycle. Check that the setting persists and the previously loaded patch slot is intact.
- [ ] Highlight Bluetooth MIDI, turn K2 clockwise, select a keyboard with K1 and press SAVE. Check notification and incoming notes.
- [ ] Press HOME from Bluetooth Connect. Check that MIDI reopens at Bluetooth MIDI and the next HOME leaves Settings.

## M8.9.10 modulation preparation

The [M8.9.10 offline installer](../build/gravitone-m8.9.10-offline.zip) packages the app update.

- [x] Installed the app-only update and verified the original live values, slot, saved settings and all four banks.
- [x] Compared matched loads in Safe and Unsafe and verified zero xruns at the reported clean loads.
- [ ] Play Bank C keys and pads at different velocities. Turn their macros and check that modulated destinations respond while notes are held.
- [ ] Change a modulation depth or destination while playing, then recall another patch and verify its original response.

## M8.9.11 Full-quality render kernels

The [M8.9.11 offline installer](../build/gravitone-m8.9.11-offline.zip) packages the app update.

- [ ] At 44.1 kHz Full, compare clean sustained and replacement note counts in Safe and Unsafe on C034, C087 and C090.
- [ ] Repeat with C112, C119 and C124. Include live cutoff and oscillator-model edits and check xruns during the transitions.
- [ ] Check the existing stereo Supersaw on D015 and mixed XMOD on C103 for regressions.

## M8.9.12 Safe dry voice budget

The [M8.9.12 offline installer](../build/gravitone-m8.9.12-offline.zip) packages the app update.

- [x] At 44.1 kHz Full in Safe, set both the global ceiling and the patch voice limit to 24 or higher. Hold and retrigger chords on D001–D005 at their new limits in the budget table. Check sounding notes and xruns.
- [x] Replace held notes in a burst on a dry patch, then enable reverb or glide while holding notes. Check that the ordinary Safe cap returns without a dropout.
- [x] Verify the existing limits on D009 and D015 in Safe and the existing behavior in Unsafe.

## M8.9.13 Plate and Hall processing

The [M8.9.13 offline installer](../build/gravitone-m8.9.13-offline.zip) packages the app update.

- [x] Installed M8.9.13 by app-only update and checked the four banks and settings against the pre-flash readback.
- [x] Measured isolated Plate and Hall, dry, Classic and Room with USB audio active.
- [x] Verified the clean held dense PM boundaries, paced replacements at the explicit caps, and live reverb edits with 16 sounding notes.
- [ ] Audition Plate and Hall on the analog outputs.

## M8.9.14 second-core voice handoff

The [M8.9.14 offline installer](../build/gravitone-m8.9.14-offline.zip) packages the app update.

- [x] Verify the app-only install, saved slot, live parameters, settings and all four banks.
- [x] Confirm held and replacement notes on dry, dense PM, String and Comb fixtures and check xruns and worker failures.
- [x] Confirm the Safe dry limit and the Unsafe dense PM boundary.

## M8.9.15 velocity-sensitive amp envelopes

The [M8.9.15 offline installer](../build/gravitone-m8.9.15-offline.zip) packages the app update.

- [x] App-only update on B36014. Verified the selected slot, live parameters, settings and all four banks after testing.
- [x] At 44.1 kHz Full in Unsafe, held and replaced eight C001 notes, six C017 notes, four C071 notes and two notes each on C113 and C115 with zero new xruns.
- [x] In Safe, held and replaced three C071 notes with zero new xruns.
- [x] Verified dry playback and replacements at 32 notes in Unsafe and 20 in Safe, and dense PM at 28 in Unsafe, with zero new xruns.

## M8.9.16 dual-core voice balance

The [M8.9.16 offline installer](../build/gravitone-m8.9.16-offline.zip) packages the app update.

- [x] Installed the app-only build on B36014 and verified the restored slot, live parameters, settings and four banks.
- [x] Held 30 dense PM notes with a 14/16 split in Unsafe, replaced eight notes in each of three runs, and edited PM depth and fine tune with 30 sounding. Zero xruns and zero second-core failures.
- [x] Held and replaced 22 dense PM notes with F3, distortion and reverb, 32 dry notes in Unsafe and 20 dry notes in Safe.
- [x] Measured the simultaneous attack limit. Both 30-Note-On bursts logged one xrun and settled at 29.

## M8.9.17 oscillator-specific XMOD

The [M8.9.17 offline installer](../build/gravitone-m8.9.17-offline.zip) packages the app update.

- [x] Installed the app-only package on B36014 and verified the restored slot, live parameters, settings and four banks.
- [x] Held and replaced eight notes in Full-rate Unsafe on the Triangle, Pulse, combined Triangle and Pulse, FM 2OP, Phase Distortion and both Fold fixtures.
- [x] Verified the Safe Triangle and Pulse caps and live cutoff and oscillator changes with four held notes in Unsafe.
- [x] Verified D016 with its stored effects in Safe, Full-rate Unsafe and half-rate Unsafe.
- [x] Held and replaced 30 dense PM notes in Full-rate Unsafe.

## M8.9.18 same-block voice and reverb overlap

The [M8.9.18 offline installer](../build/gravitone-m8.9.18-offline.zip) packages the app update.

- [x] Installed the app-only build on B36014 and verified the restored slot, live parameters, settings and four banks.
- [x] In Full-rate Unsafe, held and replaced 26 dense PM notes on both Plate and Hall in three runs each with zero xruns.
- [x] Edited the reverb controls while 20 notes sounded on both models.
- [x] Verified the existing F3 and distortion route, the Safe renderer, and held notes and replacements at 30 notes on dry dense PM.

## M8.9.19 String and Comb voice loops

The [M8.9.19 offline installer](../build/gravitone-m8.9.19-offline.zip) packages the app update.

- [x] Installed the app-only build on B36014 and verified the restored slot, live parameters, settings and four banks.
- [x] Held and replaced 14 String notes, 16 Comb notes, and 12 String-through-Comb notes in Full-rate Unsafe.
- [x] Held and replaced eight D007 notes and six C075 notes in Unsafe. Verified their Safe caps and the three isolated Safe fixtures.
- [x] Checked live retuning and cutoff edits, the keyed Comb path and the String XMOD path.
- [x] Held and replaced 30 dry dense PM notes and 26 with either Plate or Hall in Full-rate Unsafe.

## M8.9.20 Safe calibration for complex patches

The [M8.9.20 offline installer](../build/gravitone-m8.9.20-offline.zip) packages the app update.

- [x] Flashed the app on B36014 and verified the restored C122 slot, 525 live values, saved settings and all four banks.
- [x] In Full-rate Safe, held and replaced 9 Full Supersaw, 10 Formant and 4 parallel PM notes.
- [x] In Full-rate Safe, held and replaced 16 dense PM notes with either Plate or Hall at zero resonance.
- [x] Ran fast bursts at pitch extremes. Plate backed off to 15 and the other fixtures held their calibrated counts.
- [x] With notes held, tested Safe fallback on a model switch, glide, F3 and cutoff edits. Checked the ordinary cap on the resonant reverb fixtures, C113, C115, D015 and D016.
- [x] In Full-rate Unsafe, held and replaced 30 dry dense PM notes and 26 with either Plate or Hall.
- [x] Verified zero xruns and zero second-core failures across all 45 runs.

## M8.9.21 Full Supersaw and memory

The [M8.9.21 offline installer](../build/gravitone-m8.9.21-offline.zip) packages the app update.

- [x] Compared D016 held and replacement loads in both guards and tested live FM depth and pitch edits in Unsafe.
- [x] Compared 32-, 64-, and 128-frame overlap with F3, Hard distortion and Classic, Plate and Hall.
- [x] Compared Full Supersaw and Formant through held notes, replacements and high-pitch bursts.
- [x] Compared Plate and Hall at matched counts and edited reverb controls while 16 notes sounded in Safe.
- [x] Installed M8.9.21 and repeated 12-note Supersaw replacements in Unsafe and nine-note bursts and a live oscillator-model edit in Safe.
- [x] Repeated 30 dry dense PM notes, 26 with Plate and 28 with Hall. Checked stored C017, C097, C113, D015 and D016.
- [x] Recorded zero xruns and zero second-core failures across 28 release runs. Verified the original slot, live values, settings and four banks.

### Plate and Hall ring diagnostic

- [x] Compared Safe 16-note playback and live reverb edits, Unsafe 26-note Plate and 28-note Hall replacements, and the higher requests that triggered backoff.
- [x] Repeated the Unsafe Plate test with the candidate on and off in one firmware image. Restored M8.9.21 and verified the original slot, live values, saved settings and all four banks.

## M8.9.22 Full stacks and Safe model switches

The [M8.9.22 offline installer](../build/gravitone-m8.9.22-offline.zip) packages the app update.

- [x] Compared D015 and D016 in both guards with the Diode, split phaser and ADAA candidates tested separately.
- [x] Compared C113, C115 and the 42-route fixture with and without shared modulation contributions.
- [x] Compared Full oscillator tiles in C034, C087 and a three-Supersaw stack, including note replacement.
- [x] Compared loaded Supersaw/Formant switches in both guards and selected the Safe continuation.
- [x] Flashed M8.9.22 and repeated five-note Safe and eight-note Unsafe C087 loads through replacements.
- [x] Checked C087 live edits, repeated the Safe model switches, and verified D016 and dry dense PM.
- [x] Verified the original slot, live values, settings and all four banks.

## Integer and adaptive DSP trials

- [x] Run the integer, floating-point, hardware-repeat and denormal cases on the B36014 FM-1.
- [x] Compare the distinct compiler outputs with USB audio active in Safe and Unsafe.
- [x] Repeat 32 sustained three-sine notes and replacements in the bandwidth build, then repeat dense PM at 30.
- [x] Compare quiet releases, new notes over release tails and slow global modulation in Unsafe.
- [x] Switch F3 Comb on and off during String+F1 Comb playback and measure the shared-ring ceiling.
- [x] Restore M8.9.22 and verify C088, live values, stored settings and all four banks.
- [ ] Audition the [Full sine chord](../build/next-dsp/ref-sine.wav) against the [bandwidth prototype](../build/next-dsp/bandwidth-sine.wav) if considering the prototype for release.

## PM and Moog register allocation

- [ ] Compare the PM candidate at 30 and 32 requested dry dense PM notes in Unsafe, including replacements.
- [ ] Compare dense PM with Plate, and sparse PM at matched loads for regressions.
- [ ] Compare dry single-sine Moog at zero and high resonance, including release and spread unison.
- [ ] Record steady ticks, attack peaks, sounding notes and xruns for each app, then verify the original slot, settings and banks after restoration.

## M8.9.23 Gravitone Prism

- [ ] Flash the app and confirm the new logo at boot.
- [ ] Open Settings → About and confirm Gravitone Prism, version M8.9.23 and Roterodamus.
- [ ] Hold and replace notes on a single-sine Moog patch in Unsafe with zero xruns.

## M8.9.24 Rectified Sine and Shared Noise

- [ ] Turn ALGORITHM from Saw through Rect Sine to Pulse. Load a previously saved Square patch and confirm its original sound.
- [ ] Play Saw plus White polyphonically with Shared Noise Off and White. Check separate note releases and listen to the change in noise texture.
- [ ] Compare CPU and xruns at matched held-note counts at both rates. Save the setting and verify it after reboot.

## M8.9.25 Device settings

- [ ] Install the new build and check Device defaults, including the six-voice ceiling, Lite+Merge, Fast clip and FX CPU2 Pipeline.
- [ ] Step through the 3, 4, 5, 6 and 8 voice ceilings and confirm they limit sounding voices.
- [ ] Change the Device options, press SAVE in Settings, power cycle, and confirm the saved values.
- [ ] Load a stored patch and confirm the settings remain selected and Shared Noise is gone.

## M8.9.26 Six-voice target

- [x] Fresh boot starts with six requested voices and a six-voice ceiling. Device offers a maximum ceiling of eight.
- [x] Hold and replace six dry notes, and confirm the default FX pipeline and the inline option both pass with zero xruns.
- [x] Confirm the six-note 42-send fixture sounds the same and uses fewer ticks.
- [x] Compare six-note Classic, Plate and Hall paths and verify which enable CPU2 overlap.
- [x] Verify patch banks and saved settings after the diagnostic flashes.

## M8.9.27 Slim model set

- [ ] Turn through the eight oscillator choices on each oscillator page.
- [ ] Open a Mod and Macro destination for oscillator 1 P1 and verify both sideways lines, the counter and screen-reader text.
- [ ] Load a legacy Square patch and a patch with an alternate reverb. Check Pulse at 50% and Classic playback.
- [ ] Play and replace six notes with Classic on and confirm zero xruns.

## M8.9.28 Destination layout and indexed oscillators

- [ ] Check the two rotated destination lines with a long page name on Mod and Macro pages.
- [ ] Turn through 1/8 to 8/8 on each oscillator page.
- [x] Verified banks A–C are empty and Bank D contains only D096–D127 by byte-for-byte device readback.
- [ ] Compare six-note playback across the four patch tiers and record any xruns.

## M8.9.29 Pulse Width

- [ ] Select Pulse and open its Shape page. Turn P1 Narrow down to −100% and P2 Wide up to +100%, then return to 0%.
- [ ] Select a different oscillator model and confirm its normal shape controls return.
- [ ] Browse all pages and confirm the separate OSC Width page is gone.
- [ ] Load a Bank D Pulse patch and confirm the saved duty cycle is reflected on its Shape page.

## M8.9.30 Chord strum

- [ ] Set Chord K4 to Off and confirm the chord plays together. Confirm the patch Glide page still controls glide.
- [ ] Try Up, Down, Alternate and Outside In. Use K4 on Chord Setup to check slow and fast speeds.
- [ ] Release a root early and confirm the pending notes stop. Repeat with Hold on and confirm the chord finishes.
- [ ] Enable the patch arp and confirm it plays the complete chord with strum enabled.
- [ ] Save settings and reboot. Confirm the strum mode and speed return.

## 1.0.0-beta.1 installer

- [ ] Use the browser installer over USB and verify the beta boots with the existing bootloader. Check the recovery menu again after the update.
- [ ] Select the factory preset option after backing up Bank A. Verify A000–A042 contain the factory presets, the rest of A is empty, and Banks B–D are intact.
- [ ] Leave the factory preset option unchecked and verify Bank A stays as it was. Confirm Install only enables after both acknowledgements are checked.
- [ ] Confirm the installer links to M-Flasher for bootloader installation and stock recovery.

## Eight-slot SRAM cleanup (build 9694C74D)

- [ ] At the six-voice default, play and replace a sustained chord on a previously clean factory patch in both guard modes. Check for xruns and worker failures.
- [ ] Set the ceiling to eight on a light eight-voice patch. Check the eighth note sounds and a ninth replaces a note cleanly.
- [ ] Play a String/Comb patch and a unison patch through note releases. Check for clicks or missing tails.

### ARP patterns and Voice octave

- [ ] From ARP, turn SELECT three pages clockwise to ARP PATTERN. Choose a rhythm on K1 and check that the step LEDs follow it.
- [ ] Return to CUSTOM and verify your edited steps and length still play. Save and reload a patch with a preset rhythm.
- [ ] On VOICE LIMIT, turn K4 from 0 to +1 while holding a note. Verify the pitch rises an octave and the keybed octave LEDs stay in place.
- [ ] Play over MIDI and verify the octave shift affects the synth. Check that changing the FM-1's keybed octave only shifts locally played notes.

### ALGORITHM assignments and favorites

- [ ] Set VOICE LIMIT K4 to −5 and +5 while holding notes. Verify the keybed octave indicators stay independent.
- [ ] Check the ALGORITHM row at the top of Device. Try BPM, a macro and Mod Wheel. Confirm the value popup follows turns and clears after one second.
- [ ] Double-tap REC on two synth pages. Check their stars and use Favorites mode to wrap between them in both directions.
- [ ] Remove a favorite with REC, save from Device, reboot and confirm the assignment and remaining favorites.
- [ ] Hold REC and turn a parameter knob, then send a MIDI CC. Verify MIDI learn still works and the favorite star stays in place.

## OSC1 audition

- [ ] At 360 MHz and Full 44.1 kHz, compare each new model against FM 2OP on the same six-note OSC1-plus-F1 patch. Record held and swept block ticks, xruns and worker failures.
- [ ] Repeat through note replacements and with incoming XMOD. Record timing and verify the actual sounding voice count.
- [ ] While notes sound, switch among the models and sweep Chip Steps across shapes and octave bands. Listen for clicks and excessive upper-note aliasing.
- [ ] Save and recall the audition patches, then verify model and Shape values in the Patch Manager.

## OSC1 audition extension

- [ ] Compare Feedback Sine and Pulse Divider with FM 2OP at six sounding notes, Full 44.1 kHz, dry and with OSC2 XMOD at 35. Record ticks, xruns and worker failures.
- [ ] Sweep Grain Swarm at high Density, Spread and Mix from one through eight requested notes. Test replacements and held model edits and record the clean voice limit.

## Exact-audio performance pass

- [x] Compare D120, D123 and D127 at two sounding notes and cycle through replacements with Full 44.1 kHz, Pipeline and USB audio active.
- [x] Compare dry and Pulse Divider XMOD at six notes and verify zero xruns and zero worker failures at the matched load.
- [x] Request a third voice on the heavy fixtures, replace notes and edit OSC1 while holding the chord. Record backoff and xruns.

## Feedback Sine and updated factory bank

- [x] Measure Feedback Sine with six notes and XMOD 35, and A049 at four notes, at Full 44.1 kHz. Verify zero xruns and worker failures during holds and replacements.
- [x] Repeat the dry Feedback Sine and Pulse Divider, A050 and D127 controls. Verify saved settings and all banks byte for byte after restoring live parameters.

## Triple FM 2OP, Formant and String A/B

Use the [baseline app package](<../build/heavy-unison/baseline/firmware/build/gravitone prism.fwsc>) and the [trial offline installer](../build/heavy-unison/gravitone-heavy-unison-trial-offline.zip). Leave the optional bootloader and factory preset actions unchecked.

- [ ] Use Full 44.1 kHz, Unsafe, six requested voices, ceiling six, and USB audio. Use Inline FX first, then repeat with Pipeline.
- [ ] Start from INIT. Set all three oscillators to FM 2OP, with level 45 and P1/P2 at 58/72. Use dry single Moog, cutoff 83, resonance 75, drive 25, attack 0 and sustain 100.
- [ ] Hold MIDI notes 48, 59, 52, 55, 62 and 65, then replace them with the same notes one octave up. Repeat at 3× unison using the first two notes, detune 18, spread 60 and phase 100.
- [ ] Repeat the two loads with all three oscillators set to Formant, then all three set to String. Keep the remaining patch values matched.
- [ ] For each model and load, record baseline and trial EFFECTIVE VOICES, sounding notes and copies, CPU meter, held and replacement ticks, xruns, and worker failures. Run three paired repetitions. If six copies drop, record the highest clean lower count separately.

The brief Inline smoke test below used two notes at 3× unison. CPU load is calculated from held ticks over the 139,320-tick audio deadline. The panel meter is a separate reading for the checklist.

| Triple model | Effective voice slots after replacement, baseline → trial | Sounding notes/copies after replacement | Held deadline load |
| --- | ---: | ---: | ---: |
| FM 2OP | 5 → 6 | 2/5 → 2/6 | 81% → 47% |
| Formant | 6 → 6 | 2/6 → 2/6 | 61% → 60% |
| String | 6 → 6 | 2/6 → 2/6 | 41% → 41% |

All six smoke fixtures recorded zero new xruns and zero worker failures on both builds. See [the full held and replacement timings](BUDGET.md#brief-fm-1-comparison).

## M8 dry deadline and renderer trials

- [x] At Full 44.1 kHz with Pipeline and USB audio active, ramp INIT and a dry Saw/Tri/Pulse patch to seven and eight notes. Play a second eight-note burst and check the diagnostic for all sounding notes, zero new xruns, and zero worker failures.
- [x] Compare the 16- and 32-frame oscillator tiles on six held triple-Formant notes with Inline output. Three paired windows were clean. The third pair cost more with 32 frames, so the 16-frame tile remains selected.
- [ ] Use `PYTHONPATH=host:third_party/fm1-base/tools python3 host/test_device_deadline.py` to repeat the brief dry regression after future changes. [Results and fixture settings](BUDGET.md#m8-oscillator-tiles-cutoff-ramps-and-2-trials)

## Patch sculpting and lower-zone MPE

- [ ] Randomize at zero and high depth in the browser and on the panel. Confirm zero is unchanged and the estimated voice budget holds at high depth.
- [ ] Mutate both ways and listen for small changes while oscillator models and routing stay as selected.
- [ ] Edit without saving, compare A/B in each editor, and return to the original unsaved edit. Verify the stored slot still contains B.
- [ ] Morph between two named patches in each editor. Hold GLO to open Sculpt. Change the destination with PRESETS and OCT± from another row, verify its name and bank color, then check the endpoints and save the blend.
- [ ] Play two independently expressive notes from a lower-zone controller. Check member bend, pressure, and slide, then master sustain, channel reuse, and MPE Off.

## Live editor gestures

- [x] The owner confirmed that live slider auditioning worked on the FM-1.
- [ ] Hold a note and drag cutoff rapidly. Check that the final device value matches the editor and one Undo restores the starting value.
- [ ] Turn a hardware knob after the sweep and confirm the editor resumes following device changes.

## OCT bend and panic

- [x] The owner confirmed that the revised OCT pitch bend works well on the FM-1.
- [ ] In GLO → DEVICE choose OCT BEND Medium, SAVE and restart. Hold a panel key and try both directions, short taps and releasing the key first.
- [ ] Check the feel of Instant and Glide at both rates with six held notes. Check diagnostics for xruns and worker failures.
- [ ] Hold a MIDI key on Presets and Settings and compare OCT with the controller wheel on several patches. Release all keys and check bank selection and OCT+ fine editing.
- [ ] Press both buttons during a held chord, arp and delay tail. Check immediate silence, PANIC feedback and no retrigger until replay. Repeat in a menu with bend OFF.

## Full FX and shared reverb candidate

- [x] Compare the previous and candidate builds with Full FX, 44.1 kHz, six held notes and identical levels. Record dry, isolated reverb and full-chain output and total ticks, effective notes and xruns.
- [x] Repeat with inline and Pipeline routing, including F3 and distortion, dense modulation, note replacement and the Bank D stress patches.
- [ ] Check Hall, Plate and Room with short plucks and sustained pads in stereo and mono. Listen for ringing, pitch wobble, clipping and abrupt tails.
- [ ] Switch models on both pages, save and reload, then check an older Classic patch and verify the editor agrees.

2026-12-27 — Matched hardware runs and captures are recorded in BUDGET.md. The latest app was restored and A063, all live parameters, saved settings and all banks verified against the pre-session backup. The Bank D stress sweep used archived fixtures in live memory only.

## Spring, Space and Reverb Type

- [ ] From Reverb turn SELECT twice. Verify K1 selects five types, and ALGORITHM follows Device settings for BPM, Mod Wheel and Favorites.
- [ ] Listen to Spring on plucks and Space on sustained chords. Check mono, switching, save and reload.
- [ ] Compare Full FX at six notes against Hall, inline and Pipeline. Record ticks, active notes and xruns.

## Extended reverb tails

- [ ] Compare 70%, 85% and 100% Decay on all models. Listen for ringing, clicks, pitch drift or level buildup on repeated chords.
- [ ] Check the Space guide settings on headphones and in mono. Release a chord and listen through the fade.
- [ ] Measure six notes at max Decay with Full FX inline and Pipeline. Compare Space against Hall and log ticks and xruns.

## Optional CPU clock

- [ ] Verify a new build starts at 360 MHz and leaving CPU Clock without SAVE cancels the edit.
- [ ] Only for an authorized overclock trial, save 396 MHz and power-cycle. Check NOW and M5 CLK KHZ, USB audio, MIDI, BLE, six-note Full FX, xruns and stability over a long session.
- [ ] Save 360 MHz, power-cycle and confirm stock timing and intact patches. Repeat on multiple units before considering a release.

## Full Pipeline and 66-preset Bank A

- [x] Read Bank A twice, validate records and compare the installer payload with the FM-1 export.
- [x] Compare all 66 slots on both builds at 360 MHz with USB audio open. Record sounding counts, block ticks and xruns in the [measurement table](benchmarks/full-fx-66.md).
- [ ] Audition sustained chords and patch changes during a longer BLE and USB session. Check for any new reset record and listen for glitches on A044.
- [x] Run six-voice Inline and Pipeline controls, dense modulation, eight-note replacements and Safe retests of the eight affected slots.
- [x] Restore A066 and compare all 534 live values, the four banks and stored settings with the pre-test backup.

## Patch gain

- [ ] With master volume low and compressor off, change COMP DYNAMICS K4 from 0 to +6 dB and back. Check for smooth changes and unchanged voice capacity.
- [ ] Save to a spare slot and reload. Check the trim and confirm older patches show 0 dB.

## External chord keyboard

- [ ] Save CHORD CH 16, reboot, enter PLAY and compare USB and Bluetooth notes 53–79 with the panel in Top and Side.
- [ ] Mix panel shapes with external roots, try Hold and strum, then change channels and exit PLAY. Check for stuck notes and audio dropouts.

## Held chords and heavy presets

- [ ] At 360 MHz with Full FX and Pipeline, hold six notes on INIT A067 and switch to A005, A044 and A045. Listen for interruptions and check the xrun counter.
- [ ] Browse A063–A066 quickly in both directions while playing, then release all keys. Check for stuck notes and listen for changes in the chord as the load guard steals voices.

## Heavy Unsafe regression

- [ ] In Unsafe with Full FX and Pipeline, hold a chord on A005 and switch directly to A044. Check the xrun counter and listen for clicks.
- [ ] Retry A045 attacks and switches into A060 at low monitoring volume. These still missed deadlines in the automated run.

## Standalone factory bank installation

- [ ] Back up the device banks. Install firmware with the optional factory step unchecked and confirm existing patches and the clean boot logo.
- [ ] Follow the Hub cheat sheet to Factory Patch Installer, then select Install Factory Bank A. Cancel once and verify Bank A is unchanged.
- [ ] Confirm the replacement on a backed-up unit. Check readback success, browse presets and compare banks B–D to the backup.
- [ ] Repeat from the extracted offline installer without a network connection.

### Legato velocity

- [ ] In LEGATO with VEL SENS 100%, overlap soft and loud bass notes, release back to the held note and listen for clicks with glide off and on.
- [ ] Set VOICE LIMIT K4 to 0%, save and reload. Check equal attacks and filter response at soft and hard strikes with pressure routes disabled.
- [ ] Compare six unison voices at equal and alternating velocities under the same load. Record ticks and xruns.

### Custom arpeggiator slides

- [ ] Select LEGATO voice and glide mode, 70 ms glide, UP, CUSTOM, ON/TIE/ON/REST. Hold two notes and check the second slides, the third attacks and the fourth rests.

### Bluetooth Auto Connect

- [ ] Connect a keyboard, set GLO → MIDI → Bluetooth Auto Connect ON, SAVE and power cycle. Check incoming MIDI without opening the connection page.
- [ ] Power the keyboard off and back on while playing six voices. Check reconnection, audio ticks, xruns and the separate computer link.
- [ ] Disconnect with SAVE. Check it stays disconnected until OFF/ON or restart. Switch OFF while linked and verify the link remains.
- [ ] Connect another controller and restart with both advertising. Only the new controller should connect. Check passkey pairing if supported.
