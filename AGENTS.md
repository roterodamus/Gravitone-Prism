# AGENTS.md: Gravitone

An original polyphonic synthesizer firmware for the M-VAVE FM-1, plus a website to install it and manage patches.
Licence: **GPL-3.0-only** for original firmware and project code. Keep third-party components under their per-file licences. Source files carry an `SPDX-License-Identifier`. Full design is in `docs/SPEC.md`; read it before coding.

## Roles
- **Human (owner):** the only one with an FM-1. Tests on hardware, reports "works / broken + what I saw". Gives little input.
- **You (agent):** design, build, simulate, measure, document. Make decisions yourself; record each in `docs/DECISIONS.md`
  (one line: decision, why, alternative). Ask the human only when blocked on hardware facts only a device can answer.
  Run tests against the physical FM-1 only when the owner explicitly asks for that test session.

## Reference repos (clone into `/ref`, read-only, never vendored blindly)
| Repo | Use it for | Licence care |
| --- | --- | --- |
| charlesvestal/fm1-base (+ submodule felucca-bsp) | **The platform we build on.** `plat.h`, `template/`, `tools/build.py`, `fm1.toml`, web emulator, companion services, installer pages | MPL-2.0, file by file. Keep its files MPL; our own files GPL-3.0-only. Do not edit fm1-base files; if you must, keep the change MPL and list it in `docs/FM1BASE-CHANGES.md` |
| j0kerpack/InfeKt-FM1 | Inspiration **and reusable code** (patch/bank handling, web patch manager, arpeggiator, BLE keyboard, MIDI learn, DSP, UI) | GPL-3.0-only + extra permission. **Code may be copied only under the rules below. Wavetables and patches (factory banks, drum/hat tables, presets, any data tables that are musical content) must never be copied.** No "Virus compatible" claims. |
| Owner's fork at `/home/afro/InfeKt-FM1` | Read-only reference for the working installer, recovery flow and other relevant source | Apply the same per-file rules as upstream. Record the commit and any worktree changes consulted when reuse depends on them. |
| Julius Vitkauskas's m-bootloader | Optional FM-1 recovery bootloader, taken from the pinned fm1-base distribution | MIT. Keep the upstream package and copyright and licence text together. Link the source release and the MIT notice from the installer. |
| FicusFicusov/CoralFlower | Chord mode (`docs/SPEC.md`, firmware/src) and its key-LED behaviour | Read `LICENSING.md` first. Reuse code only if compatible with GPL-3.0-only; otherwise reimplement from its SPEC |
| hugelton/felucca-bsp | Chip/board layer, via fm1-base | MPL-2.0 |

## Copying code from InfeKt-FM1 (allowed only when all of these hold)
1. **Per-file licence check.** Read the file's `SPDX-License-Identifier` and `LICENSE`, `LICENSE-ADDITIONAL-PERMISSION.md`, `README-SOURCE.md`, `PROVENANCE.md`. Reuse eligible GPL-3.0-only app code under its existing terms. Keep installer files or adaptations derived from the fm1-base or InfeKt installer under MPL-2.0 with their original notices. Keep the separately packaged optional m-bootloader under MIT. Anything with unclear licensing or provenance, including code mixed with embedded content, requires independent provenance before reuse. The MIT emulator patch stays excluded.
2. **Code only, no content.** Never copy wavetables, patches, factory banks, hi-hat/drum tables, fitted lookup tables that encode the sound of a commercial instrument, or sample/preset data. If a code file embeds such data, copy the logic and generate our own data. Read `PROVENANCE.md` for the engine parts that were measured or fitted from a reference instrument; skip those, do not reuse their fitted numbers.
3. **Keep notices.** Keep the original copyright line and SPDX header in every copied file, add ours beside it. Record each copied file or function in `docs/COPIED-CODE.md` (source path, commit hash, what changed) and in `CREDITS.md` and `LICENSING.md`.
4. **Section 7 permission.** InfeKt's extra permission (linking JieLi's binary libraries) stays on the copied files; we use the own Bluetooth stack, so it is not needed, and we do not extend it to our own files. Ask the human before removing or changing any licence text.
5. **Fit, do not paste blindly.** Copied code must follow our rules (no `double`, one parameter table, our UI structure, `app_say`, tests, BUDGET.md entry). Prefer adapting a small unit (a function, an arpeggiator core, a bank store routine) over importing large blocks.
6. **When in doubt, write your own.** Note the doubt in `DECISIONS.md`.

