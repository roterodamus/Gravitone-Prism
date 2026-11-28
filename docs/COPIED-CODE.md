<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Copied code

M0 imports no code or musical data from InfeKt-FM1 or CoralFlower. The fm1-base template provides the application contract and bring-up pattern. The firmware uses the platform and test tooling through the pinned submodule. The generated installer, emulator and companion pages use fm1-base files at that same commit.

The M0 installer update adapts `web/fm1ota.js`'s `bootStages` from fm1-base commit `e4863fab25fcb5cf2be6d625992a017e1217d781` in `web/installer-updater.js` (MPL-2.0). It adds the Puya flash check on the selected MIDI link and verifies the firmware identity after the final restart. It embeds the unchanged MIT m-bootloader 2.4 package from the same submodule. The owner's local InfeKt-FM1 installer at `1dae60d` plus worktree changes was consulted for behaviour and the MIT notice.
