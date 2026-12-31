# Gravitone design specification

This document records the original targets. For shipped controls see the [guide](GUIDE.md) and [generated parameters](PARAMS.md). The beta includes Sculpt, lower-zone MPE and eight extra OSC1 audition models. Six voices are the default and eight the ceiling. See the [budget](BUDGET.md) for measured limits.

Gravitone is the firmware and companion. Everything below is a **target**; section 11 says what to cut if the CPU/RAM budget forces it.

## 1. Signal flow (per voice, then global)
```
OSC1 OSC2 OSC3 SUB NOISE ──> FM/XMOD matrix (osc<->osc, osc->filters) ──> RING MOD
        └──> MIXER (levels, pan) ──> FILTER ROUTING [F1, F2] ──> AMP (env) ──> voice pan/unison spread
voices summed ──> DISTORTION (global) ──> FILTER3 (global, own env ENV5) ──> FX: chorus, phaser, delay (ping-pong), reverb, compressor ──> limiter ──> out
```
Voices are stereo only after unison/spread. Per voice: OSC, F1, F2, amp. **Global (one instance, stereo): distortion, F3, all FX.** Distortion always sits before the time-based FX (delay, reverb, chorus, phaser), never after them. Consequence: ENV5 cannot be per voice (see section 5).

## 2. Oscillators (OSC1, OSC2, OSC3 identical), SUB, NOISE
Common per-osc params: MODEL, COARSE, FINE, KEYFOLLOW, LEVEL, PAN, PHASE/RESET, DRIFT, P1, P2 (meaning depends on model), SYNC SRC (off/osc n).
Models (id: name: P1 / P2):
1. SINE: - / -
2. TRI: skew / -
3. SAW (PolyBLEP): - / -    4. SAW (PolyBLAMP-corrected tri-saw hybrid): ramp-shape / -
5. SQUARE: - / -    6. PULSE: width / PWM depth (PWM by LFO source in matrix)
7. FM2OP (sine on sine): ratio / index (own feedback via P3 hidden in editor)
8. PD (phase distortion: Casio CZ-style resonant saw/pulse/sync shapes): amount / shape
9. FOLD (wavefolder on sine or tri): fold / symmetry (+ source select in editor)
10. HSYNC (hard sync pair, internal slave): slave ratio / sync shape (BLEP-corrected)
11. NOISE-W 12. NOISE-PINK 13. NOISE-PINKF (cheap filtered pink) 14. NOISE-BROWN: colour/ -
15. KS (Karplus-Strong): decay / damping, excited on note-on with noise burst; pitch via fractional delay (allpass tuning)
16. SUPERSAW-LITE (7 detuned PolyBLEP saws sharing one phase accumulator trick if cheap): detune / mix
17. FORMANT (FOF-lite, 2 formants): vowel X / vowel Y
18-20. **Evolving oscillators** (section 3).
Reserve ids to 32 so later models do not break patches. Model switch must not click (crossfade 2 ms) and must keep P1/P2 values.

**SUB:** sine or pulse, octave -1/-2, level, pulse width. **NOISE:** white..brown via one-pole tilt filter, COLOUR knob (-100 brown .. 0 white .. +100 blue-ish/tilted), level; per-voice seeded LCG (no shared state across cores).
**RING MOD:** pair select (1x2, 2x3, 1x3, sub x 1), level in mixer, mix of dry/ring.

## 3. Cheap evolving oscillators (research item, report cost in BUDGET.md)
Target: slowly changing timbre, < ~2x the cost of a plain saw, < 4 KB RAM total shared tables (tables generated at boot, none in flash).
- **EVO-A "Walker":** PD/fold oscillator whose P1/P2 are driven by two per-voice smoothed random walks (rate and range controls). ~free.
- **EVO-B "Morphtable":** 8 frames x 128 samples x int8 (1 KB per table, 2 built-in generated tables: additive-harmonic sweep, formant sweep). Frame position slowly auto-scans (SCAN RATE, SPREAD), linear interpolation between frames and samples, mipmap-free: use band-limited by construction (limit harmonics per frame, 2 pitch-range copies if needed).
- **EVO-C "Spectral drift":** 12-16 additive partials with fixed harmonic ratios and amplitudes slowly random-walked from one shared 16-value generator advanced once per block, voices read it with a per-voice phase offset (cost = one table lookup per partial group, not per voice).
- **EVO-D "Feedback coupling":** self-FM with 1-sample delayed output and slow DC-bias walk. Instability guard: clamp + soft limit.
Compare A-D on cost and sound; keep the best 2-3 as models 18-20 and record why.