## Hard platform rules (from fm1-base; verify against `include/plat.h` and `docs/SECOND-CORE.md`)
- The app sees only `plat.h`. Implement `app_init`, `app_frame` (UI, ~60 Hz), `app_render` (audio ISR), `app_tick`, `app_say`, `app_config`.
- **No `double`** (the build rejects it). No malloc in the audio path. No hardware access outside the BSP.
- Budget: 581 KB flash app slot, 96 KB RAM (`.data`/`.bss`), 336 KB pool (`PLAT_POOL`), CPU 360 MHz, **second core** via `cpu2 = true` (render half the voices on core 2; jobs must not write the same memory). Use `ram_layout = "packed"` if needed. Re-measure on the real build, do not trust these numbers.
- Bluetooth: use **`ble = true`, `ble_central = true`, `ble_stack = "own"`** (fm1-base's own stack; no JieLi binary libs, so no extra GPL permission is needed). Use `lib/btdev` for the keyboard pairing page.
- Use `companion = true` (APP_PARAMS, APP_FILE_OBJS/APP_FILES) so the website edits parameters live and moves patches. Do **not** enable `link` unless you want Ableton Link.
- Ship nothing proprietary. All wavetables, presets and tables are generated by our code or written by us.

## Repository layout
```
firmware/            fm1.toml, app.h, app.c (thin), src/{engine,ui,patch,midi,arp,chord,fx}/ , words.tsv
firmware/engine/     pure C, float, no plat.h dependency (so the host renderer and tests can link it)
host/                offline renderer (WAV out), param fuzzer, CPU profiler, golden-file tests
web/                 site: index, install, patches (manager+editor), emulator, guide. Plain HTML/JS, no build step if possible
docs/                SPEC.md, DECISIONS.md, HARDWARE-TEST.md, PARAMS.md (generated), PATCH-FORMAT.md, BUDGET.md
tools/               gen_params.py (one param table -> C, web JSON, docs), make_site.py, release.sh
third_party/         fm1-base (submodule), nothing else
```
**One source of truth for parameters:** `engine/params.tsv` (id, name, group, min, max, default, unit, enum labels, mod flags,
page/knob position). `tools/gen_params.py` generates the C table, `APP_PARAMS`, web JSON, `docs/PARAMS.md`, UI page tables.
Never hand-write a parameter in two places.

## Working method
1. Work in milestones M0..M9 (`docs/SPEC.md` section 12). Each milestone ends with: tests green on host, a flashable `.fwsc`,
   the website updated, and a **`docs/HARDWARE-TEST.md` section of at most 10 checkbox lines** for the human.
2. **Measure before promising.** After M1 write `docs/BUDGET.md` with cycles/sample per oscillator model, filter model,
   effect, and the max voice count that fits in the audio block at 360 MHz (both cores) with and without FM coupling. Every feature
   declares its cost. If the full spec does not fit, apply the degradation rules in SPEC section 11, never silently drop features:
   record what was cut or made optional.
   Benchmark at six sounding voices by default and gate any promotion on lower ticks at matched load with zero xruns. The public voice ceiling is eight. Separate fixed output cost from voice work.
3. Everything that can be tested without the device must be: host renderer, scripted UI tests via fm1-base's host simulator,
   web emulator build (`tools/build.py --web`). The human's time is only for sound quality, feel, Bluetooth, flashing and CPU headroom.
4. Safety first on the device: a watchdog-safe audio loop, output limiter before the DAC, parameter clamping, NaN/denormal guards,
   and a **rescue path** (installer can always reflash the stock or fm1-base template; document it in the guide). Never write to
   flash areas other than the app slot and the store/data area fm1-base provides during normal firmware operation.
   The installer may offer a separate, unchecked m-bootloader option after a verified Gravitone install. Write that package
   only after explicit selection and verification of the Puya P25Q80 flash chip (`856014`) on the device about to receive it.
5. Commit small, one topic per commit. Keep `docs/DECISIONS.md` current. Do not leave TODOs without an entry in `docs/BACKLOG.md`.

## Definition of done for any DSP unit
- Unit test: no NaN/Inf for the full parameter range and 10 s of random modulation; output bounded; DC bounded.
- Aliasing check for oscillators (FFT test: alias energy below a documented threshold at 5 test pitches).
- Entry in `BUDGET.md` with measured cycles. Entry in `PARAMS.md` (generated).

## UI rules (summary; details in SPEC section 7)
Screen 240x240. Four knobs K1..K4 map to 4 parameters per page, drawn as columns: `K1..K4` header, name, value (% or unit/enum).
SELECT encoder = previous/next page across all synth parameter sections, wrapping at the ends. Keep the local page count
under the title and the global count at top center. Place the four macro knobs on the first global page. Omit the Macro assignment menu, chord mode and global settings from the global sequence. Hold HOME to open Macro assignments. Hold HOME again to return to global page 1. Tap HOME inside Macro assignments to bookmark the next macro, or press a parameter section button to leave.
Each section button is a **bookmark**: first press opens the
section's page 1, further presses step through that section's bookmarked pages (e.g. SEL: OSC1, OSC2, OSC3, SUB/NOISE...), wrapping.
PRESETS encoder browses patches, ALGORITHM encoder changes the model/type of the thing on the current page.
Every screen must also have an `app_say` text for the screen reader.

## Style
C11, single-precision float in DSP, fixed-point only where measured as needed. `static inline` hot paths, `PLAT_RAM_CODE` for the
hottest loops only after measuring. Block size from `app_config`. No dynamic allocation after init. Comments explain *why*.
Website: no framework unless justified in DECISIONS.md; must work offline from a downloaded zip (like InfeKt's installer) and in
Chrome/Edge (WebMIDI + SysEx). Respect fm1-base's installer protocol; reuse `web/fm1ota.js`/`fm1pkg.js` (MPL) unmodified.

## Release
GPL-3.0-only `LICENSE`, `LICENSING.md` (list MPL fm1-base files and installer adaptations, optional MIT m-bootloader, fonts OFL, JieLi SDK Apache-2.0 fetched not committed),
`CREDITS.md` (fm1-base, felucca-bsp, CoralFlower and InfeKt-FM1, including every copied file listed in `COPIED-CODE.md`), firmware identity `id_prefix`
distinct from other firmwares, `firmware.json` per `fm1-base/docs/FIRMWARE-JSON.md`, GitHub Pages site, tagged releases with `.fwsc`.
