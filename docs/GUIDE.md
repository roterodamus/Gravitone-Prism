<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone Prism user guide

## Panel controls

The CPU meter is at top left and the battery is at top right. Below the centered title, the patch name sits at left and the section page counter at right. Each colored column shows its value, with a segmented bar for continuous settings or the option name and index for enumerated settings.

MACROS opens at power-on and is the first global page. Tap HOME from another global page to return to the four macro knobs. Turn SELECT once clockwise to reach PLAY with level, octave, tuning and pan. Parameter knobs move one step per detent by default. Enable ACCEL under GLO to move faster during quick turns. Hold OCT+ while turning to force single steps. Tap OCT+ or OCT− to transpose the panel keys.

**Patch gain** — On FX → COMP DYNAMICS, turn K4 to trim the patch by −18 to +18 dB. It works with the compressor off. Older patches start at 0 dB. Save the patch to keep the trim.

**Pitch bend** — Open GLO → DEVICE, select OCT BEND with K1, choose a speed with K2 and press SAVE. Fast (100 ms) is the default. Other choices are Off, Instant (5 ms), Very Fast (50 ms), Medium (250 ms), Slow (500 ms), Very Slow (1 second) and Glide (2 seconds). These times describe the travel from center to full bend. Release early for a shorter bend.

Hold a key on the FM-1 or a connected MIDI keyboard. On any page, including Presets, Save, Sculpt and Settings, press OCT− or OCT+ to move the synth’s pitch wheel. It uses the same patch ranges and BEND modulation assignments as a MIDI keyboard. Release the button or the last key to return to the current MIDI wheel position. Sustain and latched chords alone leave OCT available for octave changes, bank selection and fine editing.

**Panic** — Press both OCT buttons together on any screen, even with OCT BEND off. This silences notes and effect tails and clears sustain, bends and pending strums. Release both buttons and replay any held keys to resume. Your patch and edits stay in place.

Press GLO for Settings. Turn SELECT through MIDI, Device, About and Diagnostics. In MIDI and Device, use K1 to select a row and K2 to edit it. SAVE writes the settings. HOME exits. ALGORITHM follows its Device assignment across synth pages. Choose BPM, Macro 1–4, Mod Wheel or Favorites. Device starts with Algorithm, OCT Bend, Tune, LED Dim and Accel. Performance controls follow, starting with Ceiling.

### Effects performance

New settings use **FX Mode → Full** and **FX CPU2 → Pipeline**. Pipeline processes effects from the preceding 256-frame block while the synth prepares the next one. This adds about 5.8 ms at 44.1 kHz. Inline removes that block of latency. Existing saved settings take precedence. To change them, open GLO → Device, select each row with K1, adjust with K2 and press SAVE.