## 4. FM / cross-mod matrix
Sources: OSC1, OSC2, OSC3, SUB, NOISE, F1 out, F2 out (for filter FM only), ring out.
Destinations: phase of OSC1..3 (**FM**, linear phase mod), frequency of OSC1..3 (**XMOD**, exponential), cutoff of F1, F2, F3 (**filter FM**), plus ring mod input.
UI: a 3x3 osc->osc grid (amount, bipolar) split into FM and XMOD type per cell, plus per-filter "FM SRC" (any source) and "FM AMT". All amounts modulatable.
Implementation: 1-sample-delayed feedback for loops (document it), per-voice per-sample coupled path used only when any amount != 0; the uncoupled fast path renders oscs in blocks. Oversample only the osc whose FM index is high (adaptive 2x), and only if budget allows.

## 5. Filters
Two per-voice filters F1, F2, and one optional **global** F3 after the distortion (own envelope ENV5, own cutoff/res/model/mode/drive/env amount/FM). F3 runs once on the summed stereo signal, so ENV5 has a **TRIGGER** mode: every note-on, first note only (retrigger when all keys released), or legato-only; keyfollow follows the last/highest note. If a per-voice F3 is ever wanted, put it before the distortion as a v2 option.
Each filter: MODEL, MODE, CUTOFF, RESONANCE, DRIVE, ENV AMT (source env selectable: filter env or E3/E4), KEYFOLLOW, FM SRC, FM AMT.
Models and modes:
- MOOG (4-pole ladder, zero-delay feedback / TPT, nonlinear): LP24, LP12, BP, HP
- POLYVOX (Oberheim/Polyvoks-style 4-pole with different feedback character): LP24, LP12, LP6(+res?), BP, HP
- DIODE LADDER (TB-style, resonance compensation): LP24, LP12, HP
- BIQUAD (TPT-SVF or RBJ biquad, stable under modulation): LP, HP, BP, notch, peak, low shelf, high shelf
- SALLEN-KEY (MS-20-ish 2-pole with diode clip on feedback): LP, HP, BP
- FORMANT: vowel A..U morph, shift, Q (3 band-pass biquads)
- COMB: positive/negative feedback, tuned to cutoff, damping
Drive: pre-filter saturator per model where it makes musical sense (ladders, SK); hide the control otherwise.
**Routing (F1+F2):** SINGLE F1, SERIAL4 (F1 2p -> F2 2p), SERIAL6 (4p -> 2p or 3p+3p, document), SERIAL (full F1 -> F2), PARALLEL, PARALLEL+MIX (F1/F2 blend), SPLIT (osc1+sub -> F1, osc2+osc3+noise -> F2), STEREO (F1 left, F2 right, spread), plus 1-2 more (e.g., F2 feeds F1 resonance, LP/HP split). Cutoff offset between F1/F2 (LINK) knob.

