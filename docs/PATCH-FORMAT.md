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

Turn PRESETS to open the preset menu without changing the current sound. Subsequent turns browse INIT and occupied slots. In the menu, OCT− and OCT+ switch banks and keep the slot number if occupied, or select the first occupied slot or INIT. A parameter section button leaves the menu. Hold SAVE to edit the destination and name. Tap SAVE to write the selected slot. Before selecting a slot, tap SAVE to keep the current settings as in M5. The MIDI learn map, Global and Chord parameters, and boot snapshot stay in the existing settings object. Patches include arp settings and steps. The older snapshot format migrates directly. The generic companion exposes that object read-only.

## ZIP exchange

Bank ZIPs contain one or more `bank-A.prb` through `bank-D.prb` files and a `banks.json` manifest. A local-bank ZIP can have tags, ratings and publishing flags by slot in the manifest. The device-bank backup contains all four bank files. Local-bank import places a single archived bank into the selected local bank. Device restore follows the bank letters in the archive.

Published ZIPs contain `pack.json` with format `prism-pack`, version 1 and an array of named JSON patches in `patches/`. The manager exports uncompressed ZIP entries and accepts that layout for import. Backup and published-pack exports are downloads. They do not publish externally.

In M8.1 a new INIT requests eight voices and explicitly stores parameter 45 when saved. An existing PRP1 with no parameter 45 continues to request four. Performance settings belong to the instrument and travel in its settings snapshot. Changing or auditioning a patch preserves those settings.
