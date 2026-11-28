<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Decisions

- M0 / Use temporary read-only reference checkouts under `/tmp/prism-fm1-ref` because creating `/ref` required administrator authentication. The build pins only fm1-base in `third_party/` with its upstream BSP submodule.
- M0 / Implement the template bring-up in original GPL code against the pinned platform and assemble the upstream MPL installer. This keeps the app’s licence clear and leaves upstream source untouched.
- M0 / Use one sine voice with last-note priority, bounded MIDI intake, and smoothed level and MASTER gain. Defer the voice allocator and second-core work to their specified milestones because M0 needs one reference tone.
- M0 / Enable own-stack BLE central and pairing, reuse `btdev`, and open it from GLO. This tests the planned global-menu entry and keeps REC available for MIDI learn.
- M0 / Keep settings as a versioned, ID-keyed A/B store record in the standard data area. Expose it read-only through the generic companion so an M0 package can export settings without defining a patch import format early. The 20 live parameters remain writable over the companion protocol.
- M0 / Use five generated four-knob pages. PLAY sets the test voice. AMP, FILTER, LFO and MACROS exercise the schema and transport while their DSP is staged in later milestones.
- M0 / Embed the app package in the generated installer so it opens from disk in Chrome or Edge. Use upstream stock recovery and leave the optional replacement bootloader out of the bundle to keep the M0 install app-only.
- M0 / Use static buildless HTML and the generic fm1-base companion. InfeKt-FM1's two-sided bank views, staged writes and backup/export are design inputs for M6. The inlined page carries bundled content and firmware-specific protocols. CoralFlower's chord specification and licence are recorded for M7.
- M0 / Use a development identity under `FM-1_84` for the hardware gate. Keep public release metadata and the externally hosted words URL pending a repository and site URL. The offline site carries the words data locally.
- Target / Use four banks A–D. Put global distortion after the voice sum and before global F3, with its own ENV5, then time-based effects. This follows the confirmed signal flow and keeps the distortion and F3 workload independent of voice count.