## 6. Modulation
**Envelopes:** AMP, FILTER, ENV3, ENV4, ENV5 (F3's own). Stages: delay, attack, hold, decay, sustain, release, each with **slope** (-100 log .. +100 exp), loop mode (off/AD loop), velocity sensitivity, retrigger, key-follow time scaling.
**LFOs 1-6:** shapes sine, tri, saw up/down, square, S&H, S&Glide, random-smooth; RATE (free Hz or clock-synced divisions), SYMMETRY, PHASE, DELAY/FADE, KEYFOLLOW, RESET (free / note / sync-on-clock), **POLY** (per-voice vs global). LFO1-3 additionally have an **own envelope** (attack/decay/depth shaping) and clock source (internal tempo, MIDI clock). LFO4-6: same minus env.
**Mod matrix 10 slots:** SOURCE, DEST, AMOUNT (bipolar), VIA (second source scaling the amount) + curve (lin/exp/step). One slot per page (K1 src, K2 dest, K3 amount, K4 via). Sources: all LFOs, all envs, velocity, aftertouch/pressure (APP_TOUCH), mod wheel, pitch bend, key (note number), random per note, 4 macros, MIDI CC x2, constant. Dests: every parameter with `mod=1` in `params.tsv` (so adding a parameter automatically adds a dest).
**Drift:** GLOBAL DRIFT (amount, rate), per-osc and per-filter drift depth, per-voice random seed. Implemented as smoothed random walks (one generator per voice per block). Also "analog age" slow detune of tuning.

## 7. UI, buttons, encoders (240x240, 4 knobs)
The shared 240×240 parameter page follows `docs/design/gravitone_ui_assets/layout.json` and its reference renders. CPU is at top left, the synth-wide page counter is centered above the title, and the battery is at top right. The patch name and section page counter sit under the title. Four colored columns align with the physical knobs and show parameter names and values. Oscillator model and LFO shape selectors include waveform icons. Envelope pages place a shared envelope graph above the four controls. Continuous values use a 12-segment bar. Enums use a one-based index and a rotated option name. CPU and battery refresh twice a second. The CPU percentage highlights xruns for three seconds after the most recent event, and the outline blinks when the battery is empty. Knobs move the value; hold SHIFT is not available, so use knob **push-less** fine mode: ALGORITHM encoder not used for fine; use OCT+ held while turning = fine step (document and keep consistent).
Left controls: MASTER pot = volume. SELECT steps through all synth parameter pages in order and wraps. Keep the section page number beneath the title and put the global page number at the top center. Chord mode, the Macro menu and global settings are outside this sequence. PRESETS opens the five-row browser, then wraps through slots 000–127. The center slot loads immediately and empty slots load INIT. OCT− and OCT+ change banks while keeping the slot number. ALGORITHM uses the assignment at the top of GLO → Device. Choose BPM (default), Macro 1–4, Mod Wheel or Favorites. ALGORITHM edits show a one-second inset value popup. Macro edits on MACROS update the visible columns directly. Macro and Mod Wheel popups use horizontal 12-segment bars. Mod Wheel shares the internal CC1 source.
**Bookmarks** (button press n steps to its n-th bookmarked page group, wraps):
| Button | Bookmark cycle (each entry opens a group of pages) |
| --- | --- |
| SEL | OSC1, OSC2, OSC3, SUB+NOISE+RING, MIXER+XMOD/FM matrix, VOICE (polyphony, mono types, unison, spread, portamento + type, drift) |
| SEQ | FILTER1, FILTER2, ROUTING, DISTORTION, FILTER3 (global, after distortion, own env) |
| EDIT | MOD MATRIX slots 1..10 (one page per slot) |
| ENV | AMP, FILTER, ENV3, ENV4, ENV5 (F3, global) |
| LFO | LFO1..LFO6 (LFO1-3 have 2 pages: osc+env/reset/clock) |
| FX | CHORUS, PHASER, DELAY (ping-pong), REVERB, COMPRESSOR, FX ORDER/ROUTING |
| ARP | ARP MAIN, ARP PATTERN/STEPS |
| HOME | Tap for the four macro knobs on the first global page. Hold to open the Macro assignment menu. SELECT browses assignments and a tap on HOME jumps to the next macro. Hold HOME to return to global page 1, or press another parameter section button to leave. |
| SAVE | hold to edit the name and destination. K1 edits characters, K2 moves the cursor, K3 inserts spaces or backspaces. PRESETS selects the slot, OCT−/OCT+ selects the bank, and SAVE confirms an overwrite |
| GLO | Settings. SELECT switches between MIDI, Performance, About and Diagnostics. K1 selects a row and K2 edits it. SAVE writes settings. HOME exits. |
| REC | Hold with K1–K4 to arm MIDI learn. Double-tap to star or unstar one of up to 16 synth pages. Favorites scroll in SELECT order and persist with Device SAVE. |
| PLAY | CHORD MODE (below) |
**Bluetooth MIDI:** From Settings → MIDI, use K1 to highlight Bluetooth MIDI and turn K2 clockwise to open its device list. K1 selects a device, SAVE connects or disconnects through lib/btdev, and HOME returns to the MIDI row. Settings SAVE writes the settings snapshot without rewriting the selected patch slot.

Key LEDs: indicate current octave/range, held notes, chord mode state, arp steps (see 9).
Octave buttons: transpose by octave, LED feedback. Screen reader strings required for every page.

**Macro assign menu:** for each of 4 macros: list of targets (up to 8): parameter, depth (-100..+100), polarity (uni+/uni-/bi), curve. Macro value is also a mod-matrix source. Saved in the patch.

**Chord mode (PLAY):** implement from CoralFlower's behaviour: lower keys play scale notes, upper keys choose chord type with Lock mode, strum off by default, quantize/key/scale (27 scales), key LEDs lit exactly as CoralFlower lights them (read its firmware to match). In chord mode the user may open any page, edit parameters and browse presets. Pressing PLAY while on another page returns to the chord page; pressing PLAY on the chord page turns chord mode off. State survives patch changes. K4 on the Chord page selects Off, Up, Down, Alternate or Outside In. K4 on Chord Setup adjusts speed from 160 ms down to 10 ms between notes. Outside In plays low, high, then inward. Releasing a root cancels its pending notes unless Hold is active. When the patch arpeggiator is on, it receives the complete chord immediately. Glide is set in the patch.

## 8. Voice section
Patch octave (PITCH BEND, K3) shifts the synth by −5 to +5 octaves after note selection, including MIDI and arpeggiated notes. It is independent of the keybed octave buttons and leaves MIDI output pitches alone.

Polyphony 1..N (N from BUDGET.md, target 8, stretch 12-16). Voice types: POLY, MONO (last), MONO low-priority, MONO high-priority, LEGATO, UNISON-MONO, DUO/paraphonic (if cheap). Voice steal: oldest, quietest, release-first (selectable). Unison 1..7 voices per note: DETUNE, SPREAD (stereo), PHASE random, and the voice budget is shared with polyphony (show "effective voices" on screen). Portamento: time, mode (always / legato-only), types LINEAR-TIME, CONSTANT-RATE, EXPONENTIAL, STEPPED (semitone glissando), plus "glide curve". Key priority and note-stack for mono modes. Pitch bend range, mod wheel and sustain pedal handled globally.

## 9. Arpeggiator (similar to InfeKt-FM1: study its page and behaviours)
ARP PATTERN selects Custom or eight original 16-step rhythms. The preset rhythms use the patch division, gate and swing. Select Custom to play the editable steps at the patch’s Steps length.

Modes up, down, up/down, down/up, random, played-order, chord; octaves 1-4; rate (sync divisions or BPM + MIDI clock); gate; swing; step pattern (16 steps with on/accent/tie); latch; hold; transpose from keys; MIDI out of arp notes optional.
In LEGATO voice mode, a Custom TIE advances a sounding single-note arpeggio to the next pitch with overlapping note events. Repeated pitches sustain, silent ties stay silent, and CHORD and preset patterns retain ordinary ties.

## 10. Effects and distortion
**Distortion (global, stereo, after the voice sum and before F3 and the time-based FX):** TYPES light, soft, middle, hard, digital (clip + quantise), shaper (waveshaper curve select/morph), rectify (half/full), bit reduction, rate reduction, low-pass distortion, high-pass distortion; INTENSITY, BOOST (output compensation/pre-gain), MIX. Oversampling 2x for hard types only if budget allows; otherwise use anti-aliased polynomial shapers (ADAA).
**FX (global):** chorus (3-voice, rate/depth/delay), phaser (4-8 stage), ping-pong delay (time sync/free, feedback, filter, spread), reverb (small FDN or Dattorro-lite, size, damp, pre-delay, mix), compressor (threshold, ratio, attack, release, makeup, soft-knee, optional sidechain-free auto-gain). Fixed default order, user order in v2. Delay and reverb buffers live in the 336 KB pool: document the budget.

## 11. Budget and degradation rules (agent must follow)
Measure first (`BUDGET.md`). If too heavy, in this order: (1) cut default polyphony to what fits, never let the ISR overrun (xruns = fail); (2) make heavy models (FORMANT, KS, SUPERSAW, FM-coupled paths, oversampling) cost-aware and let the voice allocator count their cost; (3) F3 and distortion bypass when off (zero cost; being global they are cheap anyway, so spend the savings on voices); (4) filters: skip modulation-rate updates (update coefficients every 8-16 samples, interpolate); (5) LFO poly instances reduce to global when voices > N; (6) fewer reverb taps. A CPU meter page in GLO shows load and xruns (use `plat_cpu_pct`, `plat_xruns`). Report every cut in `DECISIONS.md`.

## 12. Patch system, banks, website
**Banks:** 4 banks, A-D (confirmed by the owner; keep the bank count a compile-time constant `NBANKS`), 128 patches each if flash permits, otherwise as many as fit; **measure store capacity** (`plat_store_*`, data area) and document it. **No factory patches in the firmware image**; an empty patch slot loads a built-in INIT. Patches arrive from the website.
**Patch format:** versioned binary, little-endian, `magic, version, name[16], flags, N x (param_id u16, value i16 or u8 packed)`; stored sparse (only non-default values) to keep it ~200-500 B; unknown ids ignored on load (forward compatible); macro assignments and mod matrix included. JSON twin for the web (`params.tsv` ids) and `.syx`/file export. CRC per patch. Whole-bank dump/restore (like fm1-base `backup`).
**Website (static, offline-capable, GPL-3.0-only except reused MPL files):**
1. **Install:** connect via WebMIDI, flash `.fwsc` with fm1-base's OTA code, rescue/restore stock instructions, backup first.
2. **Patches:** banks A-D grid, drag/drop, rename, copy/paste, import/export (.json, .syx, bank zip), send to device slot, read from device, compare, tag/rate for "testing vs publishing", published-pack export (zip with `pack.json`).
3. **Editor:** all parameters grouped like the device pages, live editing over companion `APP_PARAMS` with echo from the device, randomize/mutate, undo, A/B compare, init. Bidirectional: turning a knob on the device updates the page.
4. **Emulator:** fm1-base web emulator build of this firmware with sound for testing without the device.
5. **Guide:** generated from `params.tsv` and `words.tsv`.
Patch handling should feel like InfeKt-FM1's patch manager (study its `app.html` behaviours: bank views, backup, export) reusing code only as AGENTS.md allows.
**MIDI:** USB, TRS and BLE keyboard input (as central), MIDI learn (REC), CC map saved globally, clock in, notes out for arp optional, velocity curve in GLO.
Bluetooth Auto Connect is a global OFF/ON setting immediately below Bluetooth MIDI. When enabled it reconnects the most recent MIDI-ready controller at startup and after link loss. Manual disconnect pauses attempts until reboot or an OFF/ON toggle. The separate computer connection is independent.

## 13. Milestones (each ends with flashable build + site + <=10-line hardware test)
- **M0** fork/template from fm1-base, `fm1.toml` (own stack BLE, companion), CI building `.fwsc` + host sim + web emu, one sine voice, params.tsv pipeline, installer page. HW test: flash, sound, rescue.
- **M1** engine skeleton: voice, alloc, 3 osc (saw/sq/pulse/sine/tri), amp env, one filter (moog), host renderer, **BUDGET.md**. UI framework: pages, 4 knobs, bookmarks, screen reader.
- **M2** all osc models + SUB/NOISE/RING, unison/voice page, portamento, drift.
- **M3** filters 1-3, routings, distortion, FM/XMOD matrix.
- **M4** envelopes, 6 LFOs, mod matrix, macros, MIDI learn.
- **M5** FX chain, compressor, limiter, evolving oscillators.
- **M6** patch store (4 banks), website patch manager + live editor, backup/restore.
- **M7** chord mode, key LEDs, arpeggiator, BT keyboard, global menu, CPU page.
- **M8** performance pass (cpu2, packed RAM), voice-count tuning, polish.
- **M9** docs, licensing audit, release, factory-patch pack published separately from the firmware.
