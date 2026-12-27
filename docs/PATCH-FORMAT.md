<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone patch and bank formats

Gravitone starts with empty banks A–D. An empty slot loads INIT from the parameter table and preserves Global and Chord settings. The 128 logical slots in each bank share a 32,736-byte payload. Available bytes are shown in the Patch Manager.

## Binary patch v1

All integers are little-endian. Offsets below are in bytes.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | Four bytes | `PRP1` |
| 4 | u16 | Version, 1 |
| 6 | u16 | Flags, currently written as zero by the panel |
| 8 | 16 bytes | Printable ASCII name, zero padded |
| 24 | u16 | Number of parameter entries |
| 26 | u16 | Reserved, zero |
| 28 | Repeated u16/i16 | Stable parameter ID and value |
| End − 4 | u32 | IEEE CRC-32 over all preceding bytes |

Write sparse entries in ascending ID order, without duplicates. Omitted IDs load defaults. Firmware ignores unknown IDs and clamps known values. The maximum record size is 2,304 bytes. JSON patches use `format: "prism-patch"`, `version: 1`, `name`, `flags` and a `values` object keyed by stable ID. JSON exports can also include tags, a 0–5 rating and a publishing flag. This metadata lives in the website or its archives. SysEx export puts the binary patch in an fm1-base `00 59` frame with command `0x71` and the standard 7-bit packing and body checksum. Import the SysEx through Patch Manager.

## Binary bank v1

The bank starts with `PRB1`, u16 version 1 and u16 slot count 128. The next 128 u16 values are the patch lengths in slot order. Zero denotes an empty slot. The patches follow immediately in slot order. Each carries its own CRC. The companion checks the whole transfer CRC before committing. The flash copy header adds a sequence number and its own checksums through fm1-base.

Over USB the companion exposes files `bank-A` through `bank-D`. Whole-bank writes stream into the inactive copy. The firmware checks the index and each patch as it arrives. The new bank becomes current after readback and a valid commit header. If transfer stops, the previous bank stays current. A multi-bank ZIP restore commits a bank at a time and reports which banks finished. The Patch Manager verifies each transfer by reading it back.

Turn PRESETS to open the browser on the current slot, or load slot 000 if there is no selection. Subsequent turns wrap through all 128 slots and load the highlighted sound. Empty slots load INIT and keep their slot address. OCT− and OCT+ switch banks at the same slot number. The browser and Save Patch count 000–127. Patch Manager and patch-pack guides use 001–128 for the same records. A parameter section button leaves the browser. Hold SAVE to edit the destination and name. PRESETS wraps through the slots and OCT−/OCT+ wraps through the banks. K1 cycles printable ASCII, K2 moves the cursor and K3 inserts a space or backspaces. Names hold up to 16 characters. Tap SAVE to write an empty slot. Overwriting an occupied slot, including a quick save to the current patch, requires a second SAVE. HOME returns from confirmation to the editor, or cancels the editor. A quick SAVE before a slot is selected stores the current settings snapshot. The MIDI learn map, Global and Chord parameters, and boot snapshot stay in the existing settings object. Patches include arp settings and steps. The older snapshot format migrates directly. The generic companion exposes that object read-only.

## ZIP exchange

Bank ZIPs contain one or more `bank-A.prb` through `bank-D.prb` files and a `banks.json` manifest. A local-bank ZIP can have tags, ratings and publishing flags by slot in the manifest. The device-bank backup contains all four bank files. Local-bank import places a single archived bank into the selected local bank. Device restore follows the bank letters in the archive.

Published ZIPs contain `pack.json` with format `prism-pack`, version 1 and an array of named JSON patches in `patches/`. The manager exports uncompressed ZIP entries and accepts that layout for import. Backup and published-pack exports are downloads. They do not publish externally.

In M8.1 a new INIT requests eight voices and explicitly stores parameter 45 when saved. An existing PRP1 with no parameter 45 continues to request four. Performance settings belong to the instrument and travel in its settings snapshot. Changing or auditioning a patch preserves those settings.

## Reverb models

PRP1, JSON, SysEx, and bank versions stay at 1. Existing reverb IDs 546–549 keep their meaning. New stable IDs are 650 for model, 651 for decay, 652 for diffusion, 653 for modulation, and 654 for low cut. The model values are 0 Classic, 1 Plate, 2 Hall, and 3 Room. An older patch omits these entries and loads Classic with the original decay at the default of 55%. Older firmware ignores the new IDs and plays those patches with Classic. Reverb parameters travel with the patch.

M8.9.24 adds Rectified Sine as oscillator model value 20 for OSC1, OSC2 and OSC3. Saved Square values remain 3 and still render as fixed-width Square. The on-unit model picker and website editor offer Rectified Sine in Square’s former position. Shared Noise (parameter 655) is a global Performance setting and is excluded from patches.

M8.9.25 removes Shared Noise. Its former ID 655 is retired. Device ceiling values 0–7 still represent 4–32 voices in steps of four. Values 8, 9 and 10 add ceilings of 3, 5 and 6 voices. The panel and website show these choices in numeric order.

M8.9.27 preserves oscillator values on disk. The picker exposes Sine, Triangle, Saw, Pulse, Saw Blend, Formant, String and FM 2OP, in that order. On playback, older Square patches use Pulse at fixed 50% width. Hard Sync and Supersaw use Saw. Fold and Evo Walker use Saw Blend. Phase Distortion and Evo Feedback use FM 2OP. Evo Table uses Formant. The retired noise oscillator models and Rectified Sine use Sine. The separate Noise mixer source remains available. Old reverb model selections use Classic. Retired reverb IDs 650 and 652–654 remain reserved; Classic Decay retains ID 651.

M8.9.28 reindexes the oscillator model values to 0–7 in picker order. These values are Sine, Triangle, Saw, Pulse, Saw Blend, Formant, String and FM 2OP. Older patches that contain oscillator-model values may select different waveforms. The M8.9.28 test bank was authored against the new indices.

M8.9.29 moves Pulse Width onto the individual oscillator shape pages. IDs 25, 33 and 41 still store duty cycle from 5 to 95 percent with a center of 50. P1 Narrow and P2 Wide are the negative and positive halves of that same stored parameter. Existing patches, modulation destinations and MIDI mappings keep their width values.

M8.9.30 retires Chord Glide ID 610. Chord Strum (656) and Strum Speed (657) are global settings saved with SAVE. Patch glide keeps its existing IDs and travels with the patch.

## Shared reverb engine

The current engine restores IDs 650 and 652–654 with their original meanings. The default model is now 2 (Hall). Both an omitted model and explicit 0 play Hall. Values 1 and 3 select Plate and Room. All three use new algorithms. Sparse exports omit default values. Decay is independent of Size. Diffusion, modulation and low cut default to 78%, 32% and 15%. PRP1 and bank versions are unchanged.

## Spring and Space

Patch parameter 650 adds Spring (4) and Space (5). Plate (1), Hall (2, default) and Room (3) retain their values. Legacy 0 still plays Hall and is hidden from the five-choice picker. The patch format version stays unchanged. Earlier three-model builds may clamp newer values to Room.

## Device clock preference

The PRS0 settings record begins with the existing magic followed by three 16-bit ID/value pairs. ID 0x8103 holds 360 or 396 MHz. IDs 0x8101 and 0x8102 hold the low and high halves of the firmware build ID. Only a matching prefix with 396 opts in. Older settings load normally at stock speed. The preference is excluded from patches, banks and live parameters.