After installing through The Firmware Hub, open the cheat sheet and select [Factory Patch Installer](https://roterodamus.github.io/Gravitone-Prism/install/#factory-bank). Connect one FM-1 by USB and select **Install Factory Bank A**. This replaces all of Bank A after confirmation and leaves banks B–D untouched. Back up Bank A first. The offline installer includes the bank packaged with that download.

### Optional CPU overclock

The default is **360 MHz**. **396 MHz is experimental** and exceeds the chip vendor’s production recommendation. It can cause instability, hangs or audio dropouts. Back up your work before testing it.

Press GLO, turn SELECT to Device and use K1 to reach CPU Clock at the bottom. Turn K2 clockwise for 396 MHz or counterclockwise for 360 MHz. Press SAVE while still on that row, wait for the save confirmation, then power the FM-1 off and on. Leaving the row without saving discards the clock edit. The NOW line shows the active speed. The emulator stays at 360 MHz.

A different firmware build defaults to 360 MHz. Safe mode and the first start after an early boot failure also use 360 MHz. A fallback does not erase the saved choice. If the device starts at 360 after a failure, select 360 and save before restarting to prevent another overclock attempt.

### Bluetooth MIDI

To pair a keyboard, select Bluetooth MIDI in the MIDI list and turn K2 clockwise. Use K1 to pick a device and SAVE to connect or disconnect. HOME goes back to the MIDI list.

### Playing and editing

Press PLAY to enter chord mode. Play roots on the white keys and choose a chord shape with the black keys. In Top layout, the rightmost black key toggles Hold. Turn K3 on Chord Setup to choose Top or Side, each with latched or held buttons. In Side, the first three black keys select major, minor or diminished. The first four white keys add sus2, sus4, a seventh or a ninth. All other keys play roots. Hold chord buttons together to combine them. Use K4 on Chord to choose Off, Up, Down, Alternate or Outside In. Turn SELECT to Chord Setup, then turn K4 clockwise for a faster strum. Releasing the root stops pending notes unless Hold is on. The patch arpeggiator takes priority over strum. Set glide on the patch’s Glide page. PLAY returns from another page while chord mode is active. Press PLAY on the chord page to exit.

**External chord keyboard.** In GLO → MIDI, use K1 to select CHORD CH (default OFF), turn K2 to choose 1–16 and press SAVE. Set your keyboard to the same channel, for example 16. Pair it over Bluetooth or route its MIDI through a computer to the FM-1 USB MIDI input. This firmware does not host a directly attached USB keyboard. Press PLAY. MIDI notes 53–79 (F3–G5, with middle C at 60) mirror the 27 panel keys. In Top layout with latched buttons, tap note 73 for major and play note 60 for the root. You can split shapes and roots between keyboards. Chord input works independently of CHANNEL while editing other pages. Outside the range, with chord mode off or with MPE on, normal MIDI routing applies.

Press ARP to open the arpeggiator, then turn K1 to switch it on. Set the direction, octave range and division there. Turn SELECT for clock, gate, swing, latch, hold, MIDI output and the sixteen steps. Internal clock uses BPM on MOD CLOCK. A second press of ARP jumps to the pattern pages, where each knob sets a step to rest, on, accent or tie.

Press SEL to cycle through OSC 1–3, SUB, NOISE, VOICE and the FM destinations. SELECT scrolls through every synth parameter page, across groups. The counter below the title is local to its group. The top-center counter is the position across all synth pages. Global menus such as Bluetooth have their own navigation. On each oscillator’s first page, use K1 for the model, then K2 for level. Its shape and key controls follow. RING follows NOISE.

On VOICE, choose polyphonic or mono playing, then set unison, detune and stereo spread. SELECT reaches VOICE LIMIT, GLIDE and DRIFT. Turn SELECT to the CPU page under GLO to see CPU load, xruns and effective voices. Expensive patches can lower the effective count. Unison shares that count across its copies. Six voices are requested by default, with an eight-voice maximum ceiling.

The oscillator picker offers Sine, Triangle, Saw, Pulse, Saw Blend, Formant, String, and FM 2OP.

The OSC1 audition build adds Rect Sine, Octave Color, Chip Steps, Skew Tri and CZ Bend. Octave Color blends in a second or third harmonic with Amount and Color. Chip Steps uses Wave to pick stepped ramp (0–33%), pulse (34–66%) or triangle (67–100%). Skew moves the triangle peak. CZ Bend uses Bend and Knee to warp the sine. Feedback Sine uses Feedback and Movement for a progressively raspy, wandering tone. Pulse Divider uses Divide to select a two-, three- or four-cycle accent pattern at 0–33%, 34–66% or 67–100%. Grain Swarm uses Density for grain rate, Spread for inharmonic pitch movement and Mix for the cloud level. Raise Mix to hear the grains over the root. These model values require the audition firmware.

### Oscillator shape controls

| Model | P1 | P2 | P3 |
| --- | --- | --- | --- |
| Saw blend | Triangle to saw |  |  |
| FM 2OP | Modulator ratio | Index | Feedback |
| String | Decay | Damping |  |
| Formant | First formant position | Second formant position |  |

On a Pulse oscillator’s Shape page, P1 narrows the pulse from 50% to 5% and P2 widens it from 50% to 95%. The split readouts use −100% to 0% and 0% to +100%. The independent NOISE source has a brown-to-blue color control.

## Filters, distortion and FM

Press SEQ to cycle through FILTER 1, FILTER 2, ROUTING, DISTORTION and FILTER 3. The filter’s SETUP page selects its model, key tracking and envelope amount. ROUTING starts in SINGLE, which uses F1. For a stereo test, choose STEREO and set different cutoffs on F1 and F2.

Use the FM TO OSC pages for the bipolar sends from OSC1–3, then SELECT to set each send to FM (phase) or XMOD (pitch). The AUX page adds one send from SUB, NOISE or RING. Source oscillators can modulate a destination with their mixer level at zero. Each filter has its own FM source and amount.

Distortion runs after the voice sum. To enable it, choose a type and raise INTENSITY. Enable F3 in F3 SETUP to filter the distorted stereo signal. Press ENV to cycle AMP, FILTER ENV and ENV5. ENV5 GATE selects every note, first note or overlapping notes as the trigger, with last-note or highest-note key tracking.

## Modulation and MIDI learn

Press ENV to cycle through AMP, FILTER ENV, ENV3, ENV4 and ENV5, then use SELECT for timing, curve and reset pages. F1 and F2 can take ENV3 or ENV4 as their cutoff envelope.

Press LFO to cycle through six LFOs. Set DEPTH above zero and use EDIT to choose a modulation slot. Set SOURCE, DEST and AMOUNT. DEST shows the destination page and parameter name. The [companion parameter table](PARAMS.md) lists the stable IDs. Use VIA to scale the slot by another source and SELECT to reach its curve page.

Hold HOME to open the Macro assignment menu. Turn SELECT to browse assignments, or tap HOME to jump to the first assignment for the next macro. Hold HOME again to return to global page 1, or press a parameter section button to leave the menu.

Hold REC and turn the knob you want to assign. Release REC and move the MIDI controller. Press SAVE to keep the mapping. Hold REC and OCT+ while turning the assigned knob to clear its mappings.

## Stereo effects

Press FX to cycle through Chorus, Phaser, Delay, Reverb and Compressor. SELECT reaches Phaser Setup, Delay Clock and Comp Dynamics. The effects run in that order after F3. Set MIX to zero to bypass an effect, or set ACTIVE to OFF on Compressor.

Delay supports free time and internal or MIDI clock, up to 550 ms. Set SPREAD to 100% for alternating stereo repeats. Reverb has size, damping and pre-delay controls. Compressor uses one shared gain for both channels and feeds the output limiter.

From Reverb, turn SELECT forward twice to Reverb Type. K1 selects Plate, Hall, Room, Spring or Space. ALGORITHM keeps its global assignment on all three pages. Hall gives pads a long, moving tail. Plate has brighter, closer reflections. Room keeps short notes distinct. Spring adds a short, bright twang to plucks. Space gives sustained notes a longer, darker tail with slow movement. Older Classic patches now play through Hall and may sustain longer. Lower Decay or Mix for a closer sound.

Turn SELECT once from Reverb to reach Tone. K1 controls decay independently of size. K2 increases diffusion to soften individual reflections. K3 adds slow pitch movement. K4 removes bass from the reverb input. For a warm pad, start with Hall, 25% Mix, 70% Size, 60% Damp, 20 ms pre-delay, 65% Decay and 80% Diffusion. Switching models clears the previous tail.

Above 70% Decay, every reverb becomes longer and more diffuse. Space adds a second moving reflection and lets the wet sound swell as you release a chord. For a wide ambient wash, try Space with Mix 58%, Size 100%, Damp 55%, Pre-delay 14 ms, Decay 100%, Diffusion 100%, Mod 65% and Low Cut 15%. Play a short chord and leave time for it to fade. Reduce Mix or Decay if successive chords overlap too much.


## Patch banks

Turn PRESETS to open the browser and turn again to browse all 128 slots in the bank. The highlighted slot loads immediately. Empty slots load INIT and remain available as save targets. OCT− and OCT+ switch banks at the same slot number. The browser and Save Patch count slots from 000 to 127. For example, device C000 is C001 in Patch Manager.

Hold SAVE to open the editor. K1 changes or appends a character, K2 moves the cursor, and K3 inserts a space clockwise or backspaces counter-clockwise. PRESETS chooses the slot and OCT− or OCT+ changes bank. Tap SAVE to write an empty slot. For an occupied slot, tap SAVE again to confirm or HOME to return to the editor. HOME in the editor cancels. Stop playing before writing a bank.

With Live enabled, drag a slider to audition changes over USB. Undo restores the value before the drag. Offline, the same gesture edits only the local draft.

The Patch Manager can edit a local patch with the FM-1 disconnected. Connect via USB in Chrome or Edge for live editing and bank transfers. Save local slots, exchange JSON or SysEx patches, or download a ZIP backup before replacing device banks.

## Installation and recovery

Use M-Flasher to back up your FM-1 and install m-bootloader for USB recovery. If you already have m-bootloader, keep it in place. [M-Flasher project](https://github.com/jvitkauskas/m-flasher).

Connect one FM-1 by USB and open the Gravitone installer in Chrome or Edge. It uses the classic USB MIDI app update and preserves the installed bootloader. Keep the USB cable connected through the restart.

Select the factory preset option to install Roterodamus’s factory presets over Bank A after the firmware starts. The [Bank A file](../patches/factory/bank-A.prb) is also available for Patch Manager.

For stock recovery, use M-Flasher and the official FM-1 firmware. A full stock restore can replace m-bootloader with the M-VAVE bootloader.

The installer works directly from the extracted archive. To use the emulator and companion offline, serve the folder locally with `python3 -m http.server --bind 127.0.0.1` and open `http://127.0.0.1:8000/`.

[Licensing](../LICENSING.md) · [Credits](../CREDITS.md)

## Emulator factory presets

Switch on the emulator, select **Load factory presets**, and confirm to replace its Bank A with the factory presets. Use PRESETS on the virtual panel to browse them.

## Recording and pitch bend

MASTER sets the speaker and headphone level. USB recordings use the synth output at unity gain, so you can turn down the FM-1 while recording. Patch LEVEL and the effects still shape the recorded signal.

On the PITCH BEND page in the Voice section, K1 sets the downward range and K2 sets the upward range in semitones. Each direction covers up to two octaves. Set either to zero to disable bending in that direction. SAVE stores both with the patch. Existing patches start at −2 and +2 semitones. BEND remains available separately as a modulation source.

## Sculpt a patch

Use the Patch Manager's sculpt controls or hold GLO to open **Sculpt** on the FM-1. On the device, K1 chooses the tool and PLAY runs it. K2 sets Randomize depth or the active Morph amount.

- **Randomize** changes the current sound within a curated range. At 70% depth and above it may change one enabled oscillator model. Zero depth leaves the patch as it was.
- **Mutate** makes small changes to the current models. Both tools keep the starting patch's estimated voice budget. Heavy or restricted patches may yield fewer available edits. The runtime load guard still applies.
- **Compare A/B** switches between the unsaved edit and the saved slot. Toggle back to recover the edit exactly. In the Patch Manager, turn on Live edit before comparing if you want to hear both sides through the FM-1.
- **Morph** blends from the current edit to a selected bank slot. On the FM-1, PRESETS selects the slot and OCT−/OCT+ choose the destination bank from any Sculpt row. The page shows the current patch at the top and the destination below the tools, with the destination bank’s color. PLAY starts the preview. At 50%, enums and discrete choices switch to the target together. Continuous knobs interpolate over the entire range. Press PLAY again on the device or Apply blend in the Patch Manager to keep the result as an edit. HOME on the device and Cancel in the browser discard the preview. Store or SAVE writes the resulting sound as an ordinary patch.

## Play with MPE

Under GLO → MIDI, set **MPE** to **Lower**. Configure the controller for a fixed lower zone with channel 1 as master and channels 2–16 as members. **MPE Bend** sets the symmetric member bend range and starts at 48 semitones. SAVE under GLO keeps both settings. The master wheel continues to use the patch's pitch-bend ranges.

Use **NOTE BEND**, **NOTE PRESS**, or **NOTE SLIDE** as matrix Source or Via. Member Channel Pressure drives NOTE PRESS and member CC74 drives NOTE SLIDE. Master sustain and panic act on the zone. Arpeggiated notes follow master expression. Choose **Off** to return to the ordinary MIDI channel setting. Configure the zone and bend range on the controller and FM-1 directly.
