<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Resource budget

## M0 device build

Measured from fm1-base's linker and image checks with the pinned JieLi compiler and the reference AC79 SDK files. Byte counts include the enabled platform parts, BLE and companion.

| Resource | Measured | Build limit |
| --- | ---: | ---: |
| App image | 145,220 B | 581,564 B |
| RAM code | 3,752 B | 32,768 B |
| Static data and BSS | 37,512 B | 98,304 B |
| Pool | 116,312 B | 344,064 B |
| Update loader | 13,660 B | |
| Flashable package | 616,816 B | |

The build verifies single-precision audio code, the own Bluetooth stack, and that hardware register access stays in felucca-bsp.

## M0 host audio

The simulator rendered A4 at 440.8 Hz by zero crossings with a −13.6 dBFS peak. MASTER at zero settled within one 16-bit WAV count. The pure C engine stayed finite and bounded during ten seconds of randomized block controls. An Intel Core i5-4590 run measured about 22 ns per stereo frame including block call overhead.

At MIDI notes 36, 57, 69, 96 and 120, the residual energy outside five bins on either side of the fundamental measured −101.2, −87.4, −95.0, −87.6 and −87.5 dB relative to the fundamental band. The threshold is −75 dB across a 4,096-frame Blackman-Harris FFT. This upper-bounds alias energy alongside other residuals in the tested tone.

## Hardware and later milestones

The device runs 256-frame blocks at 44.1 kHz. The owner observed 1–2% on the device CPU meter during M0 testing on an FM-1 with `B36014` flash. This is a panel reading. A cycle-counter measurement remains pending. Host timing gives a baseline for regression checks.

| Feature | Device cycles per sample | Measurement case |
| --- | --- | --- |
| M0 sine | Pending cycle measurement | A4, sustained, max MASTER |
| M1 oscillator and filter models | Host unit costs measured | Isolated device profiling remains open |
| Effects | Pending implementation | Each effect enabled alone at representative settings |
| Combined voices and headroom | M1 device results below | Coupled and isolated comparisons follow the relevant milestones |

Record peak and median cycles, the clock, block length and build commit. Measure patch-store capacity in the standard data area before setting the bank slot count. Budget reductions, if required, follow SPEC §11.

## M1 device image

Measured with the pinned build tools and the own Bluetooth stack, companion and second core enabled.

| Resource | M1 | Build limit |
| --- | ---: | ---: |
| App image | 153,728 B | 581,564 B |
| RAM code | 4,052 B | 32,768 B |
| Static data and BSS | 44,124 B | 98,304 B |
| Pool | 116,312 B | 344,064 B |
| Update loader | 13,660 B | |
| Flashable package | 616,816 B | |

## M1 DSP benchmark

Run `sh tools/test.sh` to reproduce. Intel Core i5‑4590, native C at `-O2`, median of five runs of 131,072 frames each. TSC ticks here are host reference cycles. They give a baseline for regressions and differ from FM-1 cycles.

| Unit | ns/frame | Host reference cycles/frame |
| --- | ---: | ---: |
| Sine | 5.1 | 16.8 |
| Triangle | 4.4 | 14.6 |
| Saw | 2.8 | 9.4 |
| Square | 3.7 | 12.1 |
| Pulse | 4.3 | 14.3 |
| Ladder, resonance off | 28.3 | 93.2 |
| Ladder, resonance at 75% | 50.0 | 164.8 |
| Amp sustain | 5.2 | 17.0 |
| Empty render and output limiter | 5.3 | 17.5 |
| One voice and output | 70.9 | 233.5 |
| Four voices and output | 266.2 | 876.6 |
| Eight voices and output | 527.5 | 1736.7 |

The combined host cases have saw, square and pulse active on each voice and the driven ladder at 75% resonance. They run on one host core. The device splits the voices into two four-voice lanes and merges them before the output limiter. M1 defaults to four voices. The owner verified all eight available voices in the M1 hardware run below. There is no coupled FM path or effects stage in M1.

The installer’s **Report a problem** captures `M1 T24` peak block timings by active voice count, including releases and worker synchronization. Each line starts with its first voice count and up to three consecutive peaks. At a reported `M1 CLK KHZ 360000`, multiply the peak by 15 for device-equivalent elapsed cycles per block and divide by 256 for cycles per stereo frame. The 256-frame deadline is about 139,320 ticks at 24 MHz. Also record `M1 CORE2`, `FAIL` and `XRUN`. One-core comparison builds use `FM1B_CPU2=0` with the device builder.

### Oscillator and filter checks

A 4,096-point coherent FFT measures energy off the in-band harmonic bins at frequencies nearest MIDI 36, 57, 69, 96 and 120. The highest observed residual of the five notes was −140.2 dB for sine, −28.6 dB for triangle, −19.3 dB for saw, −19.0 dB for square and −28.0 dB for pulse at 32% width. The acceptance limits are −90, −25, −17, −18 and −17 dB respectively. Aliases coinciding with harmonic bins are excluded by this metric. The 10-second randomized control test also checks amplitude, finite state, and filter bounds, and the DC step test checks the HP and BP taps.

## M1 device render measurements

Owner test on the `B36014` FM-1 running `FM-1_84100`. The hardware checklist used all three oscillators and 75% filter resonance. The diagnostic log reported 360 MHz, core 2 active, zero core failures and zero xruns.

| Held notes | Panel CPU | Peak 24 MHz ticks/block | Peak elapsed cycles/frame |
| ---: | ---: | ---: | ---: |
| 1 | 11% | 16,988 | 995 |
| 2 | 12% | 30,876 | 1,809 |
| 3 | 22% | 41,140 | 2,411 |
| 4 | 22% | 43,175 | 2,530 |
| 5 | 33% | 59,423 | 3,482 |
| 6 | 33% | 60,719 | 3,558 |
| 7 | 44% | 60,891 | 3,568 |
| 8 | 44% | 61,237 | 3,588 |

The panel readings are the owner's observations. The diagnostic peaks accumulate by active voice count over the session, including releases and worker synchronization. The eight-voice peak was 2.55 ms out of the 5.80 ms block, leaving about 56% of the deadline in this test. Eight is the highest selectable count in M1.

## M2 device image

Measured from the device build for `FM-1_84200`.

| Resource | M2 | Build limit |
| --- | ---: | ---: |
| App image | 170,224 B | 581,564 B |
| RAM code | 4,052 B | 32,768 B |
| Static data and BSS | 56,204 B | 98,304 B |
| Pool | 214,744 B | 344,064 B |

The strings use 98,304 B of pool memory, or 24 independent 2,048-sample int16 rings. The delay supports fundamentals down to about 21.6 Hz. Lower targets use the maximum delay. The two generated evolving tables total 2,048 B of static RAM. Other state is fixed-size, including the held-note stack and stereo lane buffers.

## M2 oscillator, mixer and voice costs

Native Intel Core i5‑4590, median of three runs of 131,072 frames. The model rows contain one active oscillator and one complete voice with the driven ladder, envelope and output limiter. TSC ticks are host reference cycles. They do not describe instruction timing on the FM-1.

| Case | ns/frame | Host reference cycles/frame |
| --- | ---: | ---: |
| Sine | 70.1 | 230.9 |
| Triangle | 67.6 | 222.7 |
| Saw | 62.6 | 206.2 |
| Saw blend | 72.3 | 238.1 |
| Square | 65.0 | 214.0 |
| Pulse | 66.4 | 218.7 |
| FM 2OP | 108.1 | 355.7 |
| Phase distortion | 95.2 | 313.4 |
| Fold | 90.8 | 298.9 |
| Hard sync | 89.0 | 293.1 |
| White | 65.1 | 214.3 |
| Pink | 68.9 | 226.9 |
| Pink fast | 67.3 | 221.7 |
| Brown | 65.9 | 216.9 |
| String | 75.1 | 247.3 |
| Supersaw | 94.6 | 311.6 |
| Formant | 108.1 | 356.0 |
| Evo walker | 94.1 | 309.8 |
| Evo table | 90.4 | 297.7 |
| Evo feedback | 85.1 | 280.2 |
| Sine at cap | 665.8 | 2192.0 |
| FM 2OP at cap | 674.6 | 2221.0 |
| String at cap | 199.0 | 655.3 |
| Supersaw at cap | 483.3 | 1591.3 |
| Formant at cap | 562.9 | 1853.3 |
| Stereo baseline | 85.5 | 281.4 |
| Sub pulse | 90.6 | 298.3 |
| Colored noise | 90.5 | 298.0 |
| Ring | 87.0 | 286.3 |
| Glide | 90.7 | 298.7 |
| Drift | 83.6 | 275.3 |
| Unison x3 | 240.3 | 791.2 |

The cap cases use three copies of the named oscillator in every voice, driven ladder at 75% resonance, and the model-based voice limit. This gave eight sine, four FM, two String, three Supersaw and three Formant voices on the host. The stereo cases use one voice and three active M1 oscillators, except Unison x3, which renders three voice copies. Glide recomputes the playing pitch every 16 samples and drift updates once per block.

M2 keeps four requested voices by default. The allocator charges nine points for the per-voice base plus each active model's weight of one to eight. Sub, colored noise, glide and drift add charges when enabled. There are 104 points for two render lanes, or 56 on one core. String selects the one-core lane so a second-core fallback can never replay partially written string state. A render block that crosses 78% of the interval also lowers the effective cap for subsequent blocks. The cap resets when the patch cost falls or the unit restarts.

For the hardware run, record the meter and diagnostic fields `M2 T24`, `M2 CORE2`, `M2 LIMIT` and `M2 CLK KHZ`. CORE2 reports availability, including during a one-core String patch. T24 has the same units as M1. M2 hardware results are below. Intra-oscillator FM is included in the host FM row. The cross-oscillator FM matrix follows in M3.

### M2 spectral and stress checks

The M1 coherent-bin method still covers the five base models. For the new pitched models, the table shows the maximum off-harmonic energy over five pitches nearest MIDI 36, 57, 69, 96 and 120. The stationary test uses an integer 2:1 FM ratio and zero Supersaw detune. Detuned and time-varying combinations have intentional off-harmonic energy. String tuning is checked by fractional autocorrelation at the same five notes. The noise types are checked for color and DC instead of harmonic leakage.

| Model | Worst measured residual | Threshold |
| --- | ---: | ---: |
| Saw blend | −21.5 dB | −17 dB |
| FM 2OP | −48.9 dB | −20 dB |
| Phase distortion | −51.9 dB | −18 dB |
| Fold | −15.8 dB | −10 dB |
| Hard sync | −17.3 dB | −13 dB |
| Supersaw | −19.3 dB | −16 dB |
| Formant | −139.0 dB | −65 dB |
| Evo walker | −57.8 dB | −20 dB |
| Evo table | −42.3 dB | −32 dB |
| Evo feedback | −61.8 dB | −13 dB |

The ten-second stress run covers changing oscillator models, modulation, sub, noise and ring routing while voices start and release. Outputs and filter state stayed finite and bounded. Walker, Table and Feedback are the initial evolving candidates. Their sound-quality comparison and the Spectral Drift prototype are scoped to M5.

## M2 hardware results

The owner used the B36014 FM-1 at 360 MHz with eight voices requested. The diagnostic reported core 2 available, zero failures and zero xruns.

| Active oscillators per voice | Effective voices | CPU meter |
| --- | ---: | ---: |
| 3 Supersaw | 2 | 40% |
| 3 Formant | 3 | 66% |
| 3 String | 1 | 26% |

## M2.1 costs and voice limits

Measured from the device build for `FM-1_842100`.

| Resource | M2.1 | Build limit |
| --- | ---: | ---: |
| App image | 170,368 B | 581,564 B |
| RAM code | 4,052 B | 32,768 B |
| Static data and BSS | 58,348 B | 98,304 B |
| Pool | 220,888 B | 344,064 B |

The Formant sine table uses 2,048 B of static RAM. The String rollback journal uses 6,144 B of pool memory for up to 256 samples per worker oscillator. The delay rings are unchanged.

The host rows use the same fixture and processor as the M2 table.

| Model | One oscillator in one voice, ns/frame | Three oscillators per voice at cap, ns/frame | Host reference cycles/frame at cap | Two-core cap before timing guard |
| --- | ---: | ---: | ---: | ---: |
| Supersaw | 79.6 | 577.8 | 1902.4 | 5 |
| Formant | 83.0 | 637.3 | 2098.4 | 5 |
| String | 72.6 | 389.8 | 1283.4 | 4 |

The Formant spectral residual was −96.9 dB or better across the five pitches, within the −65 dB threshold. Supersaw stayed at −19.3 dB against its −16 dB threshold. The allocator retains the 78% audio block guard and single-core budget. The host fixture measures the engine and excludes device scheduling and the rollback journal's memory copies.

### M2.1 device render measurements

The owner tested `FM-1_842100` on the B36014 FM-1 with eight voices requested. The diagnostic reported 360 MHz, core 2 active, zero core failures, zero xruns, and no crash recorded.

| Active oscillators per voice | Effective voices | CPU meter |
| --- | ---: | ---: |
| 3 Supersaw | 4 | 61% |
| 3 Formant | 5 | 76% |
| 3 String | 4 | 45% |

The session's highest recorded block took 126,688 ticks at 24 MHz with five active voices, about 5.28 ms of the 5.80 ms deadline or 7,423 elapsed cycles per stereo frame at 360 MHz. The diagnostic groups peaks by active voice count and includes release tails and worker synchronization. The CPU readings above were observed on the panel for each patch.

## M3 device image

Measured from the build for `FM-1_84300` with second-core fallback enabled.

| Resource | Bytes used | Build limit |
| --- | ---: | ---: |
| App image | 189,548 | 581,564 |
| RAM code | 4,052 | 32,768 |
| Static data and BSS | 64,716 | 98,304 |
| Pool | 299,096 | 344,064 |

The Comb delays use 73,728 pool bytes for 18 × 2,048 int16 samples, two filters per voice and two F3 channels. Scaling and interpolating the delay gives a 21.6 Hz lower tuning bound. Comb rollback adds 4,096 bytes to the existing six-KiB worker journal. Each comb and string can write at most one ring sample per audio frame. The build reserves a 4,096-byte second-core stack and reports its high-water mark in `M3 … STACK`. Pool headroom is 44,968 bytes.

## M3 native DSP measurements

Intel Core i5-4590, median of three 131,072-frame runs. Measurements include stereo rendering and the limiter. Host reference cycles are elapsed x86 TSC ticks per stereo frame. The FM-1 scheduling cost and sustained voice counts require the device run.

The F1 column measures one three-oscillator voice in SINGLE with the selected model. The F3 column adds the selected stereo model and cutoff envelope to one Moog F1 voice. Distortion and route rows also use one voice.

| Filter model | F1 ns/frame | F1 host cycles/frame | F3 ns/frame | F3 host cycles/frame |
| --- | ---: | ---: | ---: | ---: |
| Moog | 85.6 | 281.7 | 182.3 | 600.3 |
| Polyvox | 85.8 | 282.4 | 188.7 | 621.4 |
| Diode | 88.5 | 291.4 | 189.4 | 623.6 |
| Biquad | 51.6 | 169.8 | 116.1 | 382.4 |
| Sallen-Key | 57.2 | 188.3 | 135.4 | 445.7 |
| Vowel | 57.4 | 188.9 | 127.9 | 421.2 |
| Comb | 54.9 | 180.9 | 127.3 | 419.1 |

| Distortion | ns/frame | Host cycles/frame |
| --- | ---: | ---: |
| Off | 86.5 | 284.7 |
| Light | 101.4 | 333.7 |
| Soft | 99.1 | 326.4 |
| Middle | 108.9 | 358.7 |
| Hard | 107.1 | 352.5 |
| Digital | 113.7 | 374.3 |
| Shaper | 110.2 | 362.7 |
| Rectify | 104.8 | 345.0 |
| Bit reduction | 107.9 | 355.1 |
| Rate reduction | 93.5 | 307.8 |
| Low pass | 109.6 | 360.8 |
| High pass | 109.3 | 360.0 |

| Route | ns/frame | Host cycles/frame |
| --- | ---: | ---: |
| Single | 89.9 | 296.0 |
| Serial4 | 129.7 | 427.1 |
| Serial6 | 136.4 | 449.2 |
| Serial | 137.7 | 453.4 |
| Parallel | 132.2 | 435.4 |
| Blend | 128.3 | 422.4 |
| Split | 129.8 | 427.4 |
| Stereo | 125.9 | 414.5 |
| LP/HP | 131.6 | 433.3 |

The matrix fixtures render at their two-core allocator caps on one host CPU. One-core caps are the corresponding limits computed with the 56-point fallback budget. These are allocator caps before the on-device 78% audio block guard.

| Matrix fixture | Two-core cap | One-core cap | Host ns/frame at two-core cap | Host cycles/frame at two-core cap |
| --- | ---: | ---: | ---: | ---: |
| Uncoupled | 8 | 4 | 657.8 | 2165.9 |
| One FM send | 4 | 2 | 369.0 | 1214.7 |
| XMOD and feedback | 3 | 2 | 303.3 | 998.7 |
| Coupled with F2, F3, distortion | 2 | 1 | 321.7 | 1059.3 |

Matrix sends use the previous sample. The last fixture uses XMOD, feedback and noise sends, driven Moog F1 and Biquad F2 in parallel blend, stereo Hard distortion, and stereo Sallen-Key F3 with ring-driven cutoff. Muted auxiliary sources render on demand. There is no oscillator oversampling in this build. F3 and distortion skip processing when bypassed. The fallback budget and 78% timing guard remain enabled.

Use `M3 T24` for peaks by active voice count, `M3 CORE2` for worker failures and xruns, and `M3 ROUTE` for the current routing, global stages, coupling flag, and worker stack high-water mark. A 256-frame block at 44.1 kHz has a deadline of about 139,320 ticks. Multiply by 15 for elapsed device cycles at 360 MHz.

### M3 USB hardware smoke test

The owner authorized this run on the B36014 FM-1 at 360 MHz. With eight voices requested, the uncoupled three-oscillator patch settled at six effective voices. The highest block in that trial took 131,551 ticks (5.48 ms, 94% of the block deadline) at seven active voices before the timing guard reduced the limit. The coupled patch with F2, F3 and Hard distortion held two effective voices. Its two-voice peak during the trial was 104,965 ticks (4.37 ms, 75% of the deadline). These are peak block timings from the diagnostic, with the second trial starting from the first trial's cumulative counters. Core 2 remained active with zero failures and zero xruns. Live parameters were restored after the test.

## M4 build and modulation cost

Measured from `FM-1_84400`. This build used 217,072 bytes of app flash, 4,052 bytes of RAM code, 84,684 of 98,304 bytes of static RAM, and 300,376 of 344,064 bytes of pool RAM. The saved settings record has 440 parameter entries. Its maximum size with all 120 learned CCs is 2,244 bytes, within the 3,840-byte store object limit.

Native host timing uses the same Intel Core i5-4590 and TSC scale as M3. Each row is the median of three 524,288-iteration runs.

| Operation | ns/call | Host reference cycles/call |
| --- | ---: | ---: |
| Extended envelope, one sample | 23.7 | 77.9 |
| LFO, one 256-frame control block | 11.2 | 36.8 |
| Engine coefficient preparation, one patch or modulated voice | 232.2 | 764.5 |

An eight-voice uncoupled M3 fixture took 647.0 ns/frame on this M4 host build. The M3 fixture with two coupled voices and both global stages took 315.0 ns/frame. For enabled matrix or macro routes the allocator reserves 10 of 104 two-core points for global control work or 19 points for per-voice work. The corresponding one-core budgets are 50 and 45, down from 56. LFOs set to VOICE use their global instance above four active voices. The 78% render guard remains enabled. Isolated FM-1 timing and M4 sustained voice counts are pending hardware testing.

### M4 USB hardware smoke test

The owner authorized this session on the B36014 FM-1 running `FM-1_84400` at 360 MHz. The following tests requested eight voices and sent USB MIDI notes.

| Test patch | Effective voice limit | New peak logged during the trial |
| --- | ---: | --- |
| Matrix and macros bypassed | 6 | 107,105 ticks at six voices (4.46 ms) |
| Global LFO and macro routing | 4 | 113,298 ticks at five voices (4.72 ms), before the timing guard reduced the limit |
| Voice-scope LFO, velocity routing and ENV3 cutoff | 4 | 90,589 ticks at four voices (3.77 ms) across the four- and eight-note trials |

The figures are peaks from cumulative diagnostic counters grouped by active voices. They include worker synchronization and differ from the panel CPU meter. Core 2 stayed active with zero failures and zero xruns during the chord tests. All 440 live values were read back after restoration. The saved settings file matched its pre-test contents.

USB capture confirmed matrix and macro cutoff sends on a saw, with steady RMS rising from 2.2 to about 113 PCM counts. The square LFO swung between near-silence and about 110 RMS counts. Both ENV3 and ENV4 produced a rising cutoff response. With a constant matrix send scaled by Macro 1 in VIA, changing the macro from 50% to zero reduced steady RMS from 96.9 to 2.2 counts. The USB audio runs also finished with zero xruns.

The follow-up used USB audio to check AMP and FILTER ENV delay and repeat behavior, all three ENV5 gates, all eight LFO shapes, note reset, and one-beat and half-beat MIDI-clock divisions. The same capture window showed six modulation edges at one beat and eleven at half a beat. An intermediate matrix source produced distinct LINEAR, EXP and STEP outputs at about 81.1, 22.8 and 91.5 RMS PCM counts. A single macro assignment pair raised cutoff and doubled the measured fundamental from 262 to 524 Hz. MIDI channel aftertouch increased RMS from 1.7 to 95.8 counts when opening the filter. The final diagnostic still reported zero xruns and core failures. No saved mappings were changed.

## M5 build and effects cost

Measured from the `FM-1_84500` device build.

| Resource | Used | Limit |
| --- | ---: | ---: |
| App flash | 228,364 B | 581,564 B |
| RAM code | 4,052 B | 32,768 B |
| Static data and BSS | 86,400 B | 98,304 B |
| Pool | 335,192 B | 344,064 B |

The effects reserve 34,816 pool bytes. Stereo chorus uses 4,096 bytes at 22.05 kHz. Stereo delay uses 24,576 bytes at 11.025 kHz. The four reverb lines and mono pre-delay use 6,144 bytes at 11.025 kHz. Delay is capped at 550 ms including clock sync. Reverb uses four feedback lines and a 90 ms pre-delay limit. Pool headroom is 8,872 bytes. All delay lines use 16-bit samples.

Native Intel Core i5-4590, medians of three 524,288-frame stereo runs. Each row includes the test input and limiter. TSC ticks are host reference cycles.

| Effect | ns/stereo frame | Host cycles/stereo frame |
| --- | ---: | ---: |
| Limiter and fixture | 5.5 | 18.2 |
| Chorus | 34.4 | 113.4 |
| Phaser (6 stages) | 44.2 | 145.6 |
| Ping-pong delay | 23.6 | 77.7 |
| Four-line reverb | 32.0 | 105.3 |
| Linked compressor | 13.6 | 44.7 |
| Full chain | 131.9 | 434.3 |

Enabled effects reserve 6 points for chorus, 7–11 for phaser depending on stage count, 5 for delay, 7 for reverb and 4 for compression. All five with the six-stage phaser reserve 31 points. This limits the uncoupled three-oscillator fixture to five voices on two cores. The heavy coupled M3 fixture is limited to one with the full chain. These are allocator caps before the 78% render guard. The M5 USB hardware results below record peak block times and sustained limits. The diagnostic adds `M5 FX MASK` and `COST` beside the usual timing and xrun counters.

### Evolving oscillator comparison

All four rows use the same one-oscillator render path and Moog filter. Timings are medians across five pitches near MIDI notes 36, 57, 69, 96 and 120. Off-harmonic residual includes energy from the evolving modulation itself.

| Candidate | Native ns/frame | Worst residual across five pitches | Centroid range at 110 Hz |
| --- | ---: | ---: | ---: |
| Walker | 69.9 | −40.8 dB | 110 Hz |
| Morphtable | 66.9 | −33.9 dB | 345–371 Hz |
| Feedback | 61.8 | −36.4 dB | 140–141 Hz |
| Spectral Drift | 58.9 | −40.8 dB | 292–348 Hz |

Walker stayed close to the fundamental in this fixture, Feedback added a modest overtone band, and the two tables produced the most high-frequency energy. Spectral Drift moved through a wider centroid range than Morphtable. Run `sh tools/test.sh` to render the four 110 Hz clips in order to `firmware/build/host/m5-evolving-comparison.wav`. The three existing model slots stay intact. The TABLE variant adds Spectral Drift without changing existing Morphtable patches. The two shared spectral tables use 1,024 static bytes, bringing the evolving tables to 3,072 bytes. The spectral recipe interpolates toward a sine for high notes to stay within the available bandwidth.

### M5 USB hardware test

Owner-authorized test on the B36014 FM-1 at 360 MHz with eight requested voices. The diagnostic began with zero xruns. The block deadline is about 139,320 ticks at 24 MHz.

| Patch | Effective voices | Peak reported during the ramp | New xruns |
| --- | ---: | --- | ---: |
| Three oscillators with effects bypassed | 6 | 140,123 ticks at seven active voices (5.84 ms) | 1 |
| Same patch with all five effects and six-stage phaser | 4 | 135,237 ticks at five active voices (5.63 ms) | 0 |

Core 2 stayed available with zero failures and reported a 1,216-byte worker stack high-water mark. These are diagnostic peak block times. The test left the xrun counter intact.

USB stereo capture measured alternating echoes spaced by 150 ms in free mode, 250 ms with an internal 120 BPM half-beat, and about 210 ms with a 150 BPM MIDI half-beat. The larger reverb produced a longer decay and the 85 ms pre-delay shifted its onset by about 90 ms. Stereo chorus and each phaser stage count changed the output. Compression reduced steady RMS from 144.2 to 10.8 PCM counts with the tested threshold and ratio. Raising makeup increased it to 33.7 counts. MASTER muted the delay tail. Switching MORPH and SPECTRAL mid-note produced no large sample discontinuity in the capture.

M5 read the previous settings record containing 440 M4 parameter entries and one MIDI mapping entry. The saved M4 patch played with effects bypassed. All 470 live values were verified after restoration and the saved record was unchanged. SAVE and reboot of M5 effect and table values passed in the host simulator. The owner later confirmed physical SAVE and power-cycle persistence.

### M5.1 menu build

The Macro menu update built as `FM-1_845100`. App flash measured 228,636 bytes, with 86,400 bytes of static RAM and 335,192 bytes of pool RAM. This update changes panel navigation. The M5 dry polyphony measurement is recorded above.

### M5.3 hardware follow-up

On the B36014 FM-1 at 360 MHz, an eight-note dry ramp again logged one xrun at seven active voices. The peak was 139,866 ticks at 24 MHz (5.83 ms), just above the 5.80 ms deadline. The guard reduced the limit to six and the next two dry ramps added no xruns. In three full-effects ramps, the guard reduced the limit to four, with a new peak of 134,976 ticks at five active voices (5.62 ms) and zero additional xruns. The maximum worker stack reading was 1,216 bytes with zero core failures. The owner and the host simulator verified SAVE and power-cycle persistence.

On M5.3, USB audio again verified chorus, all three phaser stage counts, the three delay clock modes, reverb size and pre-delay, compression and makeup, MASTER mute, and the MORPH/SPECTRAL transition. These checks added no xruns. The device screen reader confirmed the FX bookmarks and both exits from Macro assignments. All 470 live parameters were restored, the initial Macro page was restored, and the saved settings record was byte-for-byte unchanged.

## M6 patch storage and device build

Measured for `FM-1_84600`.

| Resource | Used | Limit |
| --- | ---: | ---: |
| App flash | 236,176 B | 581,564 B |
| RAM code | 5,256 B | 32,768 B |
| Static data and BSS | 91,520 B | 98,304 B |
| Pool | 335,192 B | 344,064 B |

The bank layout occupies 64 × 4,096-byte sectors in `0x99000..0xD8FFF`. Six sectors remain assigned to the existing settings, panel calibration and Bluetooth objects. Three sectors in the standard data window remain free. The app uses fm1-base's normal data window and leaves the boot area and update staging outside the bank layout.

Each bank has two 32,768-byte copies. The platform's 32-byte commit header leaves 32,736 bytes. The bank's 264-byte header leaves 32,472 bytes for payloads. The native companion reported the same 32,736-byte room for each bank and successfully wrote and read back all 128 slots at 252 bytes each. A bank fits up to 64 patches at 500 bytes apiece or 16 patches when all 470 current parameter values are present in every patch. The website shows byte occupancy along with the logical slot count.

A full 32,520-byte bank write and readback took about 26–28 ms on the Intel Core i5-4590 host simulator. That measures protocol and in-memory flash emulation. The M6 USB follow-up below measured a small hardware transfer. Erase latency was not isolated. M6 performs bank I/O in the main loop, refuses writes while notes are held and enables fm1-base's sliced erase where supported. It introduces no bank work in the audio render.

### M6 USB hardware follow-up

The owner's B36014 unit reported 32,736 available bytes per bank. The test wrote two spare Bank B slots, interrupted the transfer after 128 bytes, reopened the USB MIDI port, and resumed at byte 128. The previous bank stayed readable until commit. Finishing the small upload and reading it back took about 0.1 seconds. The two scratch slots were verified, a deliberately bad CRC was rejected, and Bank B was restored from the backup ZIP. All saved banks and settings matched their pre-test bytes. The diagnostics reported zero xruns and zero second-core failures during these checks.

### M6.1 Gravitone image

The `FM-1_846100` build uses 294,864 bytes of app flash, 5,256 bytes of RAM code, 91,536 bytes of static RAM, and 335,192 bytes of pool RAM. The splash uses a 57,600-byte indexed raster with a small RGB565 palette and the existing panel canvas. All 57,600 pixels of the host screenshot matched the supplied logo in RGB565.

## M7 chord mode and arpeggiator

| Device build, identity `FM-1_84700` | Used | Available |
| --- | ---: | ---: |
| App image | 304,240 B | 581 KiB app slot |
| RAM code | 5,256 B | 32,768 B |
| Static RAM (.data + .bss) | 93,600 B | 98,304 B |
| Pool | 335,192 B | 344,064 B |

M7 adds 2,064 bytes of static RAM over M6.1. The 616,816-byte package includes the OTA loader. The build verifies single-precision-only code, no direct app register access, and the own Bluetooth stack.

Five Intel Core i5-4590 simulator runs fed 48 descending MIDI pitches to CHORD mode at 120 BPM, then rendered three simulated seconds. The scheduler's per-block peak was a median of 61 ticks on the 24 MHz reference timer (2.5 µs), with peaks of 53–236 ticks (2.2–9.8 µs). This includes advancing the pattern, sorting held notes and allocating voices for triggered steps, before synthesis. The current build reports `M7 ARP PEAK T24` for the same measurement on the FM-1. See the USB hardware follow-up below for device measurements.

Arp steps and gates apply on 256-frame boundaries, about 5.8 ms at 44.1 kHz. Arp tracks up to 48 input notes and its simultaneous output follows the existing DSP voice budget and watchdog guard. M7 changes no DSP budget limits. Chord buttons select one form at a time and use the platform's three visible light levels.

### M7 USB hardware follow-up

The B36014 FM-1 reported `FM-1_84700` at 360 MHz. USB MIDI channel filtering silenced the rejected channel. Sustain held the accepted note until pedal release. USB audio measured 522.79 Hz for MIDI note 60 transposed up 12 semitones and 277.04 Hz for note 60 with global tuning set to +100 cents.

At 120 BPM over USB, the arpeggiator emitted 13 note-ons and 13 matching note-offs, alternating MIDI notes 60 and 64 at a median spacing of 124.0 ms. Output stayed silent before clock arrival and after MIDI Stop.

| Arp chord fixture | Requested | Effective | Panel CPU | Xruns |
| --- | ---: | ---: | ---: | ---: |
| Three oscillators | 8 | 4 | 50% | 0 |
| Single sine oscillator | 8 | 8 | 58% | 0 |

Core 2 stayed active with zero failures. The sine fixture recorded a peak of 90,420 timer ticks (3.77 ms) for an eight-voice block and an arp scheduler peak of 3,936 ticks (164 µs). The three-oscillator run reached a load cap of four. The separate crash-history request timed out. The live render diagnostics are in [the eight-voice report](../build/gravitone-m7-usb-diagnostic-sine.txt) and [the three-oscillator report](../build/gravitone-m7-usb-diagnostic.txt).

### M7.1 Side layout and chord gestures

The `FM-1_847100` build uses 305,728 bytes of app flash, 5,256 bytes of RAM code, 93,712 bytes of static RAM and 335,192 bytes of pool. The chord gesture state and expanded note buffers add 112 bytes of static RAM over M7. The host simulator verified five-note Top voicings and seven-note Side voicings. The existing allocator still determines how many of those notes sound together. Device CPU for M7.1 is pending the hardware check.

## M8 performance pass

The profiling baseline is M7.1 at `2c0d6cb` with the same stage probes added. The runs used the Intel Core i5-4590 host simulator, requested eight voices, played the same notes by USB MIDI and took the median of five runs. The simulator calls the second render lane synchronously. Times in both lane columns identify the work assigned to each core. The USB hardware follow-up records actual M8 lane timing. A matched M7.1 device profile is still unavailable.

| Patch | Voices with two lanes, before → after | Voices in one-core fallback, before → after | Host ticks/block with two lanes, before → after |
| --- | ---: | ---: | ---: |
| Sine, single Moog | 8 → 8 | 5 → 7 | 2,716 → 1,672 |
| Triple Supersaw | 5 → 5 | 3 → 3 | 3,626 → 3,440 |
| Triple Formant | 5 → 5 | 3 → 3 | 3,564 → 3,414 |
| Triple String | 4 → 4 | 2 → 2 | 2,094 → 1,885 |
| Three saws, two FM sends, stereo F1/F2 | 3 → 3 | 1 → 1 | 1,556 → 1,327 |
| Sine with F3, distortion and reverb | 8 → 8 | 3 → 4 | 3,254 → 2,228 |

These are sounding voices after eight note-ons in the host. The M8 device retains the requested polyphony ceiling of eight and the 78% block deadline guard. The host time for an eight-note sine release dropped from 2,278 to 1,456 ticks per block over its first 200 ms. Three held sine notes dropped from 1,052 to 654 ticks per block. Heavy patch caps remain at the measured M7.1 settings for the M8 hardware check.

### Stage measurements

All figures are ticks of the host's 24 MHz reference timer. Lane and output totals are per 256-frame block. Oscillator, filter and amp figures are per sampled voice-frame and include clock-read overhead. The hot sine kernel combines oscillator, filter and amp work in a single RAM call, so it has a combined measurement.

| Patch and stage | Primary before → after | Worker before → after |
| --- | ---: | ---: |
| Sine, render lane | 1,312 → 812 | 1,353 → 822 |
| Supersaw, render lane | 2,123 → 2,033 | 1,426 → 1,368 |
| Supersaw, oscillator | 2.44 → 2.38 | 2.47 → 2.48 |
| Supersaw, filter | 1.22 → 1.02 | 1.25 → 1.03 |
| Supersaw, amp | 0.60 → 0.52 | 0.60 → 0.51 |
| Coupled saws, render lane | 992 → 864 | 493 → 424 |
| Sine RAM kernel, combined per voice-frame | 0.78 | 0.79 |

Control averaged about 2 ticks/block in the six steady fixtures. Lane setup used 2–5 ticks in M8. The dry sine output stage went from 52 to 27 ticks/block. F3, distortion, reverb and limiting together went from 616 to 550 ticks/block. The simulated join is synchronous and measures little beyond handing the worker result back.

Re-run with `python3 host/profile_m8.py firmware/build/host/gravitone_host` and add `--single-core` for the fallback. In the USB diagnostic, `M8 PERF BLOCKS` gives the sample count followed by mean ticks per block for controls, lane setup, primary render, worker render, join, output and total. `M8 PERF LANE` gives the lane number, sampled voice-frame count and total oscillator, filter and amp ticks. `M8 PERF FAST` gives the lane number, voice-frames and total ticks for the combined sine kernel. Capture **Report a problem** while holding a steady chord to sample the patch in use.

### Device build

| Resource, identity `FM-1_84800` | Bytes |
| --- | ---: |
| App image | 309,320 |
| RAM code | 6,624 |
| Static data and BSS | 93,904 |
| Pool | 335,192 |
| Packed SRAM used / available | 435,720 / 475,136 |
| Packed SRAM free | 39,416 |

The two checked RAM kernels account for 1,368 bytes. The application pack remains 616,816 bytes. The device builder verified single-precision code, register access through the BSP, and the own Bluetooth stack.

### M8 USB hardware follow-up

The B36014 FM-1 reported `FM-1_84800` at 360 MHz. The test requested eight voices for every patch. Core 2 was active with zero core failures and zero xruns throughout. The lane figures are mean ticks at 24 MHz, calculated from two diagnostic snapshots with a steady chord between them.

| Patch | Effective voices | CPU | Primary ticks/block | Worker ticks/block |
| --- | ---: | ---: | ---: | ---: |
| Sine, single Moog | 8 | 19% | 22,672 | 20,451 |
| Triple Supersaw | 2 | 44% | 58,402 | 54,434 |
| Triple Formant | 4 | 63% | 85,420 | 79,581 |
| Triple String | 4 | 54% | 72,462 | 67,464 |
| Three saws, two FM sends, stereo F1/F2 | 3 | 56% | 75,586 | 35,542 |
| Same coupled patch with F3, hard distortion and reverb | 2 | 49% | 38,823 | 36,128 |
| Return to sine after Supersaw | 8 | 19% | 22,713 | 20,451 |

Supersaw reached the runtime load cap of two in two runs. Formant reached a load cap of four. These are M8 measurements for the current test patches. The earlier hardware reports used other patches and settings. At eight sine voices, the combined sine kernel averaged about 21.0 timer ticks per voice-frame on the primary and 18.9 on the worker.

The installed build writes all seven average stage fields onto one USB diagnostic line. The transport truncates each line at 43 characters, which cut off the output and total fields under load. The per-lane counters fit. [Sine diagnostic](../build/gravitone-m8-usb-sine-repeat.txt) · [Supersaw diagnostic](../build/gravitone-m8-usb-supersaw-repeat.txt) · [Coupled FX diagnostic](../build/gravitone-m8-usb-coupled-fx.txt)

USB audio verified opposite-channel pan attenuation, the expected level change and digital silence with MASTER muted. The largest adjacent 16-bit sample change in a held-sine control sweep was 41 counts, compared with 36 on the steady tone. New short notes sounded over release tails, which settled to silence. The arp chord recording contained gated sound and clean silence after release. [Control sweep WAV](../build/gravitone-m8-usb-control-sweep.wav)

## M8.1 voice capacity and engine rate

The device build `FM-1_848100` measures 353,496 bytes of flash, 6,624 bytes of RAM code, 115,712 bytes of static data and BSS, and 279,912 bytes of pool. Packed SRAM totals 402,248 of 475,136 bytes. Free SRAM increased from 39,416 to 72,888 bytes while voice slots doubled from 8 to 16. The flashable package is 616,816 bytes.

M8.1 host figures below are sounding notes after requesting 16. The timer figures are median total ticks per 256 output frames in five runs of `host/profile_m81.py`. The host executes the worker synchronously. M8 device figures are the recorded eight-note run. M8.1 device timing, listening results and repeatable zero-xrun limits await the hardware checklist.

| Patch | M8 device voices | M8.1 host Full at 44.1 kHz, voices / ticks | Economy at 44.1 kHz, voices / ticks | Economy at 22.05 kHz, voices / ticks |
| --- | ---: | ---: | ---: | ---: |
| Sine | 8 | 16 / 3,333 | 16 / 3,268 | 16 / 1,767 |
| Three Supersaws | 2 | 5 / 3,426 | 8 / 4,610 | 16 / 4,676 |
| Three Formants | 4 | 5 / 3,456 | 5 / 2,331 | 11 / 2,681 |
| Three Strings | 4 | 4 / 1,882 | 4 / 1,950 | 8 / 2,017 |
| Coupled saws, stereo filters | 3 | 3 / 1,355 | 3 / 1,344 | 6 / 1,430 |
| Coupled saws, F3, distortion and reverb | 2 | 2 / 1,486 | 2 / 1,450 | 5 / 1,674 |

In single-core fallback, Full / half-rate Economy admitted 9 / 16 sine, 3 / 9 Supersaw, 3 / 6 Formant, 2 / 4 String, 1 / 3 coupled, and 1 / 2 coupled with effects. String requires one 4 KiB ring per enabled oscillator and Comb one per active voice filter. Three Strings plus stereo Comb use five rings per voice and fit four voices. Two additional rings are dedicated to global F3. Economy combines the two vowel controls on a single morph axis. It retains the original algorithms in Full. The 22.05 kHz voice engine has an 11.025 kHz Nyquist frequency.

A standalone host lookup loop over four million frames took a median 16.20 ns/frame for seven float-interpolated table reads, 6.85 for three float-interpolated reads, and 4.50 for three with a widened integer product. The production lookup rounds a signed difference times a 15-bit fraction before scaling to float. The stock JieLi compiler emits signed halfword loads for table reads and pairs a floating-point add with a load in the interpolation filter. No new assembly or accelerator library was needed. The original flash tables occupy 41,120 bytes. [Band-limited wavetable design](https://www.earlevel.com/main/2012/11/18/a-wavetable-oscillator-end-notes/) · [pi32v2 instruction reference](https://github.com/jvitkauskas/pi32v2-isa/blob/main/docs/ISA.md)

At MIDI pitches 36, 57, 69, 96 and 120, Economy Supersaw's off-harmonic residual measured −46.5, −45.1, −54.2, −71.5 and −85.5 dB with detune at zero. Economy Formant measured −61.8, −63.8, −79.0, −85.8 and −85.7 dB. Both pass the −28 dB test threshold. Simulated USB recordings resolved all 16 simultaneous fundamentals at both rates. Low C String pitch stayed within 1.5 Hz and the envelope timing checks agreed within 10 ms.

USB diagnostics now give mean ticks on separate `M81` lines for control, setup, primary lane, worker lane, join, output and total. They also give the sampled block count, stage counters per lane and separate attack-block and steady-block peaks. Use the panel's effective/requested display alongside actual sounding pitches and xruns when evaluating a preset.

### M8.1 USB hardware follow-up

The B36014 unit reported `FM-1_848100` with both cores enabled. All patch fixtures in the table requested 16 notes. Limits are the firmware's final effective voice caps. USB audio resolved all 16 sine fundamentals at each engine rate, including on a second Full run. Some Supersaw fundamentals were weaker than their detuned sidebands, so the table uses the allocator cap for heavy patches. Triple String behaved as a decaying pluck. A follow-up at maximum String decay resolved four pitches in Full and eight at half rate. Both cores completed the USB tests without a core failure.

| Patch | 44.1 kHz Full | 44.1 kHz Economy | 22.05 kHz Economy |
| --- | ---: | ---: | ---: |
| Sine | 16 | — | 16 (Full oscillator) |
| Triple Supersaw | 3 | 4 | 6 |
| Triple Formant | 4 | 4 | 6 |
| Triple String | 4 | 4 | 8 |
| Coupled saws, stereo filters | 3 | — | — |
| Coupled saws with F3, distortion and reverb | 2 | — | 5 (Full oscillators) |

Full-rate sine read 37% CPU on the panel, with zero added xruns on both runs. The steady interval averaged 50,203 ticks per block at Full rate and 29,630 at half rate. Primary/worker lane times were 45,310/40,418 ticks and 23,516/20,953 ticks respectively. Full-rate Formant added one xrun in each of two runs before settling at a four-voice cap. Unsafe triple Supersaw added one xrun, settled at the same cap of three as Safe Full, and showed no polyphony gain. No other listed Safe fixture added an xrun during its captured interval.

The split diagnostics returned complete output and total fields. With F3, distortion and reverb, coupled saws at 44.1 kHz averaged 27,988 output ticks and 64,064 total ticks in the measured interval. At half rate with five voices, the steady interval averaged 29,414 output ticks and 90,816 total ticks. At 120 BPM, the wet-only delay appeared at 500.0 and 501.1 ms into the recordings after a scheduled 250 ms attack. The arp emitted ten note-ons at each rate with median intervals of 124.0 and 123.5 ms. A held-sine rate switch in each direction produced a maximum adjacent sample difference of 53 counts, equal to the steady sine in that capture.

While notes were held, switching triple Formant from Full rate to half rate let the load cap recover from four to five. It held at five after the next note-on. The same rate change left triple Supersaw at three during its shorter recovery test.

The USB tests restored all 516 live parameters and verified saved settings and banks A–D byte-for-byte. [Full-rate sine diagnostics](../build/gravitone-m81-usb-sine-full.txt) · [Coupled FX diagnostics](../build/gravitone-m81-usb-coupled-fx-full.txt) · [Rate switch audio](../build/gravitone-m81-usb-rate-switch.wav)

## M8.2 parameter display

Build `FM-1_848200` uses 362,952 bytes of app flash and 402,536 bytes of packed SRAM, with 72,600 bytes free. The cached page description adds 288 bytes of static RAM relative to M8.1. The pool and RAM-code sizes remain 279,912 and 6,624 bytes. The simulated polyphony and persistence fixture used 29–30 display blits, down from 53 in the M8.1 run of the same fixture. The host test also verified that a partial knob update produces the same framebuffer as a full redraw.

For the reference page at 240 × 240, 6,261 of 57,600 pixels differ after converting both images to RGB565. Differences are concentrated in thresholded glyphs, integer alignment of fractional positions, and the CPU and battery outlines. The four column bounds, all three 12-segment bars, and the three battery cell fills match at RGB565. The FM-1 hardware refresh and readability checks are pending.

## M8.3 FM-1 primitive benchmarks

The B36014 device ran the temporary diagnostic app `FM-1_849900`, built with the same `-O2` DSP toolchain as Gravitone. The cases use 256 operations per pass and nine passes. Results include the loop, input loads and result accumulation. They are elapsed CPU-equivalent cycles from the 24 MHz timer at the measured 360 MHz clock. Audio remained active, so interrupts can inflate the peaks. The report recorded zero xruns and zero worker failures. Read the minimum and median when comparing primitives.

Reproduce with `python3 tools/build_dsp_bench.py`. Install its app-only package using classic transfer, keep the device idle for 13 seconds, and capture **Report a problem**. Pass the text report to `python3 host/report_dsp_bench.py`. The report includes the direct numeric rows and clock.

<details>
<summary>All 66 primitive measurements</summary>

| Primitive | Minimum | Median | Peak |
| --- | ---: | ---: | ---: |
| Loop and input | 12.25 | 12.30 | 17.34 |
| Multiply-add | 17.87 | 17.99 | 40.84 |
| Divide | 22.85 | 22.91 | 45.94 |
| Float/int/float | 20.62 | 22.73 | 43.42 |
| Square root | 51.86 | 68.61 | 72.89 |
| Sine baseline | 53.32 | 69.08 | 73.83 |
| Sine LUT | 36.15 | 36.27 | 156.56 |
| Pitch ratio baseline | 90.00 | 100.55 | 108.93 |
| Pitch ratio LUT | 54.02 | 54.14 | 81.50 |
| Soft saturation baseline | 30.29 | 30.35 | 30.35 |
| Cubic saturation | 39.32 | 40.43 | 54.49 |
| Cutoff coefficient baseline | 164.77 | 166.93 | 170.51 |
| Cutoff coefficient LUT | 31.05 | 31.11 | 84.14 |
| Hard clip ADAA | 60.18 | 61.29 | 72.95 |
| Hard clip 2x midpoint | 41.07 | 41.13 | 1016.78 |
| Three resonant ladders | 674.18 | 682.09 | 700.55 |
| One shared resonant ladder | 234.32 | 237.19 | 242.11 |
| Amp sustain | 59.18 | 60.12 | 70.55 |
| Output limiter | 44.77 | 45.76 | 58.07 |
| Extended envelope | 291.97 | 294.67 | 320.68 |
| LFO control update | 147.19 | 148.83 | 151.35 |
| Engine control preparation | 6442.85 | 7368.75 | 7413.57 |
| Oscillator sine | 363.46 | 375.47 | 380.98 |
| Oscillator triangle | 379.16 | 389.88 | 395.51 |
| Oscillator saw | 352.27 | 365.21 | 372.13 |
| Oscillator hybrid | 407.40 | 413.55 | 1419.26 |
| Oscillator square | 385.90 | 399.20 | 404.71 |
| Oscillator pulse | 397.62 | 399.84 | 404.94 |
| Oscillator FM | 458.85 | 462.66 | 1461.91 |
| Oscillator phase distortion | 533.79 | 544.63 | 551.84 |
| Oscillator fold | 443.55 | 446.25 | 466.76 |
| Oscillator sync | 552.95 | 556.46 | 578.09 |
| Oscillator white | 301.99 | 306.74 | 1317.54 |
| Oscillator pink | 376.05 | 386.43 | 393.28 |
| Oscillator pink fast | 331.82 | 335.92 | 351.09 |
| Oscillator brown | 327.19 | 330.00 | 344.24 |
| Oscillator String | 456.33 | 460.14 | 1481.25 |
| Oscillator Supersaw | 869.36 | 882.13 | 891.15 |
| Oscillator Formant | 589.45 | 598.83 | 605.74 |
| Oscillator Walker | 450.12 | 456.33 | 1432.15 |
| Oscillator Morph | 493.18 | 506.43 | 1495.90 |
| Oscillator Feedback | 414.84 | 421.88 | 429.73 |
| Filter Moog | 331.05 | 337.27 | 341.13 |
| Filter Polyvox | 329.59 | 331.41 | 1307.34 |
| Filter Diode | 391.82 | 400.72 | 983.67 |
| Filter Biquad | 219.61 | 232.56 | 238.18 |
| Filter Sallen-Key | 245.45 | 254.24 | 258.52 |
| Filter Vowel | 301.46 | 303.40 | 1312.79 |
| Filter Comb | 269.65 | 274.16 | 278.50 |
| Distortion Light | 192.13 | 196.70 | 205.02 |
| Distortion Soft | 183.69 | 185.57 | 189.14 |
| Distortion Middle | 240.53 | 248.73 | 1242.66 |
| Distortion Hard | 207.95 | 219.96 | 239.88 |
| Distortion Digital | 257.34 | 263.55 | 268.42 |
| Distortion Shaper | 254.30 | 255.12 | 258.81 |
| Distortion Rectify | 193.83 | 196.88 | 209.82 |
| Distortion Bits | 204.32 | 211.99 | 225.18 |
| Distortion Rate | 183.34 | 185.57 | 198.87 |
| Distortion Low pass | 260.16 | 262.91 | 1249.86 |
| Distortion High pass | 258.16 | 261.27 | 262.27 |
| Effects Chorus | 675.18 | 686.66 | 695.68 |
| Effects Phaser | 624.90 | 633.87 | 642.42 |
| Effects Delay | 418.07 | 427.32 | 1415.45 |
| Effects Reverb | 543.05 | 547.50 | 1520.27 |
| Effects Compressor | 290.92 | 293.44 | 302.81 |
| Effects All | 1725.82 | 1749.49 | 2686.29 |

</details>

The isolated shared ladder saved 444.90 median cycles per three-input frame. The cutoff lookup saved 135.82 cycles per coefficient, the pitch-ratio lookup 46.41 cycles per lookup, and the sine lookup 32.81 cycles per lookup. The cubic saturator spent 10.08 more cycles than the current rational curve. Midpoint 2× clip is a minimal cost comparison. The present ADAA integrates the clip across the full interval between adjacent samples.

### M8.3 full-audio A/B on the FM-1

Temporary comparison app `FM-1_849800` ran both variants on the same unit. Tests used 44.1 kHz, Safe, the same MIDI notes and DSP settings on either side of each comparison. The “after” settings for each accepted candidate carried into the next comparison. The table uses steady `M81 TOTAL` intervals. CPU is that elapsed time divided by the 256-frame audio deadline. Notes per CPU point uses MIDI fundamentals observed in the audio, so unison copies do not inflate the count. Both render cores remained healthy and these fixtures added zero xruns.

| Change and fixture | Sounding notes before → after | T24 ticks/block before → after | CPU | Notes per CPU point | Result |
| --- | ---: | ---: | ---: | ---: | --- |
| Shared ladder, two notes at 3× centered sine unison, 70% resonance | 2 → 2 | 24,677 → 14,816 | 17.71% → 10.63% | 0.1130 → 0.1881 | Keep |
| Cutoff LUT, resonant F1 with envelope and key tracking | 7 → 7 | 91,154 → 90,734 | 65.43% → 65.13% | 0.1070 → 0.1075 | Keep |
| exp2 LUT, saw patch with glide enabled | 8 → 8 | 79,655 → 79,213 | 57.17% → 56.86% | 0.1399 → 0.1407 | Keep |
| Sine LUT, 16 plain sine notes | 16 → 16 | 53,144 → 48,816 | 38.15% → 35.04% | 0.4194 → 0.4566 | Keep |
| Half-rate reverb, eight notes with wet mix at 70% | 8 → 8 | 36,360 → 39,867 | 26.10% → 28.62% | 0.3065 → 0.2796 | Keep existing quarter-rate reverb |

The shared-ladder repeat with all four accepted optimizations enabled measured 13,592 ticks for the same two-note chord. The measured cutoff and pitch-ratio gains were small in the whole block. The isolated gains were much larger because both operate at control rate. The shared path covers centered single-sine unison through one settled Moog filter. Spread, independent voice modulation, other filter routes and moving filter state use the existing per-copy path. The nonlinear ladder hears the average oscillator drive, so detuned unison can change timbre. Allocator caps stayed the same.

Reverb output-stage cost rose from 11,742 to 15,141 ticks when its network moved from 11.025 to 22.05 kHz. The comparison preserved delay times by doubling the ring lengths. Saturation kept its rational curve after the slower cubic primitive result. The Hard, Middle, Digital, Shaper and filtered distortion paths already use first-order ADAA. A host comparison of Hard ADAA and midpoint-only 2× clipping at five coherent pitches measured 1.5–2.5 dB less off-harmonic energy with ADAA. That comparison excludes the cost and filter response of a full oversampling implementation.

The A/B image is reproducible with `python3 tools/build_dsp_bench.py --trial`. In that temporary app, LED DIM 64 plus a bitmask selects the trial paths. Bits 1, 2, 4, 8 and 16 select shared unison, cutoff LUT, exp2 LUT, sine LUT and half-rate reverb respectively. Use live values for the trials so the comparison setting stays out of the saved settings. The USB session restored M8.2, restored all 516 live parameters and verified the saved settings and four banks byte-for-byte. [Per-case device report](../build/gravitone-dsp-bench/device-report.txt) · [Full-audio readings](../build/gravitone-dsp-bench/end-to-end.txt)

Final app `FM-1_848300` uses 370,976 bytes of flash and 402,536 bytes of packed SRAM. The build measured 6,552 bytes of RAM code, 116,064 bytes of static data and BSS, and 279,912 bytes of pool. Free packed SRAM is 72,600 bytes. The isolated benchmark and A/B controls are excluded from that image.

## M8.4 bounded ladder solve

The B36014 FM-1 ran an A/B image with M8.3 DSP selected for each baseline and one candidate enabled at a time. Each pair used Safe at 44.1 kHz with the same eight input notes and patch settings. The table gives the median of three steady intervals at the 24 MHz timer. The CPU fraction uses the 256-frame audio deadline. Notes were counted from the USB audio fundamentals. All Safe trials added zero xruns and zero core failures.

| Fixture and candidate | Sounding notes | Primary / worker ticks before → after | Total ticks before → after | Notes per CPU point before → after | Result |
| --- | ---: | ---: | ---: | ---: | --- |
| Triple Economy Supersaw, waveform animation | 4 | 82,210 / 76,084 → 81,735 / 75,682 | 85,367 → 84,980 | 0.0653 → 0.0656 | 0.5% faster, hold |
| Resonant ladder, cutoff 47, resonance 75, drive 50 | 8 | 26,678 / 24,104 → 23,100 / 20,867 | 30,350 → 26,730 | 0.3672 → 0.4170 | 11.9% faster, keep |
| Resonant ladder, cutoff 87, resonance 75, drive 50 | 8 | 26,340 / 23,717 → 26,289 / 23,713 | 30,019 → 29,866 | 0.3713 → 0.3732 | Wide-cutoff control, exact solve |
| Three coupled sines, phase-only send loop | 3 | 77,466 / 36,365 → 75,774 / 35,603 | 80,304 → 78,631 | 0.0520 → 0.0532 | 2.1% faster, hold |
| Same coupled patch, two sends per iteration | 3 | 77,466 / 36,365 → 74,618 / 35,047 | 80,304 → 77,468 | 0.0520 → 0.0540 | 3.5% faster, hold |

The renderer recorded session-wide peaks of 129,413 ticks on attack and 90,638 on steady blocks. Those counters are cumulative across the comparisons. The largest steady-interval averages among the three low-cutoff ladder repeats were 30,384 and 26,867 ticks. The trial build used 402,572 of 475,136 bytes packed SRAM and had 72,564 bytes free.

For normalized feedback gain `a`, clip coefficient `c`, and `q = abs(x)*c`, the shortcut uses `x/(1+q+a)`. The absolute error against the quadratic solution is bounded by `4*a/(27*c)`. The release requires `a <= c*0.000060` to leave a rounding margin. Larger feedback gains use the existing square-root solve. A host sweep compares the implementation both sides of the threshold, including all four applicable clip coefficients. This is a shortcut for the current ladder equation inspired by explicit nonlinear ladder research. [D’Angelo and Välimäki](https://research.spa.aalto.fi/publications/papers/ieee-taslp-2014-moog/)

The waveform animation trial used a carrier and complementary phase-offset taps, and changed the fundamental levels in the USB capture. It skipped coupled oscillators. The existing Economy Supersaw met a similar block time with the same four sounding notes. The compiler emitted arithmetic/load pairs in the device build, and two-send unrolling remained below the 5% retention threshold. [Waveform animation paper](https://www.dafx14.fau.de/papers/dafx14_joseph_timoney_examining_the_oscillator_.pdf) · [pi32v2 reference](https://github.com/jvitkauskas/pi32v2-isa/blob/main/docs/ISA.md)

Rebuild the comparison image with `python3 tools/build_dsp_bench.py --m84`. In the comparison app, LED DIM 64 selects the M8.3 DSP baseline. Add 1 for animation, 2 for the ladder shortcut, 4 for the phase-only send loop, and 8 alongside 4 for two-way unrolling. Set Safe explicitly for DSP comparisons. The temporary image booted in Unsafe over the installed M8.3 settings. In a separate Unsafe Full triple-Supersaw ramp, the load guard reduced its cap from 16 to 3 with zero added xruns. [USB measurements](../build/gravitone-m84/measurements.txt)

Final build `FM-1_848400` uses 371,052 bytes of app flash and 402,536 bytes of packed SRAM, with 72,600 bytes free. RAM code uses 6,564 bytes, static data and BSS use 116,048 bytes, and the pool uses 279,912 bytes.

## M8.5 FM render profiling and capacity

Measured on the B36014 FM-1 with both cores, Full quality, a 44.1 kHz engine, and 256-frame blocks. The 24 MHz timer gives a block deadline of 139,320 ticks. The fixture sets the patch request and global ceiling to 16, starts with the init patch, keeps effects off, and sends successive MIDI notes starting at 53. The capacity tests use Unsafe. The Safe allocator comparison is listed separately.

The installer report now exposes the following cumulative measurements. Lane 0 is the main core and lane 1 is the worker. Divide ticks by count, or subtract two snapshots within the same counter window before dividing. The profiler samples one block in 32 and resets after 256 sampled blocks. Read overhead is included. A full render budget comes from `M81 TOTAL`.

| Report row | What one count represents |
| --- | --- |
| `M85 U lane ticks count` | One uncoupled voice block, including voice setup. A shared-filter group contributes its number of rendered copies. |
| `M85 C lane dest src ticks count` | One phase-modulation cell evaluation in a sampled voice frame. |
| `M85 X lane dest src ticks count` | One XMOD cell evaluation in a sampled voice frame. |
| `M85 F lane filter ticks count` | One filter-FM coefficient update for that voice. |
| `M85 NOTES n COPIES v` | Distinct sounding note groups and active copies in the last sampled block, excluding release tails. |

Source IDs follow the filter-FM source order, from OSC1 = 1 through RING = 8. Oscillator destinations and voice filters are numbered from 1. The cell rows time the source read and accumulation. Oscillator rendering, exponent/scaling and feedback history writes sit outside the cell timer. The filter FM row covers cutoff modulation and retuning. It excludes the regular audio-rate filter processing.

Baseline snapshots measured 5,248 main and 4,767 worker ticks per uncoupled voice block. The six phase-only cells took 4.79–4.90 ticks per visit on the main lane and 4.76–4.84 on the worker. In the mixed six-cell patch the PM cells took 4.79–7.36 and 4.74–4.84 ticks, respectively. The XMOD cells took 4.81–7.41 and 4.81–4.89 ticks. The dual-filter patch took 37.47/31.95 ticks per F1/F2 update on the main lane and 28.80/26.17 on the worker. The unison PM cell took 4.81 and 4.77 ticks. These are baseline diagnostic image measurements.

### Candidate comparisons in evaluation order

Whole-block ticks are steady-interval medians of matched trials with detailed cell and filter timers disabled. Voices per 100% CPU is `139320 × sounding copies / whole-block ticks`. This normalizes throughput for comparison. The capacity test below checks whether additional voices fit. An odd copy count can load one core more than the other.

| Candidate and workload | Copies before → trial | Block ticks before → trial | Voices per 100% CPU before → trial |
| --- | ---: | ---: | ---: |
| Integer PM, six PM cells | 4 → 4 | 96,000 → 64,759 | 5.80 → 8.61 |
| Integer PM, seven-copy unison request | 6 → 7 | 95,514 → 105,229 | 8.75 → 9.27 |
| First-order XMOD with sine-specific rendering, three PM and three XMOD cells | 4 → 4 | 115,226 → 76,788 | 4.84 → 7.26 |
| Fast sine XMOD with the existing cubic curve, same mixed patch | 4 → 4 | 76,584 first-order → 76,756 cubic | 7.28 → 7.26 |
| Direct pole lookup with linear interpolation, F1 and F2 FM | 4 → 4 | 61,573 → 61,374 | 9.05 → 9.08 |
| Active-source mask writes, six PM cells | 4 → 4 | 96,126 → 97,428 | 5.80 → 5.72 |
| Active-source mask writes, mixed cells | 4 → 4 | 115,082 → 116,390 | 4.84 → 4.79 |
| Active-source mask writes, F1 and F2 FM | 4 → 4 | 61,718 → 62,235 | 9.03 → 8.95 |
| Active-source mask writes, unison | 6 → 6 | 95,739 → 96,012 | 8.73 → 8.71 |
| Per-voice pitch taper plus one-pole source smoothing, six PM cells | 4 → 4 | 96,272 → 98,300 | 5.79 → 5.67 |
| Per-voice pitch taper plus one-pole source smoothing, unison | 6 → 6 | 95,800 → 96,955 | 8.73 → 8.62 |
| Lane-local shared muted sine modulator, unison | 6 → 6 | 95,966 → 96,110 | 8.71 → 8.70 |
| Cell-weighted scheduling and allocation, mixed cells | 4 → 4 | 115,322 → 115,560 | 4.83 → 4.82 |
| Cell-weighted scheduling and allocation, F1 and F2 FM | 4 → 4 | 61,693 → 61,854 | 9.03 → 9.01 |
| Cell-weighted scheduling and allocation, unison | 6 → 6 | 95,904 → 96,486 | 8.72 → 8.66 |

The fast sine XMOD path skips generic oscillator preparation at audio rate. In three repeated head-to-head pairs the first-order curve and the existing cubic curve differed by 0.2% in median block time. The first-order curve changed the recorded spectrum, so the release keeps the cubic curve and the faster sine-specific rendering. The existing compact send lists already exclude inactive cells. The alternate mask trial optimized sample-history writes only. The fixed evaluation order and one-sample feedback were already in place. The experimental cost weights kept the Safe allocation limits at 2 mixed-cell voices, 3 dual-filter voices and 5 unison copies. The filter pole lookup's 0.3% difference was within run-to-run variation. The smoothed modulator changed the balance of feedback harmonics, and sharing the modulator changed the unison beating. Those trials and the mask and cost-weight trials were dropped.

The stress patches used these overrides from init, with patch level 16 and no modulation macros or effects.

- **Six cross cells** uses three sines at 75% level, all non-diagonal cells at +60%, and diagonal cells off. It was tested with all phase sends and with OSC2 → OSC1, OSC3 → OSC2 and OSC1 → OSC3 set to XMOD.
- **Dual filter FM** uses the single init sine, serial Moog filters, cutoffs 43% and 55%, resonance 55% and 52%, and OSC1 cutoff modulation of +80% and −80%.
- **Seven-copy unison with FM** uses 54% detune, 68% pan spread, the init unison phase setting, and a muted OSC2 sine driving OSC1 phase at +67%.

The generated 2,048-point sine table is original. A host FFT comparison against analytic PM, at five coherent pitches near MIDI 36, 57, 69, 96 and 120, measured −120.6 dB residual energy at each pitch. This measures approximation error including any extra folded energy from the lookup and phase conversion. Extreme feedback and high-index FM can introduce aliasing separately from the table approximation. A 10-second host render with randomized oscillator sends, filter FM, model changes and parameter changes passed the finite-state and output bounds checks.

The M8.5 package is 616,816 B. The packed device build reports a 381,220 B app image, 6,564 B of RAM code, 116,896 B of static data and BSS, and a 279,912 B pool. It uses 403,384 B of 475,136 B of SRAM. The reference M8.4 app measured 371,052 B and 402,536 B of SRAM with the same pool and RAM code. The device build passed the single-precision, Bluetooth stack and register-access checks.

### Zero-xrun hardware capacity

The A/B control uses the existing algorithms in the diagnostic image. The release measurements use the finished `FM-1_848500` with its sampled counters enabled. Voice count is the number of sounding notes, with the number of allocated copies shown separately for unison. A higher request that trimmed the group or added xruns did not pass.

| Stress patch | Diagnostic baseline | M8.5 release | Release ticks/block at that count | Share of deadline |
| --- | ---: | ---: | ---: | ---: |
| Six cross cells, all PM | 4 notes | 8 notes | 105,026 | 75% |
| Six cross cells, three PM and three XMOD | 4 notes | 8 notes | 120,752 | 87% |
| Filter FM on both filters | 8 notes | 8 notes | 109,879 | 79% |
| Unison with PM, seven copies requested | 1 note, 6 copies | 1 note, 7 copies | 93,731 | 67% |

The next step above eight trimmed to eight on all three polyphonic cases. The mixed and dual-filter overload trials each added an xrun. A second seven-copy unison note triggered overload and left ten total copies across two notes after backoff. The two-note bipolar filter-FM sweep reached both −100% and +100% with zero new xruns or worker failures. The saved bank byte comparisons and all 516 live parameter checks passed after restoring the original firmware.

Integer-phase PM changes phase rounding and sine interpolation, so strong feedback can sound slightly different. The fast XMOD path preserves the cubic pitch curve and matches the generic sine renderer in the host regression test. All tables and implementation code for this change are original.

## M8.6 RAM render kernels

The B36014 FM-1 ran the M8.5 stress patches with two cores at 360 MHz, Full quality, 44.1 kHz and 256-frame blocks. Tests used Unsafe, a patch polyphony request of 16 and a global ceiling of 16. The A/B image selected one candidate at a time and used the M8.5 renderer as its control. Each capacity point used consecutive MIDI pitches starting at 53. Both steady snapshots had to show every requested note and copy, with zero new xruns or worker failures.

### A/B in implementation order

| Candidate and patch | Control → candidate, same-load block ticks at 24 MHz | Zero-xrun capacity in the A/B image | Decision |
| --- | ---: | --- | --- |
| Fused RAM PM, six PM cells, 8 notes | 107,555 → 36,292 | 8 → 16 notes | Kept |
| Fused RAM PM, 7-copy unison, 1 note | 93,518 → 31,280 | 1 → 2 complete seven-copy notes | Kept |
| Standalone integer chain in coupled_oscillator, six PM cells, 8 notes | 107,555 → 94,689 | 8 → 10 notes | Dropped after the fused kernel reached the 16-slot ceiling |
| Standalone integer chain, 7-copy unison, 1 note | 93,518 → 91,060 | 1 → 1 complete note | Dropped |
| Single-Moog RAM loop, six mixed PM/XMOD cells, 8 notes | 123,055 → 55,110 | 8 → 16 notes | Kept |
| Serial dual-Moog RAM loop, F1 and F2 FM, 8 notes | 109,004 → 48,091 | 8 → 16 notes | Kept |

The fused PM loop splits into all six cross sends and a single OSC2 → OSC1 send. It uses unsigned 32-bit phase, an original 2,048-point sine table quantized to signed 16-bit SRAM at init, integer interpolation, and tapered send depths calculated once per voice block. All destinations read the previous sample. The mixed loop selects one PM and one XMOD source per destination at block entry, and the dual-Moog loop updates the two cutoffs every 16 frames. The specialized cases use settled sines, simple amp envelopes and the matching filter routing. Other patches and voices that are gliding, changing wave models, carrying steal tails or sliding static filter coefficients use the general renderer. In diagnostic logs, RAM-kernel elapsed ticks and frames contribute to `M8 PERF FAST`. The per-cell and filter-update timers in `M85` measure the general route.

The fixed-point PM render can change deep feedback tone and unison beating. The low-index analytic PM table residual measured −93.7 dB at all five coherent test pitches, against a threshold of −85 dB. The standalone integer chain also quantizes PM. The mixed and dual-Moog RAM variants matched the general-rendered samples in ten-second host regressions including release. Those variants use the same cubic XMOD curve, sine lookup, filter coefficient law and modulation cadence.

### Attack blocks by component

The A/B image tagged blocks that allocated at least one new voice. It captured eight single-note attacks for each polyphonic patch and one seven-copy attack for unison. Values are mean 24 MHz ticks per tagged block. MIDI is part of Control. The worker overlaps primary rendering, so its ticks are shown separately. Detailed render timers were disabled during these measurements.

| Patch | MIDI | Control | Lane setup | Primary | Worker | Join | Output | Total |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Six PM cells, control → RAM | 1,461 → 1,289 | 2,406 → 2,133 | 637 → 641 | 65,908 → 21,674 | 49,130 → 15,940 | 247 → 284 | 1,953 → 1,858 | 71,187 → 26,629 |
| Mixed PM/XMOD, control → RAM | 1,526 → 1,322 | 2,537 → 2,151 | 644 → 559 | 75,762 → 33,257 | 56,670 → 24,419 | 252 → 250 | 1,996 → 1,946 | 81,244 → 38,200 |
| Dual filter FM, control → RAM | 1,611 → 1,216 | 2,509 → 2,006 | 612 → 600 | 67,450 → 28,798 | 50,635 → 20,962 | 266 → 265 | 2,001 → 1,887 | 72,906 → 33,592 |
| Seven-copy FM unison, control → RAM | 3,439 → 3,761 | 4,325 → 4,465 | 956 → 1,001 | 100,224 → 32,953 | 70,734 → 22,772 | 382 → 421 | 2,118 → 2,016 | 108,130 → 40,981 |

The release uses 7,472 B of app RAM code and 12,728 B of total RAM code, below the 32,768 B target. Static data and BSS total 121,012 B, including the 4,098 B PM table. The pool is 279,912 B. The packed linker reports 413,660 B of 475,136 B SRAM used. The device build checks the RAM call graph, single-precision code, hardware access and the 388,776 B flash image. The firmware package is 616,816 B.

### Release capacity

The finished FM-1_848600 build repeated every capacity point twice with zero new xruns or worker failures. The tick values are the mean of the two steady intervals. The deadline is 139,320 ticks.

| Patch | M8.5 maximum | M8.6 maximum | M8.6 ticks per block at that load | Share of deadline |
| --- | ---: | ---: | ---: | ---: |
| Six cross cells, all PM | 8 notes | 16 notes | 68,071 | 49% |
| Six cross cells, mixed PM/XMOD | 8 notes | 16 notes | 107,445 | 77% |
| Filter FM on both filters | 8 notes | 16 notes | 91,774 | 66% |
| Seven-copy unison with PM | 1 note, 7 copies | 2 notes, 14 copies | 52,390 | 38% |

Sixteen is the engine's slot ceiling. All three full-polyphony patches reached it, and two seven-copy groups fit within it.

## M8.7 wider voice lanes and XMOD

All device tests below used the B36014 FM-1, both cores, 44.1 kHz Full and Unsafe. The M8.6 stress patch definitions are unchanged. The 24- and 32-slot hardware trials used one 32-slot image with the active patch request and ceiling set to the stated value. A separate 24-slot build measured static memory. The six-cell patches count individual sounding notes. Unison requires all seven copies per counted note.

### Slot and rollback costs

| Build | Static data/BSS | Delay and FX pool | Total RAM code | Total SRAM used |
| --- | ---: | ---: | ---: | ---: |
| M8.6, 16 slots | 121,012 B | 279,912 B | 12,728 B | 413,660 B |
| M8.7 size check, 24 slots | 141,428 B | 271,720 B | 12,716 B | 425,868 B |
| M8.7 A/B, 32 slots | 163,296 B | 271,720 B | 15,200 B | 450,216 B |
| M8.7 release, 32 slots | 162,092 B | 271,720 B | 13,680 B | 447,492 B |

The packed device provides 475,136 B SRAM. The release leaves 27,644 B free and uses 8,424 B of app RAM code. The old rollback layout reserved five 512 B windows per worker voice. It would require 40,960 B at 32 slots. A checkpoint now reserves one window for each of the 24 pool rings, or 12,288 B. Delay ownership and the 24-ring capacity still apply. The two lane arrays scale to 16 voices each, and a full-width mask uses all 32 bits without a shift by 32. The MIDI held-note tables already have room for 64. Panel, companion and web ranges use the generated parameter table. Existing patch and global values keep the same numerical meanings.

### Ceiling A/B before the DSP candidates

| Ceiling | Dense PM | Mixed PM/XMOD | Seven-copy unison |
| --- | --- | --- | --- |
| 24 | 24 notes, zero xruns | 24 requested, trimmed to 15, one xrun | 3 notes, 21 copies, zero xruns |
| 32 | 32 requested, trimmed to 28, one xrun | 32 requested, trimmed to 14, five xruns | 4 notes, 28 copies, zero xruns |

The floating-phase mixed kernel held 18 notes at 119,354 ticks per block with zero xruns in a separate clean run. The audio deadline and measured-load backoff still govern the higher ceiling.

### Kernel and steal A/B

| Case | Control | Candidate |
| --- | --- | --- |
| Mixed PM/XMOD sustain | 18 notes, 119,354 ticks | 22 notes, 119,601 ticks, zero xruns. At 23 requested it trimmed to 22. |
| Dense PM, request 26, six replacements | 24 notes after backoff, zero xruns | 26 held, zero xruns |
| Mixed matrix, request 18, six replacements | 16 held after backoff, eight xruns | 18 held, zero xruns |
| Unison, request four complete groups, six replacements | Four notes with 26 copies after backoff, four xruns | Four full groups with 28 copies, zero xruns |

The XMOD candidate keeps the cubic pitch factor and uses a 32-bit phase accumulator with the existing int16 SRAM sine table. Quantized feedback and phase rounding can change strong mixed-PM/XMOD tones. Steal tails follow the former decay and panning. During the tail the new note can start in the fixed-point kernel, which can change the transient compared with an attack from the general renderer. The dual-filter floating-point regression matched the general renderer, including injected steal tails and release.

### Stored patch coverage

The diagnostic sampled every 32nd block. One count is one voice dispatched to a kernel or to the general renderer. Shared kernels count every participating copy. The installed bank inventory contained 19 nonempty slots, and each was tested by applying its stored parameters with four held MIDI pitches. Counts are interval deltas, so a smaller denominator can reflect load backoff or the sample window. The release reports `M87 KERNEL … GENERAL …` and `M87 SLOT` for the active preset. Recalling a slot clears its counters. The regular 256-sample diagnostic rollover also clears them.

| Slot | Patch | Kernel | General |
| --- | --- | ---: | ---: |
| A001 | SATCH | 0 | 16 |
| B001 | WATCH | 0 | 16 |
| C001 | WATCH | 0 | 16 |
| D001 | Pure Sine | 16 | 0 |
| D002 | Soft Triangle | 0 | 16 |
| D003 | Hollow Pulse | 0 | 16 |
| D004 | Copper Pluck | 0 | 16 |
| D005 | Twin Brass | 0 | 16 |
| D006 | Glass Bell | 0 | 16 |
| D007 | Cedar Keys | 0 | 16 |
| D008 | Orbit Pulse | 0 | 16 |
| D009 | Wide Aurora | 0 | 19 |
| D010 | Vowel Drift | 0 | 16 |
| D011 | Stereo Ember | 0 | 16 |
| D012 | Magnet Keys | 0 | 16 |
| D013 | Skip Circuit | 0 | 4 |
| D014 | Tidal Machine | 0 | 8 |
| D015 | Saw Citadel | 0 | 8 |
| D016 | Gravity Engine | 0 | 9 |

Fuse single-oscillator Moog patches next. Start with single-sine Moog patches that use keyfollow. A001–C001 all set keyfollow to 37%, which excludes the static sine kernel. Preserve the existing cutoff updates and smoothing. Then test triangle, pulse and saw with their existing anti-aliasing. That covers A001–C001 and D002–D004 by topology. Next test a stereo F1/F2 loop for the recurring two-filter routing in D011 and D013–D016, starting with one measured filter-model pair. Keep string, evolving, and multiformant paths in the general renderer until isolated profiles identify the dominant cost.

### Output effects and CPU2 prototype

At 12 dense PM notes, measured output ticks per 256-frame block were 1,760 dry, 17,370 with F3 alone, 10,187 with hard distortion alone, 10,977 with reverb alone, and 30,611 with all three. The all-on fixture used F3 cutoff 67%, resonance 45%, drive 20%, hard distortion intensity 55% and mix 60%, and reverb mix 36% and size 62%.

The prototype ran the previous block's complete effects path on core 2 while the primary began the next block's setup. It joined before MIDI or either voice lane reused output state and mix buffers. The deferred output added 256 frames, approximately 5.8 ms, of latency. At 20 sustained dense notes, measured total block time was 116,730 ticks inline and 115,013 pipelined. Both versions sustained 20 notes without xruns and overloaded at 22. The prototype was dropped.

### Release hardware results

The finished FM-1_848700 package sustained the following counts with zero new xruns or worker failures. The first three capacities were repeated. The uncoupled case verifies use of all 32 slots. The 139,320-tick block deadline gives the load percentages.

| Patch | M8.6 clean capacity | M8.7 clean capacity | M8.7 ticks per block |
| --- | --- | --- | ---: |
| Six cross cells, all PM | 16 notes | 28 notes | 120,896 |
| Six cross cells, mixed PM/XMOD | 16 notes | 22 notes | 119,296 |
| Seven-copy PM unison | 2 notes, 14 copies | 4 notes, 28 copies | 104,704 |
| Uncoupled sine | 16-slot ceiling | 32 notes | 91,697 |

The release also passed six replacements at 26 PM notes, 18 mixed notes and four full unison notes. A 29-note dense request and a 23-note mixed request trimmed to their measured limits with zero xruns. The packed build passed its RAM call graph, single-precision and hardware access checks. The flash image is 389,552 B. The update package is 616,816 B.

## M8.8 stored patch render profiling

The B36014 FM-1 ran at 360 MHz on both cores, with a 44.1 kHz Full engine, 256-frame blocks, Unsafe and a 32-slot ceiling. The audio deadline is 139,320 ticks on the 24 MHz timer. MIDI pitches were consecutive from 53, and each stored patch was loaded with its sound, effects, unison and arpeggiator settings. Only the voice request and global ceiling were raised. Each row reports steady block ticks, sounding notes (copies where different), and new xruns. A separate clean request confirmed the rightmost column when an overload or trim obscured it. The clean count is the highest tested in this table, up to 16. Skip Circuit uses a gated arpeggiator, so the snapshots measure the active arp voice count rather than held chord polyphony.

| Stored slot | Topology | 8 requested, ticks / notes / xruns | 16 requested, ticks / notes / xruns | Confirmed clean notes |
| --- | --- | ---: | ---: | ---: |
| A001 SATCH | Sine · Single Moog, sub, noise, ring, key, filter env, 3 cells PM, delay | 96,439 / 6 / 0 | 96,342 / 6 / 0 | 6 |
| B001 WATCH | Sine · Single Moog, sub, noise, ring, key, filter env, 3 cells PM, delay | 96,690 / 6 / 0 | 96,740 / 6 / 0 | 6 |
| C001 WATCH | Sine · Single Moog, sub, noise, ring, key, filter env, 3 cells PM, delay | 96,100 / 6 / 0 | 96,554 / 6 / 0 | 6 |
| D001 Pure Sine | Sine · Single Moog | 25,597 / 8 / 0 | 47,310 / 16 / 0 | 16 |
| D002 Soft Triangle | Tri · Single Moog | 82,113 / 8 / 0 | 101,690 / 10 / 0 | 10 |
| D003 Hollow Pulse | Pulse · Single Moog, sub | 97,600 / 8 / 0 | 97,622 / 8 / 0 | 8 |
| D004 Copper Pluck | Saw · Single Moog, key, filter env | 89,231 / 8 / 0 | 110,309 / 10 / 1 | 10 |
| D005 Twin Brass | Saw/Saw Blend · Single Moog, filter env | 92,466 / 6 / 0 | 92,726 / 6 / 0 | 6 |
| D006 Glass Bell | Fm 2Op/Sine · Single Moog, key, reverb | 109,733 / 6 / 1 | 109,161 / 6 / 1 | 6 |
| D007 Cedar Keys | String/Tri · Single Moog, noise, key, delay | 115,052 / 6 / 1 | 114,287 / 6 / 1 | 6 |
| D008 Orbit Pulse | Pulse/Tri · Single Moog, sub, ring, chorus | 117,107 / 6 / 1 | 116,292 / 6 / 1 | 6 |
| D009 Wide Aurora | Saw Blend/Tri/Sine · Single Moog, unison 2, chorus/reverb | 98,537 / 2 (4) / 2 | 102,953 / 2 (4) / 1 | 2 |
| D010 Vowel Drift | Formant/Tri/Saw Blend · Stereo Formant/Biquad, noise, ring, chorus/delay | 118,087 / 4 / 1 | 119,039 / 4 / 1 | 4 |
| D011 Stereo Ember | Saw/Pulse/Fold · Stereo Sallen-Key/Biquad, filter env, dist/phaser/reverb | 113,828 / 4 / 1 | 112,336 / 4 / 1 | 4 |
| D012 Magnet Keys | Sine/Tri/Sine · Serial4 Moog/Biquad, filter env, 2 cells PM, chorus/delay/reverb | 112,182 / 4 / 1 | 112,408 / 4 / 1 | 4 |
| D013 Skip Circuit | Phase Dist/Pulse/Tri · Stereo Moog/Biquad, filter env, arp, delay/reverb | 68,861 / 0 / 0 | 68,723 / 1 / 0 | gated by arp |
| D014 Tidal Machine | Evo Table/Formant/Tri · Para Mix Sallen-Key/Biquad, filter env, chorus/phaser/delay/reverb | 90,065 / 2 / 1 | 90,474 / 2 / 1 | 2 |
| D015 Saw Citadel | Supersaw/Supersaw/Supersaw · Stereo Moog/Biquad, filter env, F3/dist/chorus/delay/reverb/comp | 118,248 / 2 / 1 | 118,600 / 2 / 1 | 2 |
| D016 Gravity Engine | Fm 2Op/Phase Dist/Fold · Stereo Diode/Biquad, sub, ring, filter env, 3 cells incl. XMOD, F2 FM, F3/dist/phaser/delay/reverb/comp | 114,810 / 2 / 1 | 115,390 / 2 / 1 | 2 |

### RAM kernel selection

The score is the number of covered stored patches multiplied by their mean ticks saved at matched sounding loads. The match load varies by patch because the baseline must first sustain it cleanly. The isolated keyfollow fixture is reported separately from the stored-patch ranking.

| Rank | Candidate and matched note loads | Covered patches | Score, ticks | Clean capacity change in the A/B tests |
| --- | --- | ---: | ---: | --- |
| 1 | Single Moog carriers, eight notes each | D002, D003, D004 | 146,650 | 10 → 16, 8 → 16, 10 → 16 |
| 2 | Two- and three-oscillator Moog stacks, six, six and two notes | D005, D008, D009 | 105,474 | 6 → 14, 6 → 10, 2 → 4 |
| 3 | Sparse sine PM with single Moog, six notes each | A001, B001, C001 | 74,865 | 6 → 8 on each |
| 4 | Stereo F1/F2 with basic carriers and Fold, four notes | D011 | 35,603 | 4 → 8 |
| — | Stereo F1/F2 with three Full supersaws, two notes | D015 | 25,551 | 2 → 2, dropped |
| — | Isolated sine Moog, keyfollow 37% and filter envelope 56%, eight notes | Controlled fixture | 47,757 | Kept 24 clean notes. A 32-note request settled at 28. The control trimmed the 16-note request to 11 with an xrun. |

All retained kernels preserve the 16-sample cutoff update cadence. Dispatch selects the mono, stereo, basic-wave stack or sparse all-sine PM path from block-invariant routing, models, and envelope flags. The sparse PM path includes both muted modulators, sub, noise and ring on A001–C001. The compiler links the eligible general-loop specializations into checked RAM. Unsupported models, extended envelopes, glide, model fades and other coupled routes continue through the general fallback. The platform requires a closed RAM call graph. Wholesale relocation would also need its model, modulation and filter callees. The retained hot paths already use 30,924 B of the 32,768 B code budget.

### F3, distortion and the join

In the dynamic Moog F3 fixture, one coefficient calculation served both channels every 16 frames. The baseline measured 16 updates per block at 48.65 ticks per update and 512 square-root calls per block at 8.66 ticks per call, with timer overhead included. Two Newton iterations instead of three measured 7.80 ticks per root. Channel-specific ladder histories remain separate.

The all-on fixture used dense sine PM, dynamic Moog F3, hard distortion and reverb. At 12 notes, output timings are measured at matched load. The count column is the highest complete, zero-xrun request among the tested loads of 12, 20, 22 and 24. The ramp and cheap-root modes backed off to 18 even with 20 requested.

| Candidate | Output ticks at 12 notes | Zero-xrun capacity result | Decision |
| --- | ---: | --- | --- |
| Existing output chain | 34,387 | 20 complete | Reference |
| Shared 16-sample F3 coefficient ramp | 36,497 | Settled at 18 | Dropped |
| F3 root with two Newton iterations | 34,184 | Settled at 18 | Dropped |
| ADAA same-region shortcuts | 33,521 | 20 complete | Dropped |
| F3 and distortion split across channels | 23,093 | 22 complete | Kept |

The ADAA candidate returned ±1 when both samples were past the same clipping point and their midpoint when both samples were within ±1. Crossings still used the antiderivative quotient. These cases are exact in real arithmetic and can differ from the quotient in float rounding. The trial saved 866 output ticks at 12 notes and added no capacity. The coefficient ramp would change cutoff motion. The cheaper root changes ladder rounding. Both were excluded.

The retained split starts a second CPU2 job after the voice join. Both channels use the same coefficient schedule and separate filter and distortion histories. The primary processes left while the worker processes right into a private result. After joining, the primary runs the stereo effects and output limiter. A failed worker job re-renders right from its saved state. The pipeline introduces zero additional blocks of latency. The release applies this split to Moog F3 with a fixed filter topology and a 256-frame output block. Other output cases use the existing chain.

### Oscillator state layout

A 32-bit ABI layout probe measured 84 B per model state and 840 B per voice. A union layout that keeps feedback, drift/walk, random state and ring ownership outside the union measured 44 B per model state. With separate active and incoming states for each oscillator, this could save 240 B per voice, or 11,520 B across 32 main voices and 16 worker copies. The model switch currently initializes both saw and table state, so a union needs model-specific initialization and rollback tests. The estimate gives SRAM headroom without a measured increase in sounding notes. The release keeps the original state layout.

### Verified release loads

The finished M8.8 image passed all the following requests in Unsafe with zero new xruns or worker failures. Counts are verified loads and are limited to the requests tested. This pass held a continuous USB audio stream and sampled engine diagnostics. The paired host render tests matched stereo samples exactly for the retained voice kernels and the split F3/distortion path, including failed-job replay.

| Patch or fixture | Verified clean notes | Steady ticks per block |
| --- | ---: | ---: |
| A001 / B001 / C001 | 8 each | 92,442 / 91,867 / 92,073 |
| D002 Soft Triangle | 24 | 94,394 |
| D003 Hollow Pulse | 20 | 113,267 |
| D004 Copper Pluck | 24 | 102,590 |
| D005 Twin Brass | 14 | 111,678 |
| D008 Orbit Pulse | 10 | 106,026 |
| D009 Wide Aurora | 5, 10 copies | 115,021 |
| D011 Stereo Ember | 8 | 112,007 |
| Isolated keyfollow and filter envelope | 24 | 92,863 |
| Dense PM with F3, distortion and reverb | 22 | 117,740 |

The packed release measures 25,668 B of app RAM code, 30,924 B total RAM code, 163,568 B static data/BSS and 271,720 B pool. It uses 466,216 B of 475,136 B SRAM, leaving 8,920 B free. Flash is 410,636 B and the app-only package is 616,816 B. The checked RAM call graph, single-precision and platform access checks pass.

## M8.9 mixed render and Safe budget trials

M8.9 builds two app-slot packages. The installer build has the new profiling reports and the existing M8.8 kernel selection, core scheduling and Safe caps. The diagnostic package at `build/gravitone-m89/gravitone.fwsc` enables trials through LED DIM. The device measurements below cover both M8.8 and the M8.9 diagnostic build.

| Device build | Flash image | Static data and BSS | Pool | RAM code | Total SRAM | Free SRAM |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Installer | 410,928 B | 163,568 B | 271,720 B | 30,924 B | 466,216 B | 8,920 B |
| Diagnostic | 420,160 B | 163,572 B | 271,720 B | 30,924 B | 466,220 B | 8,916 B |

Both builds passed fm1-base's closed RAM call graph, single-precision, register access and packed-memory checks. The RAM code ceiling is 32,768 B of the 475,136 B SRAM map. The new trial loops run from flash. The oscillator-state union is still deferred.

### Stored patch coverage and timing on the host

The medians below are three runs through the host simulator at 44.1 kHz and Full quality, with the patch settings and note sequence from the M8.8 bank backups. Each before/after pair uses the same build with LED DIM 64 and 79, respectively. Timing is host 24 MHz ticks per profiled block. The simulated worker runs on the host thread, so the sum includes both lanes' work. These figures are useful for matched-load comparisons and cannot establish real-device deadlines or zero-xrun capacity. Safe columns are sounding MIDI notes. Unsafe columns are total ticks. D009 uses two copies per note and D013 gates notes through its arp.

| Slot | Safe notes at 8 requested | Safe notes at 16 requested | Unsafe ticks at 8 requested | Unsafe ticks at 16 requested | Trial voice coverage at 8 |
| --- | ---: | ---: | ---: | ---: | --- |
| A001 | 2 → 3 | 2 → 3 | 3,382 → 3,399 | 6,510 → 6,516 | Existing sparse PM |
| B001 | 2 → 3 | 2 → 3 | 3,380 → 3,360 | 6,496 → 6,534 | Existing sparse PM |
| C001 | 2 → 3 | 2 → 3 | 3,343 → 3,393 | 6,501 → 6,481 | Existing sparse PM |
| D001 | 8 → 8 | 16 → 16 | 1,264 → 1,273 | 2,479 → 2,503 | Existing sine |
| D002 | 8 → 8 | 9 → 9 | 1,325 → 1,348 | 2,578 → 2,573 | Existing triangle |
| D003 | 8 → 8 | 8 → 8 | 2,984 → 3,018 | 5,965 → 5,888 | Existing pulse |
| D004 | 7 → 7 | 7 → 7 | 1,848 → 1,861 | 3,573 → 3,521 | Existing saw |
| D005 | 6 → 6 | 6 → 6 | 3,249 → 3,202 | 6,334 → 6,337 | Existing mono stack |
| D006 | 4 → 4 | 4 → 4 | 4,090 → 4,058 | 7,932 → 7,891 | General |
| D007 | 4 → 4 | 4 → 4 | 3,741 → 3,742 | 8,626 → 8,180 | General |
| D008 | 5 → 5 | 5 → 5 | 4,363 → 4,726 | 8,281 → 8,291 | Existing mono stack |
| D009 | 3 → 3 | 3 → 3 | 8,432 → 8,250 | 15,023 → 14,810 | Existing mono stack |
| D010 | 2 → 2 | 2 → 2 | 4,839 → 5,174 | 9,368 → 10,146 | Mixed filter pair |
| D011 | 2 → 2 | 2 → 2 | 3,688 → 3,672 | 6,839 → 6,778 | Existing stereo/Fold |
| D012 | 1 → 1 | 1 → 1 | 5,177 → 4,844 | 10,053 → 9,182 | Serial mixed PM |
| D013 | 1 → 1 | 1 → 1 | 840 → 830 | 836 → 844 | Mixed filter pair |
| D014 | 1 → 1 | 1 → 1 | 6,207 → 5,974 | 10,718 → 10,962 | Mixed filter pair |
| D015 | 1 → 1 | 1 → 1 | 7,190 → 7,502 | 13,196 → 14,088 | Mixed filter pair |
| D016 | 1 → 1 | 1 → 1 | 11,236 → 11,202 | 21,224 → 21,256 | General |

D012 cut profiled host total ticks by 6.4% at 8 notes and 8.7% at 16. Its general coverage fell from 1,520 to zero at the lower load. The other newly covered paths vary by patch and load. A001–C001 gained one Safe note in the simulator through a trial 25% reduction in the existing point estimate for the shared sparse-PM eligibility. M8.8 hardware logs show A001 at eight Unsafe notes peaking at 94,824 ticks during attacks, below the nominal 108,654-tick Safe threshold. That is a target for M8.9 validation, since the new scheduling and both guard modes still need a controlled device comparison. The higher host cap alone measures admission. With the flags isolated, the sparse credit alone also raised A001 from two to three Safe notes in the half-rate single-core simulator. The voice flag alone reduced D012's eight-note Unsafe total from 4,906 to 4,644 ticks at Full and from 2,887 to 2,729 at half rate on one simulated core.

### Output and sound

Bypassing one stage at a time with eight host notes put the largest D015 output reductions on reverb (230 ticks), chorus (200) and delay (159). For D016 the largest deltas were phaser (260), F3 (212) and reverb (186). These are marginal timings in the full chain. The standalone F3 trial took D015 from 853 to 878 output ticks and left D016 at 1,065 on the synchronous host. A physical dual-core comparison is required before enabling the Biquad and Sallen-Key splits. No third-party DSP was added.

The matched voice probes use both engine rates, cutoff changes, attacks, note replacements, releases and live oscillator-model changes. The serial PM and filter-pair paths matched the reference stereo float samples. All three tested F3 splits matched the serial chain's integer stereo output, including worker replay. Lane balancing can reorder the floating-point sums and alter rounding. A higher cap can audibly change which notes survive voice stealing. No new DSP approximation, patch format or added block latency is involved.

### Reproduction and device criteria

Build the host trial with `python3 tools/build_dsp_bench.py --m89 --host`. Run `python3 host/profile_m89.py build/gravitone-m89/m89-host build/gravitone-dsp-bench` to repeat the 19-patch comparison with the existing local backups. Use `--slots D015 D016 --settings 64 66 --notes 8 --fx` for the output comparisons. The TSV files in `build/gravitone-m89` include note and copy counts, per-lane timings, attack and steady peaks, and the limiting reason.

Request the device run separately to compare clean boundaries and attack peaks in Safe and Unsafe. Promote only candidates that add clean sounding notes or lower peak ticks at an existing configured ceiling, with zero new xruns or worker failures and no capacity regression elsewhere. Rank the serial PM and Safe sparse-PM credit first. The mixed pair and F3 split need stronger device results to justify their flash and launch cost.

### M8.8 device baseline for M8.9

The connected B36014 FM-1 reported M8.8. USB audio capture ran during the sweep at 44.1 kHz with Full oscillator quality and a 32-copy ceiling. Patch values came from fresh reads of the device's banks. Fixed requests below show steady ticks per block, sounding notes with unison copies in parentheses when they differ, and new xruns. A clean load required the full requested note and copy counts at two snapshots with zero new xruns and worker failures. The clean columns give the highest verified loads in this session. D013 used its stored gated arp, so its fixed requests report the sampled gate voice and are not a chord-capacity test.

| Slot | Safe 8 | Safe 16 | Unsafe 8 | Unsafe 16 | Clean Safe | Clean Unsafe |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A001 | 32,532 / 2 / 0 | 32,677 / 2 / 0 | 92,380 / 8 / 0 | 92,695 / 8 / 0 | 2 | 10 |
| B001 | 32,197 / 2 / 0 | 32,759 / 2 / 0 | 92,468 / 8 / 0 | 92,283 / 8 / 0 | 2 | 10 |
| C001 | 32,138 / 2 / 0 | 32,370 / 2 / 0 | 92,520 / 8 / 0 | 92,387 / 8 / 0 | 2 | 10 |
| D001 | 25,149 / 8 / 0 | 47,158 / 16 / 0 | 25,284 / 8 / 0 | 46,936 / 16 / 0 | 17 | 32 |
| D002 | 34,064 / 8 / 0 | 41,498 / 9 / 0 | 33,855 / 8 / 0 | 64,179 / 16 / 0 | 9 | 30 |
| D003 | 47,628 / 8 / 0 | 47,430 / 8 / 0 | 47,567 / 8 / 0 | 91,805 / 16 / 0 | 8 | 20 |
| D004 | 36,296 / 7 / 0 | 36,257 / 7 / 0 | 36,574 / 8 / 0 | 69,898 / 16 / 0 | 7 | 26 |
| D005 | 49,872 / 6 / 0 | 49,730 / 6 / 0 | 65,269 / 8 / 0 | 111,959 / 14 / 0 | 6 | 14 |
| D006 | 79,431 / 4 / 0 | 79,186 / 4 / 0 | 108,522 / 6 / 1 | 109,114 / 6 / 1 | 4 | 6 |
| D007 | 80,870 / 4 / 0 | 80,946 / 4 / 0 | 113,367 / 6 / 1 | 113,544 / 6 / 1 | 4 | 6 |
| D008 | 72,994 / 5 / 0 | 73,063 / 5 / 0 | 89,773 / 8 / 0 | 105,231 / 10 / 0 | 5 | 10 |
| D009 | 81,795 / 3 (5) / 0 | 79,248 / 3 (5) / 0 | 116,083 / 5 (10) / 0 | 112,962 / 5 (10) / 1 | 2 | 5 |
| D010 | 75,902 / 2 / 0 | 76,458 / 2 / 0 | 121,084 / 3 / 1 | 76,268 / 2 / 1 | 2 | 4 |
| D011 | 52,841 / 2 / 0 | 53,677 / 2 / 0 | 114,961 / 8 / 0 | 112,975 / 8 / 0 | 2 | 8 |
| D012 | 71,783 / 1 / 0 | 72,749 / 1 / 0 | 111,852 / 4 / 1 | 111,790 / 4 / 1 | 1 | 4 |
| D013 | 68,162 / 1 / 0 | 48,132 / 1 / 0 | 52,868 / 0 / 0 | 68,727 / 1 / 0 | Gated | Gated |
| D014 | 89,797 / 1 / 0 | 90,104 / 1 / 0 | 91,266 / 2 / 1 | 90,827 / 2 / 1 | 1 | 2 |
| D015 | 120,598 / 1 / 0 | 118,964 / 1 / 0 | 118,880 / 2 / 1 | 119,305 / 2 / 1 | 1 | 2 |
| D016 | 113,592 / 1 / 0 | 113,724 / 1 / 0 | 115,625 / 2 / 1 | 116,244 / 2 / 1 | 1 | 2 |

The runner restored and re-read all 516 live parameters and compared the settings file and all four bank files byte for byte. Raw logs are in `build/gravitone-m89/m88-device`.


D016's eight-note Unsafe timing comes from a repeat because the rolling profiler reset during the first interval. D009's Safe cap can report three notes with only five of the six requested copies. The clean boundary counts two notes with all four copies.

| M8.8 stress fixture | Safe Full | Unsafe Full | Safe half-rate burst | Unsafe half-rate burst |
| --- | ---: | ---: | ---: | ---: |
| Dense PM | 3 | 28 | 7 | 32 |
| Mixed XMOD | 2 | 22 | 4 | 32 |
| Seven-copy unison with PM | 0 full groups (one note with five copies) | 4 | 1 | 4 |

The table shows held-note boundaries with zero new xruns and worker failures. At the full-rate Unsafe boundary, note replacement added one xrun in mixed XMOD at 22 held notes. Dense PM and the unison fixture recorded zero new xruns during their replacement runs. The half-rate replacement runs recorded zero new xruns. Raw logs are in `build/gravitone-m89/m88-stress` and `build/gravitone-m89/m88-stress-half`.


### M8.9 diagnostic on B36014

The app-only package transferred through the classic updater and rebooted as `FM-1_849600` (`M89 TRIAL`). All 516 live values, the settings file, and all four bank files matched their pre-flash snapshots. The update used the app package without a bootloader stage. Measurements used the original patch sounds, a live USB audio stream, and 44.1 kHz Full unless stated otherwise. LED DIM selected the candidate on the same diagnostic image. The reference setting was 64.

| Isolated trial | Patch | Matched steady ticks per block | Clean held-note result |
| --- | --- | ---: | --- |
| Sparse PM admission in Safe | A001–C001 | At two notes, 33,085–33,416 → 33,052–33,590 | 2 → 3 each. Three-note attacks peaked at 56,899 ticks across the three slots. |
| Mixed filter-pair loop in Unsafe | D010 | At four notes, 116,932 → 103,846 | 4 → 4 |
| Serial mixed PM loop in Unsafe | D012 | At four notes, 111,334 → 100,228 | 4 → 4. A five-note request went from one xrun to zero, while the guard still settled at four notes. |
| Mixed parallel filter pair in Unsafe | D014 | At two notes, 88,962 → 83,195 | 2 → 4. Four notes used 118,839 ticks. |
| Mixed stereo filter pair in Unsafe | D015 | At two notes, 117,788 → 110,628 | 2 → 2 |
| Biquad F3 and distortion split in Unsafe | D015 | At two notes, 116,458 → 109,587 total, and 42,545 → 35,390 output | 2 → 2 |
| Sallen-Key F3 and distortion split in Unsafe | D016 | At two notes, 117,086 → 111,603 total, and 45,593 → 36,310 output | 2 → 2 |

Safe sparse PM with exactly three held notes had zero new xruns in all three slots. Requesting four could trigger stealing and fall back to the original two-note limit. D013 kept its stored arpeggiator enabled, so its gated snapshots do not establish a held-note boundary. The D012, D010 and F3 trials cut measured work. Their clean capacities stayed at the reference counts. Logs and stage timings are in the `m89-isolated-*` subdirectories of `build/gravitone-m89`.


The combined flags reproduced all 36 previously verified clean boundaries across 18 non-arp slots. D013's two gated requests were also exercised in both modes. The paired runs recorded zero worker failures. The Safe sparse-PM credit kept three notes through three chord retriggers on A001–C001. D010 and D012 kept four notes through cutoff changes and an oscillator-model edit without xruns. D014 fell back to two after the model edit, with zero new xruns. Its four-note gain applies to the stable topology.

| M8.9 stress fixture with all flags | Safe Full | Unsafe Full | Safe half-rate burst | Unsafe half-rate burst |
| --- | ---: | ---: | ---: | ---: |
| Dense PM | 3 | 28 | 7 | 32 |
| Mixed XMOD | 2 | 22 | 4 | 31 |
| Seven-copy unison with PM | 0 full groups (one note with five copies) | 4 | 1 | 4 |

Full-rate replacement recorded one xrun at the held boundary for both dense PM and mixed XMOD with the combined flags. A matched dense-PM rerun reproduced a replacement xrun at 26 and 28 held notes with each of baseline, lane balancing alone, and all flags. The replacement limit cannot be inferred from the held boundary. The gains from the isolated sparse-PM and D014 tests are separate from the stress limits of the combined diagnostic configuration.

The half-rate mixed XMOD rerun held 32 notes without xruns with the baseline, lane balancing alone, and all flags. The earlier 31-note result was not reproduced. The FM-1 remained on the diagnostic image with its pre-test live settings restored.

### M8.9.1 release selection

The release enables the measured filter-pair path for uncoupled PARA MIX voices at 44.1 kHz. Model fades, glide, extended envelopes, and global audio-rate modulation keep their general path. Safe uses the sparse-PM credit at 44.1 kHz on two cores. The credit can raise the original cap up to three copies and leaves a higher original cap intact. The patch request, FX and delay reserves, and 78% timing guard still apply. The boot default stays Unsafe. Serial mixed PM, the wider stereo path, lane balancing, and the extra F3 split remain diagnostic options.

The release links at 414,656 B of flash, 30,924 B of RAM code, and 466,216 B of 475,136 B SRAM used. The capacities above were measured with isolated flags on the diagnostic image. The rebuilt M8.9.1 package still needs an install and timing check on the FM-1.

## FX chain performance

### B36014 baseline

The FM-1 measured elapsed time through the output stage at 360 MHz in Unsafe, with one constant sine note, 44.1 kHz, and 256 stereo frames per block. The board was running the pre-FX M8.9 diagnostic with the switches off. The test switched on one effect at a time, then all seven. Moog F3 includes the existing second-core join. The measured cycle deltas are `(active output ticks − dry output ticks) × 15 / 256`. These are elapsed cycles per stereo frame, including dispatch and output overhead. Core work that overlaps on the critical path is counted once.

The arithmetic columns use approximate source operation counts, weighted at 3 cycles per float add or multiply, 5 per conversion and 24 per divide. Fractional counts amortize reduced-rate work. This model excludes state loads and stores, comparisons, control flow, call overhead, XIP misses, and worker synchronization. The full-chain estimate sums the arithmetic rows. The isolated elapsed measurements share setup costs and are sensitive to overlap, so their sum is not the measured full-chain delta.

| Effect | Output ticks/block | Measured delta cycles/frame | Arithmetic model per frame (FP ops / conversions / divides) | Modeled cycles/frame |
| --- | ---: | ---: | ---: | ---: |
| Dry join, gain and limiter | 1,667 | 0 | — | — |
| Chorus | 14,516 | 753 | 54 / 14 / 0 | 232 |
| Phaser, six stages per side | 13,886 | 716 | 65 / 0 / 0 | 195 |
| Ping-pong delay | 10,443 | 514 | 40 / 3.5 / 0 | 138 |
| Four-line reverb | 12,449 | 632 | 48 / 7.25 / 0 | 180 |
| Compressor | 8,091 | 376 | 14 / 0.25 / 0.125 | 46 |
| Moog F3, key tracked, one channel on the critical path | 11,232 | 560 | 45 / 0.25 / 1.1 | 163 |
| Hard distortion | 9,831 | 478 | 18 / 0 / 2 | 102 |
| Whole active chain | 44,050 | 2,483 | sum of models | 1,056 |

The dry frame cost was 98 cycles and the full output chain was 2,581 cycles per stereo frame. The gap versus the arithmetic estimate makes code placement and memory traffic worth measuring. InfeKt's roughly 500-cycle cold flash line is a benchmark under cache eviction, so it is context for the RAM trial and cannot be charged against every frame.

D013's 52,868 ticks average a three-block interval. The zero-note reading is the final gated-arp snapshot and excludes releases. The preceding snapshot showed a sounding note and eight held arp keys. The interval included 29,713 ticks of primary render, roughly 13,422 overlapping ticks of worker render, and 17,498 output ticks with delay and reverb active. Delay and reverb continue processing their tails through gate gaps. The number describes the interval even though no attack/sustain voice was counted at its endpoint.

### Memory and exactness

The state union keeps model-exclusive scratch together. The string-ring pointer, random state, walk, feedback, and both Full and Economy supersaw phase sets have independent storage. Model switches still initialize separate incoming state and worker rollback still copies the whole voice. The union frees 9,216 B on the device. It creates room for the 2,048 B stereo FX bus. During that trial we budgeted 32,768 B for code. The full reverb-in-RAM prototype linked at 32,904 B total RAM code and exceeded the project target by 136 B. The phaser RAM/flash pair fits at 31,464 B total. No voice kernel was removed or moved. All-float FX rings would add 34,816 B, beyond the recovered space.

Block staging, precomputed reverb tap positions, exact ring read sharing, and the RAM phaser match the reference output sample for sample on host. Integer interpolation quantizes the tap fraction to Q15, with a −75.0 dB residual relative to the reference fixture. The two-stage half-band FIR changes the downsampling response and adds several full-rate samples of wet group delay (−14.8 dB residual). Holding chorus taps and phaser coefficients for a 256-frame block changes the modulation motion (−16.7 dB). Sharing the delay's decimator feeds reverb from before the delay's wet mix and changes the tail (−11.5 dB). WAVs are in `firmware/build/host/fx-*.wav`. Wet mix zero is already a complete stage bypass. Block dispatch keeps that decision outside the sample loops.

### FX diagnostic A/B on B36014

The diagnostic used LED DIM 64 for the existing per-sample chain and 65 for the block chain. Values 67, 69, 73, 81, 97 and 100 added the store, Q15, FIR, block LFO, RAM phaser and shared-decimator experiments. The second image added 98 for separate distortion and F3 passes, 99 for the extra F3 channel split, and 96 for both. All comparisons used 256 frames, USB audio active, Full quality and Unsafe. Each request started from silence.

| Trial | Matched comparison | Output ticks | Total ticks | Decision |
| --- | --- | ---: | ---: | --- |
| Whole-block time effects and prepared taps | Dense PM, 22 notes, first image | 22,938 → 19,493 | 118,624 → 115,036 | Keep. Both sustained 22. |
| Whole-block time effects repeat | Dense PM, 22 notes, second image | 23,254 → 20,742 | 119,349 → 116,800 | Keep. 23 and 24 requests settled at 22 within this comparison. |
| RAM phaser against the same flash loop | D011, eight notes, first image | 24,403 → 24,277 | 113,535 → 112,832 | Omit. The repeat went 113,722 → 113,798. |
| Simpler store clamp | Dense PM, 22 notes, versus block | 19,493 → 20,979 | 115,036 → 116,831 | Omit. |
| Integer ring interpolation | Dense PM, 22 notes, versus block | 19,493 → 20,420 | 115,036 → 115,620 | Omit. Quantized interpolation changed the output. |
| Half-band FIR | Dense PM, 22 notes, versus block | 19,493 → 21,545 | 115,036 → 116,905 | Omit. D016 also fell to one note. |
| Block-rate LFO hold | D015, two notes, versus block | 45,829 → 44,722 | 120,712 → 118,577 | Audition only. It saved CPU and changed modulation. Dense PM with reverb has neither LFO in this trial enabled, so its occasional 23rd note with this switch is timing variability. |
| Shared decimator | Dense PM, 22 notes, versus block | 19,493 → 20,673 | 115,036 → 116,004 | Omit. This patch has reverb only, so the shared input never activates. On delay plus reverb patches the trial changed the tail and showed no clean capacity gain. |
| Split Biquad and Sallen-Key F3 with distortion | D015 and D016 at two notes | 38,912 and 39,498 | 113,448 and 110,765 in the second trial | Keep the split when distortion and time effects are active. Both held two notes; their pre-FX M8.9 control took about 116,458 and 117,086 ticks at the same loads. |
| Separate distortion and F3 passes in each lane | Dense PM, 22 notes, versus block | 20,742 → 20,891 | 116,800 → 117,434 | Omit. The channel split had comparable or lower cost on the stored pair. |

Raw trial logs are in `build/gravitone-fx`. Within each round the flag-64 case was the same image with its FX flags toggled off. Both heavy stored patches sometimes fell to one note with diagnostic flags off because the measured attack exceeded the Unsafe threshold. The two-note capacity had already been demonstrated before the FX work. Comparisons at a different sounding load do not establish cycle savings.

### M8.9.2 release on B36014

The release uses block passes for chorus, phaser, delay, reverb, and compressor. The common output path keeps distortion before F3. The second core handles the right side for compatible Biquad and Sallen-Key F3 with distortion and time effects active, using the existing shared coefficient schedule and replay path. These changes use the same DSP sample equations. No block of latency was added.

| Fixture | Clean Unsafe notes before → release | Matched total ticks before → release |
| --- | ---: | ---: |
| Dense PM with Moog F3, hard distortion and reverb | 22 → 22 | 118,624 → 114,085 |
| D011 Stereo Ember | 8 → 8 | 114,961 → 110,691 |
| D015 Saw Citadel | 2 → 2 | 116,458 → 111,578 |
| D016 Gravity Engine | 2 → 2 | 117,086 → 108,710 |

The matched before values come from the flag-off FX diagnostic for dense PM, the M8.8 stored sweep for D011, and the pre-FX M8.9 comparison for D015 and D016. The four release loads had zero new xruns and zero worker failures. A higher request settled back to the clean limit. D015 and D016 each registered one xrun during the three-note overload. The release keeps these algorithms on the basis of lower ticks at the verified capacity.

The packed build uses 419,068 B of flash, 31,000 B of RAM code, 156,416 B of static data/BSS and 271,720 B of pool. Total SRAM is 459,144 B of 475,136 B, leaving 15,992 B. The device build passed its closed RAM call graph, single-precision and register checks. The release firmware package and offline installer were built and verified. Host DSP tests include 10 seconds of randomized block FX controls and exact comparisons against the per-sample chain. The host, browser emulator, installer, and patch tests passed. The app-only update booted as M8.9.2 on the FM-1. The settings file and all four banks matched their pre-flash backups, and the runner restored the original live values.

## FX plumbing, arithmetic scheduling and steals

### Packed RAM code budget

The 32,768 B region is the `RAMTEXT` length in fm1-base's fixed `device/app.ld` layout. Gravitone already sets `ram_layout = "packed"`. In that layout, `.ram_text`, data, BSS and the pool share SRAM, and the builder checks the combined footprint against the reserve. Gravitone's 32 KiB number was a project budget under packed linking, not a second linker limit. The earlier 32,904 B FX trial linked under this layout. At M8.9.2's measured footprint, 7,800 B could be added before reaching the configured 8,192 B reserve if all other footprints and stack settings stayed fixed. That would place the RAM code budget at 38,800 B for that image. Build size, flash slot, stack checks and the closed RAM call graph still govern a real build. No platform file or reserve was changed.

### Economy and half-rate on the B36014

The installed M8.9.2 ran D006–D016 in Unsafe at 8 and 16 requests, with clean boundary searches and original stored FX settings. The numbers below are held MIDI notes with zero new xruns and zero worker failures. Parentheses are sounding copies for the two-copy D009. D013 kept its original gated arp. Its fixed snapshots showed zero or one active note with no new xruns and cannot establish a held-chord boundary. Raw fixed-load timings and the boundary searches are in `build/gravitone-fx2/{economy,half,half-economy}`.

| Slot | 44.1 kHz Economy | 22.05 kHz Full | 22.05 kHz Economy | Economy effect on the stored tone |
| --- | ---: | ---: | ---: | --- |
| D006 Glass Bell | 6 | 12 | 12 | Same oscillator algorithms |
| D007 Cedar Keys | 6 | 12 | 12 | Same oscillator algorithms |
| D008 Orbit Pulse | 10 | 22 | 22 | Same oscillator algorithms |
| D009 Wide Aurora | 5 (10) | 10 (20) | 10 (20) | Same oscillator algorithms |
| D010 Vowel Drift | 4 | 8 | 8 | Table-based formant oscillator |
| D011 Stereo Ember | 8 | 16 | 16 | Same oscillator algorithms |
| D012 Magnet Keys | 4 | 8 | 8 | Same oscillator algorithms |
| D013 Skip Circuit | Gated | Gated | Gated | Same oscillator algorithms |
| D014 Tidal Machine | 4 | 6 | 6 | Table-based formant oscillator |
| D015 Saw Citadel | 2 | 4 | 6 | Band-limited table with two detuned side voices in place of six individually generated sides |
| D016 Gravity Engine | 2 | 4 | 4 | Same oscillator algorithms |

Economy at 44.1 kHz is a sound-preserving choice for the eight patches without Formant or Supersaw. D010 and D014 give up the Full formant synthesis for a table interpolation and kept the same capacity at each tested rate, so Full is the sound-preserving default there. D015's 44.1 kHz Economy cost was 92,849 ticks at two notes versus M8.9.2 Full's 111,578. Half-rate Economy is the useful capacity trade for D015 when thinner chorus density and less high-frequency detail are acceptable. Half rate uses a 22.05 kHz voice engine and interpolates back to the 44.1 kHz DAC and global FX rate. It reduces upper bandwidth and changes oscillators, nonlinear spectra, and filter control cadence. It is an opt-in trade on every patch. Audition files for D010, D014 and D015 are in `build/gravitone-fx2/audition`.

### Identity plumbing and float dependencies

The one-note 44.1 kHz diagnostic isolated the output stage on the B36014. Each step used the same incoming PCM and gain ramp. The bus replay adds an explicit stereo read/write pass as a proxy for an effect that does no arithmetic.

| Path | Output ticks/block | Delta versus dry |
| --- | ---: | ---: |
| Dry RAM join, gain and DAC conversion | 1,795 | 0 |
| Generic serial path with identity FX | 4,682 | +2,887 |
| Gather into the stereo bus, then emit | 2,639 | +844 |
| Gather, dispatch an empty effect mask, then emit | 2,764 | +969 |
| Gather, empty dispatch and one extra stereo pass, then emit | 3,032 | +1,237 |

The serial identity route crossed the 2,000-tick threshold. The one-effect RAM prototype fuses the voice-bus sum, six-stage stereo phaser, gain, limiter, and output conversion. At a matched one-note load it went from 12,096 to 10,009 output ticks and from 20,268 to 17,714 total ticks, with zero new xruns. The host comparison against the block path matched every output integer during 10 seconds of phaser modulation. The full multi-effect chain retains block scheduling.

The device ran two closed RAM loops with 2,048 multiply-add pairs each. One used a single dependent float; the other distributed the same pairs across four independent accumulators. The best of 24 batches was 656 versus 654 ticks, or 4.80 versus 4.79 CPU cycles per pair at 360 MHz. The dependent cost ratio was 1.003×. This benchmark did not meet the 2× condition for left/right and two-voice interleaving prototypes.

### Compressor, Lite FX and shared unison

| Candidate | Matched B36014 observation | Sound and disposition |
| --- | --- | --- |
| Compressor merged with the limiter pass | D015 at two notes went 113,137 → 113,393 ticks. D016 went 111,166 → 111,219. Both were clean. | Sample-identical on host. Keep the existing separate compressor pass. |
| Lite FX | D015 went 113,137 → 112,079 ticks at two notes. D016 went 111,166 → 112,884. Dense PM with reverb went 115,861 → 115,334 at 22 notes, and 23- and 24-note requests still settled at 22. | Four phaser stages and a two-line reverb. Changes the phaser sweep, echo density and stereo tail. The render differed by −8.5 dB RMS from the reference. Keep this as an audition, since the savings vary and there was no clean capacity gain. |
| Lite FX and merged output | D016 went from 111,166 to 107,402 ticks at two notes. The three-note request still gave an xrun. D015 showed a smaller saving. | The Lite sound change remains. Keep the normal output. |
| Existing centered unison filter sharing | At four held notes with seven copies each, sharing took 31,591 ticks. Independent ladders took 98,488. Both were clean at 28 copies. | Keep current sharing. It averages before a nonlinear ladder and is a sound choice, so keep its eligibility limited to the existing centered, uncoupled sine path with matching envelopes. The spread PM fixture uses independent filters. |

Diagnostic LED DIM values 64–69 choose normal, serial identity, bus, dispatch, replay and fused phaser. Value 60 adds the float benchmark to the USB report. Values 80–83 select merged output, Lite FX, both and disabled unison sharing. These are diagnostic controls.

### Replacement at 22 dense PM notes

The diagnostic held 22 dense PM notes with Moog F3, hard distortion and reverb, then sent eight replacement Note Ons either together or 11 ms apart. The timing trace records 32 blocks with output and total ticks, active voices, admitted attacks, steal tails, kernel/general blocks and new xruns. The 256-frame deadline at 44.1 kHz is about 139,320 ticks. Xruns are visible to the app on subsequent blocks, so a first late block can report zero in that column. The combined trace is in `build/gravitone-fx2/replacement-blocks.tsv`.

| Patch limit | Bulk replacement trial | Peak ticks | Voices / attacks / tails in first block | Kernel / general in first block | Xruns reported in trace |
| ---: | --- | ---: | --- | --- | ---: |
| 22 | Baseline | 129,266 | 22 / 8 / 8 | 22 / 0 | 0 |
| 22 | PM amp and tail in RAM locals | 125,632 | 22 / 8 / 8 | 22 / 0 | 0 |
| 32 | Baseline | 161,897 | 30 / 8 / 0 | 30 / 0 | 19 |
| 32 | PM amp and tail in RAM locals | 156,574 | 30 / 8 / 0 | 30 / 0 | 11 |
| 32 | Hold measured admission count for this PM topology | 129,703 | 22 / 8 / 8 | 22 / 0 | 0 |
| 32 | Both | 125,866 | 22 / 8 / 8 | 22 / 0 | 0 |

The first late baseline block stayed entirely in the PM kernel. The burst raised the load from 22 to 30 active voices before the adaptive cap could respond. On the following block, an idle oscillator with a fading steal tail took the general path, costing more while the 30-slot overload persisted. A coupled idle-tail RAM path removes that fallback when no filter envelope needs advancing. The fused PM kernel keeps the oscillator and envelope equations and advances the attack and tail with register-local state. Diagnostic values 72–75 select the baseline, local state plus tail renderer, admission guard, or both.

The selected admission change uses the previous block's active load during MIDI intake when the measured Full-rate Unsafe dense PM topology already has at least 22 active voices and spent at least 78% of the deadline. It only acts on the measured static Moog, hard distortion and reverb setup without unison or modulation routes. The patch cap and the existing 90% reserve stay in force. This can change which notes survive an eight-note burst. Diagnostic both-on ran six blocks with 22 active and then settled at 21 as the existing reserve responded to the burst. Steady polyphony, not the instantaneous 30-slot overload, is the comparison load.

### M8.9.3 release on B36014

With USB audio active, the phaser-only pass took 10,192 output ticks at one note, 10,256 at eight and 10,101 at sixteen, all without xruns or worker failures. The same-image diagnostic established the matched saving at one note. Phaser and PM state changes use the same DSP equations. Host checks confirmed bit-exact phaser output and exact PM attack, steady and tail rendering against the reference routes.

The release held 22 dense PM notes at 113,012 ticks/block in Unsafe, versus 114,085 in M8.9.2. Requests for 23 and 24 settled at 22 without xruns. All twelve replacement trials started and ended at 22 active notes. This covers the 22- and 32-note patch limits, with three staggered and three eight-note burst repetitions per limit. The worst 32-limit burst was 124,326 ticks and all twelve runs had zero new xruns and zero worker failures. The release runs the optimized PM path directly, without the per-block trace instrumentation.

Stored-patch smoke tests held D011 at eight notes and D015 and D016 at two each. All were clean. Total ticks were 112,711, 112,711 and 109,023 respectively. These fixtures retain their M8.9.2 block paths.

Production build D989D2C4 is 421,304 B in flash. RAM code is 32,020 B. The 156,416 B static allocation and 271,720 B pool bring total SRAM use to 460,168 B out of 475,136 B. That leaves 14,968 B including the 8,192 B reserve. The 33,700 B packed diagnostic also passed the linker and retained 11,856 B free. The first count-only diagnostic rebooted on a null timer callback. The corrected image ran the full trace; a host regression now exercises count-only profiling across the fused sine paths.

The host simulator, DSP checks, web worklet, installer and patch manager tests passed. The app package in the tested offline archive matches the one installed on the FM-1. The settings file and four banks matched their pre-flash backups byte for byte, and all 516 live parameters were restored.

## M8.9.4 performance options

M8.9.4 ships the wider mixed-wave serial PM and uncoupled filter-pair renderers and restores the Full Supersaw stereo RAM route. They select settled, eligible voices at block entry. Glide, oscillator fades, extended envelopes, and unsupported combinations fall back to the general renderer. The original measurements below came from separate FM-1 A/B builds. The gains cannot be added together, and the combined image still needs its own device measurements.

| Change | Previous matched-load device result | M8.9.4 selection and sound |
| --- | --- | --- |
| Serial mixed-wave PM | D012 four notes, 111,334 → 100,228 ticks. Five requested notes went from one xrun to zero and still settled at four. | Automatic. Existing phase and filter equations. |
| Wider uncoupled filter-pair render | D010 four notes, 116,932 → 103,846. D015 two notes, 117,788 → 110,628. | Automatic when eligible. The stereo RAM path takes priority. |
| Full Supersaw stereo RAM kernel | D015 two notes, 25,551 ticks saved in the M8.8 trial. | Automatic for eligible Full-quality stereo voices. The original six detuned sides and center oscillator remain. |
| Block-rate modulation | D015 two notes, 120,712 → 118,577. | Perf Options → FX Mode → Block LFO. Holds chorus taps and phaser coefficients for a 256-frame block, changing the movement of both effects. |
| Lite FX and compressor merge | D016 two notes, 111,166 → 107,402 together. Lite alone was mixed across patches. | FX Mode offers Lite, Lite+Merge and Comp Merge separately. Lite changes the phaser sweep and reverb tail. The compressor merge matches the original samples by itself. |
| Same-region ADAA shortcuts | Dense FX at 12 notes, output 34,387 → 33,521. | Clip → Fast. Uses exact real-arithmetic shortcuts. Rounding can affect the result, including quantization near Digital thresholds. |
| Whole-output CPU2 pipeline | Dense FX at 20 notes, 116,730 → 115,013. | FX CPU2 → Pipeline. Available for 256-frame Full-rate output with core 2 active. Adds 5.8 ms. The current MASTER applies to the queued block. After a worker failure the app resets affected output histories and renders inline. |
| Fallback integer PM and two-send unrolling | Standalone integer path, 107,555 → 94,689 at eight notes and clean capacity 8 → 10 in the older control. Two-send float unrolling, 80,304 → 77,468 at three notes. | PM Loop selects Integer, Unrolled, or Both for eligible fallback PM. The established fused kernels still take priority. Integer rounds depth and feedback samples. Float unrolling retains the order of addition. |

The four Perf Options are live global controls. They survive patch recall and reset on reboot. Safe and Unsafe retain their previous guard thresholds. Host comparisons verified exact stereo output for the specialized filter and Supersaw fixtures and for the merged compressor. The pipeline simulator verified sample alignment with a 256-frame delay and switching back to immediate output. The 10-second randomized probe checks integer and unrolled PM with and without profiling, and the bounded rounding difference for fast ADAA.

Build EA316B11 uses 429,120 B of flash. Packed SRAM totals 461,976 B of 475,136 B, including 32,284 B of RAM code, 157,952 B of static data/BSS and 271,736 B of pool. It leaves 13,160 B free, including the 8,192 B reserve. Timing and zero-xrun capacity on the combined app are pending a requested FM-1 session.

## M8.9.5 selectable reverb

Classic remains model 0 and uses the original quarter-rate four-line network. At the default 55% Decay, its feedback expression and audio are bit-identical to M8.9.4. The comparison compiled the pre-change engine separately and matched stereo PCM for the impulse, chord, drum-like hit and pad. Plate and Hall use original delay lengths and gains. Room is the least expensive of the three additions.

| Model | Native rate | Network | Arena in use including pre-delay |
| --- | ---: | --- | ---: |
| Classic (0) | 11,025 Hz | Original four-line FDN | 6,144 B |
| Plate (1) | 22,050 Hz | Four input allpasses, two cross-fed tank branches and stereo delay taps | 9,728 B |
| Hall (2) | 11,025 Hz | Eight modulated feedback lines, a Householder reflection, separate LF and HF decay gains, and decorrelated left/right sums | 9,720 B |
| Room (3) | 11,025 Hz | Four parallel damped combs and two stereo output allpasses | 4,132 B |

All models overlay a single 9,728 B int16 arena in the existing FX pool, including up to 90 ms of pre-delay. This adds 3,584 B to the audio rings. Delay, chorus, and string/comb rings keep their dedicated space and can operate concurrently. Switching models drops the old tail and clears read validity through fill counters, so stale ring samples never play and the ISR avoids a full arena clear. FB43F005 uses 436,752 B of flash and 465,964 B of 475,136 B packed SRAM. This includes 32,284 B of RAM code, 158,336 B of static data/BSS and 275,340 B of pool. The 9,172 B free include the 8,192 B reserve. We used the remaining margin for the measured set of models and left the optional fourth addition out.

### FM-1 cost at matched load

Measured on B36014 at 360 MHz, two cores, a 44.1 kHz DAC and 256 stereo frames/block in Unsafe with USB audio active. The isolated test held one sine with MIX 45%, SIZE 55%, DAMP 55% and PRE DELAY 14 ms, plus the default texture controls. Output costs are medians of three trials. Added timer ticks/frame subtract the 1,762-tick dry output pass and divide by 256. Each 24 MHz tick corresponds to 15 CPU cycles. This includes all reverb-stage work, including block preparation and dry/wet blend. Every isolated trial held the note with zero xruns and zero worker failures.

| Model | Output ticks/block | Added timer ticks/frame | Added elapsed cycles/frame |
| --- | ---: | ---: | ---: |
| Classic | 10,942 | 35.9 | 538 |
| Plate | 25,508 | 92.8 | 1,391 |
| Hall | 20,505 | 73.2 | 1,098 |
| Room | 14,855 | 51.1 | 767 |

Before the update the same isolated Classic setting reported 11,126 output ticks versus 2,010 dry in the single baseline measurement. Model 0 remains the default. The conservative Safe estimate charges 7 points for Classic and Room, 16 for Hall and 17 for Plate. Those are allocator weights. The Unsafe timing guard still observes the actual block load.

### Dense PM capacity with reverb

The fixture uses three sine oscillators with all six cross-PM cells at 60%, Moog F1, and no global F3 or distortion. When on, reverb uses MIX 36% and SIZE 62%, with the other controls at their defaults. The boundary counts complete held notes with zero new xruns and worker failures from a staggered note-on ramp. The higher requests trimmed to the guard limit. The separate bulk attack plus replacement stress at the boundary trimmed every model by one note and raised an xrun in Dry, Classic, Hall and Room.

| Output | Total ticks/block at 16 notes | Highest clean held notes | Ticks/block at that boundary |
| --- | ---: | ---: | ---: |
| Dry | 69,019 | 28 | 117,859 |
| Classic | 79,301 | 26 | 119,359 |
| Plate | 94,410 | 22 | 118,760 |
| Hall | 88,649 | 24 | 120,646 |
| Room | 83,496 | 24 | 115,982 |

The device logs include steady timing windows, attack peaks and capacity search results. [Isolated measurements](../build/gravitone-fx2/reverb-isolated/results.jsonl) · [Dense PM sweep](../build/gravitone-fx2/reverb-dense/results.jsonl)

With the patch cap two notes below the held boundaries, eight separately paced Note Ons replaced voices with zero xruns and zero worker failures. The runs held 26 dry, 24 Classic, 20 Plate, 22 Hall and 22 Room before and after the replacement. Peak block times were 112,760, 116,463, 115,323, 118,588 and 112,920 ticks respectively. The installed app-only M8.9.5 retained the four banks and saved settings byte for byte, and the runner restored and verified all 520 original live values.

The host suite checked 10 seconds of randomized controls on each new network, including bounded output, DC, stereo impulse response and stale-ring protection. All 16 stereo audition WAVs are in `build/audition` and packaged with the browser emulator. The four wet-only impulse files use the same fixed playback boost.

## M8.9.6 parameter panel

Build D30D96EA uses 435,120 B of flash, 1,632 B less than M8.9.5. Packed SRAM is 465,964 B of 475,136 B, including 32,284 B of RAM code, 158,336 B of static data/BSS and 275,340 B of pool. The 9,172 B free include the 8,192 B reserve. The bitmap fonts and preblended knob labels live in flash.

A parameter value occupies a 55 × 25 dirty region. A changed bar or rotated enum option occupies a separate 27 × 96 region within the same column. The two can transfer at most 3,967 pixels per column edit, 6.9% of a 240 × 240 redraw. Unchanged regions cause no transfer. Header changes blit their own rectangles. This is measured in pixels from the renderer geometry. LCD bus time remains a hardware check.

The firmware host renderer matched all three supplied PNGs at every RGB565 pixel. A percentage edit and an enum edit with header changes both matched a full redraw. The test compares RGB565 because the hardware panel stores five red bits, six green bits and five blue bits per pixel.

## M8.9.7 preset browser

Build 7060E416 uses 436,080 B of flash and 466,108 B of 475,136 B packed SRAM. This adds 960 B of flash and 144 B of static RAM over M8.9.6. The build leaves 9,028 B free, including the 8,192 B reserve.

A selection change redraws a 192 × 126 list rectangle and a 14 × 117 scrollbar rectangle. Together they transfer 25,830 pixels, 44.8% of a 240 × 240 redraw. The foreground highlight remains on the middle row. Bank changes redraw the screen, and CPU or battery changes redraw their own rectangles. These counts describe the canvas transfer geometry. Physical LCD timing remains unmeasured.

The host simulator loaded sparse banks through the companion protocol and compared all eight supplied screenshots in RGB565. All matched exactly. The three wrap cases also matched forced full redraws.

## M8.9.8 Save Patch

Build 1EF8CA6C uses 437,520 B of flash and 466,268 B of 475,136 B packed SRAM. This adds 1,440 B of flash and 160 B of static RAM over M8.9.7. The build leaves 8,868 B free, including the 8,192 B reserve. RAM code remains at 32,284 B and the pool at 275,340 B.

A name edit transfers a 192 × 22 rectangle (4,224 pixels). Opening or dismissing the overwrite prompt transfers a 192 × 115 rectangle (22,080 pixels). Slot changes repaint the list and scroll bar, with a separate status update when occupancy changes. These are renderer transfer areas. Physical LCD timing remains unmeasured.

All nine supplied references match the host simulator at every RGB565 pixel. Simulated companion transfers verified direct save to an empty slot, cancellation, and confirmed overwrite of only the target slot.

## M8.9.9 list-style Settings

Build FD07FD17 uses 432,272 B of flash and 466,604 B of 475,136 B packed SRAM. This saves 5,248 B of flash and adds 336 B of static RAM over M8.9.8. The 8,532 B free include the 8,192 B reserve. RAM code remains at 32,284 B and the pool at 275,340 B.

Tab and Bluetooth submenu transitions repaint the 240 × 240 screen. Stable tabs update dirty rows in 192 × 24 regions, the scroll indicator separately and the CPU and battery in their own header regions. The simulator verified Bluetooth scan, connect, incoming notes, disconnect and return to MIDI. Physical LCD and radio timing remain unmeasured.

## M8.9.10 modulation preparation

Build 7E165497 uses 434,164 B of flash and 464,268 B of 475,136 B packed SRAM. This frees 2,336 B of SRAM relative to M8.9.9 and leaves 10,868 B free, including the 8,192 B reserve. The 32 prepared voice configurations shrink from 34,176 B to 29,568 B. The per-voice modulation cache keys use 2,688 B.

The B36014 A/B ran with USB audio active, Full quality, 44.1 kHz and 256-frame blocks. The table shows steady 24 MHz timer ticks per block at the same sounding load. Control timing includes MIDI, arpeggiator and modulation preparation. Each row recorded zero xruns and zero worker failures.

| Fixture | Guard | Notes | Control ticks before → after | Total ticks before → after |
| --- | --- | ---: | ---: | ---: |
| C017 | Safe | 3 | 8,570 → 4,837 | 98,217 → 92,550 |
| C017 | Unsafe | 4 | 8,717 → 4,418 | 96,534 → 91,750 |
| C085 | Unsafe | 4 | 6,458 → 6,530 | 100,173 → 100,069 |
| C097 | Unsafe | 2 | 6,644 → 6,264 | 81,215 → 80,153 |
| C113 | Unsafe | 2 | 6,810 → 7,101 | 103,215 → 103,957 |
| Velocity, key and random modulation fixture | Safe | 4 | 7,885 → 3,634 | 57,745 → 53,420 |
| Velocity, key and random modulation fixture | Unsafe | 8 | 11,004 → 4,035 | 106,032 → 99,238 |

The first candidate reused base coefficients but still decoded every voice every block and showed little whole-block savings. The shipped cache skips the decode and preparation when the clamped destination values match exactly. The largest measured control reduction was 63%. The largest whole-block savings were on the per-voice fixtures. The macro-only patches had little change. Requests of 2, 4 and 8 produced the same sounding counts in both builds. C113 still recorded one xrun in each build on the four- and eight-note overload requests.

The host simulator produced 256 bit-identical stereo WAVs from all 128 Bank C patches at both engine rates, including changes to macros and cutoff during held notes. Host and web tests passed. The app-only update booted on the FM-1. Readback verified all four banks and the saved settings, and restored the original slot and all 525 live values. [Device logs and PCM comparison](../build/mod-prep)

## M8.9.11 Full-quality render kernels

Build A6565769 uses 439,364 B of flash and 464,780 B of 475,136 B packed SRAM. RAM code is 32,768 B. The build leaves 10,356 B free, including the 8,192 B reserve. The first implementation duplicated the mono and stereo RAM loops, leaving only 6,132 B free. The shared loop passes the packed SRAM and RAM call-graph checks.

The initial host sweep profiled all 128 Bank C patches and the other stored patches. For the matched comparison below, each row uses the median of five host runs with eight MIDI notes requested, Unsafe, Full and 44.1 kHz. The host executes the lanes sequentially. These figures measure host workload and do not establish FM-1 capacity or real-time deadline margins.

| Stored fixture | Sounding notes in host | Total host ticks before → after | Host change |
| --- | ---: | ---: | ---: |
| C011 Formant and Sine | 8 | 3,280 → 2,558 | −22% |
| C034 Full Supersaw stack | 8 | 5,180 → 4,176 | −19% |
| C087 Full Supersaw stack | 8 | 5,144 → 4,487 | −13% |
| C090 Formant stack | 8 | 5,396 → 4,895 | −9% |
| C112 parallel PM | 8 | 7,297 → 6,754 | −7% |
| C119 parallel PM | 8 | 8,114 → 7,634 | −6% |
| C124 Formant with parallel PM | 8 | 8,680 → 8,000 | −8% |

Six Full stack fixtures and seven parallel PM fixtures in the matched sweep went from general voice blocks to the new paths. D011, D012 and D015 retained their existing paths. The rejected mixed PM/XMOD trial was roughly flat across the test set. Realtime voice capacity and xrun counts for this build remain to be measured on the FM-1. [Host profiles](../build/voice-kernels)

The host simulator rendered all 128 Bank C patches at both engine rates through note attacks, live cutoff changes, held oscillator-model changes and release. All 256 stereo WAVs matched M8.9.10 bit for bit. The host suite, web emulator, installer and Patch Manager tests passed.

## M8.9.12 Safe dry voice budget

Build 1395A71A uses 440,132 B of flash and 464,780 B of 475,136 B packed SRAM. RAM code remains at 32,768 B. The 10,356 B free include the 8,192 B reserve.

The calibrated caps use historical M8.8 B36014 timings with USB audio active. The evidence column shows a clean held load from that run and the cumulative peak at its active-copy count, in 24 MHz ticks. The bracket includes attacks through the paced note-on request. The cumulative peak can include earlier work at that count. These figures do not establish burst safety on M8.9.12. The timing guard retains the existing 78% threshold of about 108,655 ticks.

| Fixture | Historical clean load and peak at that count | Safe sounding notes in host before → after |
| --- | ---: | ---: |
| D001 single Sine | 24 at 70,357 ticks | 17 → 20 |
| D002 single Triangle | 16 at 69,160 ticks | 9 → 14 |
| D003 Pulse plus sine sub | 16 at 98,984 ticks | 8 → 12 |
| D004 Saw with key follow and filter envelope | 16 at 99,445 ticks | 7 → 10 |
| D005 Saw and Saw Blend with filter envelope | 8 at 102,351 ticks | 6 → 8 |

The calibrated paths require 44.1 kHz Full, two cores at stock speed or faster, one copy per note, and dry Moog routing within the measured resonance ranges. Glide, arp, modulation routes, active FX, noneligible transitions and resource limits keep the ordinary policy. The simulator used the stored fixtures and raised their patch and global ceilings to expose the allocator differences. Repeat attacks and live changes verified that the ordinary limit can be reapplied before rendering. D009 and D015 kept their old host limits. Unsafe keeps its existing policy. No DSP equations changed. The new note limits can change which notes survive stealing in Safe.

### M8.9.12 B36014 verification

The app-only update replaced M8.9.10 with M8.9.12 on the owner's B36014 FM-1. Both runs used two cores at 360 MHz, Full quality at 44.1 kHz, USB audio capture, and the same stored patch values with the patch and global ceilings raised to 32. The new counts survived paced note-ons, a burst from silence, an eight-note replacement burst and three chord retriggers.

| Patch | Safe notes before → after | Highest measured attack ticks on M8.9.12 |
| --- | ---: | ---: |
| D001 Sine | 17 → 20 | 80,565 |
| D002 Triangle | 9 → 14 | 72,314 |
| D003 Pulse plus sub | 8 → 12 | 87,046 |
| D004 Keytracked saw | 7 → 10 | 59,715 |
| D005 Saw stack | 6 → 8 | 73,089 |

All 28 post-update trials recorded zero new xruns and zero second-core failures. Enabling reverb or glide while holding 14 notes on D002 returned the cap to eight and left eight sounding notes. Turning reverb or glide off restored the 14-note cap. D009 and D015 retained the same tested Safe limits and note counts. The matched Unsafe checks on D001, D002, D009 and D015 also kept their caps and sounding counts.

Readback verified all four banks and saved settings byte for byte. The runner restored slot D012 and all 525 pre-update live values. [Device baseline](../build/safe-budget/before-device/results.jsonl) · [Device results](../build/safe-budget/after-device/results.jsonl)

## M8.9.13 Plate and Hall processing

Build 2E830E76 uses 445,860 B of flash and 464,796 B of 475,136 B packed SRAM. This adds 16 B of static RAM over M8.9.12. RAM code remains at 32,768 B. The 10,340 B free include the 8,192 B reserve.

Plate and Hall choose their model loops once per block. Static taps, pre-delay positions, and input, damping and diffusion coefficients are prepared before the loops. Modulated taps still calculate the same position at each internal-rate step. The tuning cache invalidates when room, decay, damp or model changes. All 16 stereo audition renders match M8.9.12 PCM bit for bit. A host test also compares the block and serial stereo paths sample for sample with changing controls, model transitions and varying block lengths.

### M8.9.13 B36014 verification

The app-only update replaced M8.9.12 with M8.9.13 on the B36014 FM-1. The A/B used two cores at 360 MHz, Unsafe, 44.1 kHz Full and 256-frame blocks with USB audio active. The isolated fixture held a sine note with MIX 45%, SIZE 55% and 14 ms of pre-delay. The dense PM fixture used all six cross-PM cells, Moog F1, the selected reverb at MIX 36% / SIZE 62% and the default modulation depth.

| Fixture | Output ticks/block before → after | Total ticks/block before → after |
| --- | ---: | ---: |
| Plate, isolated | 25,041 → 24,218 | 33,319 → 32,667 |
| Hall, isolated | 20,451 → 18,528 | 29,192 → 26,950 |
| Plate, isolated with modulation at zero | 25,263 → 23,703 | 33,791 → 32,424 |
| Hall, isolated with modulation at zero | 20,158 → 17,481 | 28,740 → 25,921 |
| Plate, 16 dense PM notes | 26,339 → 24,280 | 95,491 → 92,461 |
| Hall, 16 dense PM notes | 20,631 → 19,056 | 89,331 → 87,528 |
| Plate, 22 dense PM notes | 25,708 → 24,515 | 118,310 → 117,309 |
| Hall, 24 dense PM notes | 20,773 → 19,063 | 121,915 → 119,897 |

The clean held boundaries remained 22 notes for Plate and 24 for Hall. The updated build also exercised live size, decay, damping, pre-delay, diffusion, modulation and low-cut edits at 16 dense PM notes for both models with zero xruns and zero second-core failures. Dry, Classic and Room passed their matched one-note regressions with zero xruns.

An unrestricted bulk attempt with Plate and 22 requested notes reported one xrun as additional Note Ons could increase the active count. With explicit patch caps of 22 for Plate and 24 for Hall, eight paced replacements held the full counts with zero xruns and zero second-core failures. The runner restored slot D007 and verified all 525 original live values, saved settings and banks. [Hardware logs and backup verification](../build/reverb-speed)

## M8.9.14 second-core voice handoff

Build 4B6ABD46 uses 445,512 B of flash and 463,260 B of 475,136 B packed SRAM. It frees 1,536 B of SRAM relative to M8.9.13. RAM code is 32,036 B. The 11,876 B free include the 8,192 B reserve. Each worker rollback snapshot holds 600 B of mutable voice state, compared with a 648 B full voice. The 16 snapshot slots save 768 B. String and Comb retain their existing ring rollback buffers and the full concurrent ring capacity.

The B36014 A/B used the same diagnostic image on both sides at 360 MHz, Unsafe, 44.1 kHz Full and 256-frame blocks, with USB audio active. The counters below use elapsed 24 MHz ticks per block. The post-join column measures copying completed worker state back. The two-tick reading for the direct renderer is timer overhead. String and Comb still checkpoint their existing rings.

| Fixture | Lane selection | Voice snapshot | Ring checkpoint | Post-join copy | Total ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| Dry, 24 notes | 281 → 23 | 999 → 981 | 445 → 9 | 1,036 → 2 | 67,114 → 65,604 |
| Dense PM, 28 notes | 490 → 49 | 1,141 → 1,071 | 612 → 7 | 962 → 2 | 117,376 → 114,688 |
| String, 8 notes | 129 → 9 | 283 → 388 | 560 → 585 | 346 → 2 | 90,656 → 90,977 |
| Comb, 8 notes | 209 → 19 | 363 → 404 | 586 → 651 | 276 → 2 | 80,093 → 80,097 |

The 28-note dense PM load used 2.3% fewer total ticks. The shared-unison fixture at eight notes and 24 copies went from 36,680 to 34,952 ticks. String and Comb were effectively flat at the measured loads. Three repeated eight-note dry comparisons took 24,680 → 24,118 median ticks. The trial originally held 28 notes on a 30-note dense PM request. The revised path held all 30 without xruns in that trial, while requests of 29 and 32 settled at 28.

All 256 stereo host renders of Bank C at both engine rates matched M8.9.13 bit for bit. An injected host worker failure after String and Comb ring writes produced the same PCM as successful offload, at both engine rates. Host tests and the web emulator, installer and Patch Manager tests passed.

### M8.9.14 B36014 release verification

The final app-only build held 32 dry notes and 28 dense PM notes in Unsafe. At 28 dense PM notes it used 114,957 ticks per block, about 2.1% below the original handoff in the diagnostic build. Four release repetitions at a 30-note request each settled at 28. The isolated 30-note diagnostic result therefore remains a trial observation.

Paced replacements held 24 and 26 dense PM notes, and eight notes each with String and Comb. Safe held 20 dry notes. All 27 release runs recorded zero new xruns and zero second-core failures. The runner restored slot B128 and all 525 live values, and verified saved settings and all four banks byte for byte. [Diagnostic and release measurements](../build/worker-handoff)

## M8.9.15 velocity-sensitive amp envelopes

The general voice renderer prepares the attack, decay and release durations and the velocity gain once per voice block when velocity is the only extension. A steady contour can reuse its amplitude. Stage boundaries use the original contour step so fractional time carries into the next stage exactly as before. Delay, hold, key tracking, slopes, looping and retrigger continue to use the original contour.

The FM-1 B36014 A/B used 44.1 kHz Full, two cores at 360 MHz, USB audio active and 256-frame blocks. At matched sounding loads, each measured row finished with zero new xruns and zero second-core failures. The sampled AMP ticks include the stage timer and the sample gain work, and use the 24 MHz diagnostic clock.

| Bank C patch and load | Unsafe total ticks/block, before → after | Sampled AMP ticks/sample, before → after |
| --- | ---: | ---: |
| C001, 4 notes | 59,996 → 51,263 | 23.5 → 6.7 |
| C017, 4 notes | 92,030 → 82,868 | 25.6 → 10.8 |
| C071, 4 notes | 109,506 → 99,322 | 23.5 → 8.5 |
| C113, 2 notes | 101,788 → 96,098 | 24.4 → 9.5 |
| C115, 2 notes | 105,208 → 100,321 | 23.2 → 8.2 |
| Dry control, 8 notes | 24,206 → 24,144 | Dedicated RAM kernel |

Safe took 60,148 → 51,928 ticks on C001 at four notes, 64,365 → 59,074 on C017 at two notes and 76,783 → 70,417 on C071 at two notes. With eight notes requested, C071 went from two to three sounding notes. Safe held the same counts on C001, C011, C017, C113 and C115 at that request.

In Unsafe, the baseline settled at six voices on C001 and four on C017 when requested to hold eight. The envelope trial held eight on C001 and six on C017 across three repeated runs each, including eight paced note replacements at each respective cap. Each repetition had zero new xruns and zero second-core failures. An eight-note request on trial C017 produced one xrun before it settled at six. C071 held four at the same eight-note request with zero xruns, compared with one on the baseline. C113 and C115 held two and each still overran on a three-note request through the general renderer.

All 256 stereo renders of the 128 Bank C patches and all four focused velocity and live-edit renders were bit-identical at both engine rates. The focused runs swept MIDI velocities 1–127 and exercised sustain, release, delay/hold edits, and AMP as a cutoff source. The host regression compares the optimized and reference envelope state sample by sample at both rates.

The second trial also let eligible velocity-only voices use the existing ordered parallel PM renderer. At two sounding notes in Unsafe, the median of three runs dropped from 96,218 to 91,604 ticks on C113 and from 99,449 to 95,074 on C115. The diagnostics reported specialized blocks in place of general blocks, with zero xruns and zero second-core failures at that load. Both patches held one note in Safe and two in Unsafe. At three requested notes in Unsafe, C113 fell back to two without an xrun in this trial. C115 still logged one xrun before falling back to two. The final PCM comparison includes the parallel PM change.

Build 9DF694DB uses 446,136 B of flash, up 624 B from M8.9.14. Packed SRAM stays at 463,260 B of 475,136 B, including 32,036 B of RAM code. The 11,876 B free include the 8,192 B reserve. [A/B logs and original device state readback](../build/velocity-amp)

The installed build repeated the gains at eight sounding notes on C001 and six on C017 in Unsafe, and three on C071 in Safe. The dry fixture held 32 in Unsafe and 20 in Safe. Dense PM held 28 in Unsafe. All 26 held-note and paced replacement runs at the listed limits completed with zero new xruns and zero second-core failures. Readback verified the restored B128 slot and all 525 live values, saved settings and four banks.

## M8.9.16 dual-core voice balance

The equal-cost scheduler gives the worker the extra dry sine voice at odd loads. For eligible Full-rate dense PM, it also moves one slot to the worker at odd loads from 21 to 29 and at 28 and 30. The 30-note split is 14 on the primary and 16 on the worker, within the 16 rollback slots. Per-voice modulation, shared filters and idle tails can still use the existing cost and group scheduler. The same join, rollback, output chain and timing limits apply.

The B36014 A/B used one diagnostic image at 360 MHz, 44.1 kHz Full and 256-frame blocks with USB audio active. Each row held the listed note count with zero xruns and zero worker failures. Times are 24 MHz ticks per block. The 28-note and 21-note effects rows include paced replacements. The 30-note comparison uses the three held runs per split.

| Fixture | Primary/worker voices | Primary ticks | Worker ticks | Total ticks |
| --- | ---: | ---: | ---: | ---: |
| Dense PM, 27 notes, Unsafe | 14/13 → 13/14 | 110,030 → 102,335 | 91,866 → 99,016 | 115,162 → 107,657 |
| Dense PM, 28 notes, Unsafe | 14/14 → 13/15 | 110,058 → 102,118 | 98,884 → 105,785 | 115,249 → 111,010 |
| Dense PM, 30 notes, Unsafe | 15/15 → 14/16 | 117,820 → 109,926 | 105,723 → 112,752 | 123,192 → 118,066 |
| Dense PM and F3, distortion and reverb, 21 notes, Unsafe | 11/10 → 10/11 | 87,287 → 79,338 | 71,484 → 78,336 | 112,772 → 104,489 |
| Dry sine, 3 notes, Safe | 2/1 → 1/2 | 11,040 → 5,905 | 5,324 → 9,737 | 14,290 → 12,702 |
| Dry sine, 5 notes, Safe | 3/2 → 2/3 | 16,101 → 10,935 | 9,792 → 14,323 | 19,295 → 17,824 |

The original scheduler settled at 28 notes on three paced 30-note requests. Moving only the odd extra voice let the 29th note through and reached 30 in three held trials. It only reached 30 once in the separate replacement series and fell back to 29 after replacements in that run. The 14/16 split held all 30 throughout three runs of eight paced replacements, with a median of 118,325 ticks across those held and replacement samples. A burst of 30 simultaneous Note Ons remained a separate stress limit.

Build 2A744171 uses 446,472 B of flash and 463,292 B of 475,136 B packed SRAM, up 336 B of flash and 32 B of SRAM from M8.9.15. RAM code is 32,036 B. The 11,844 B free include the 8,192 B reserve. [Raw timing, split and restoration logs](../build/core-balance)

All 256 stereo Bank C renders matched M8.9.15 bit for bit at both rates. In 23 targeted comparisons that included the new dense and dry splits, replacements, live PM and cutoff edits, and F3, distortion and Hall reverb, the maximum difference was one 16-bit PCM step and the maximum RMS difference was 0.156 steps. The changed additions are in the lane sums. Host checks verified the selected splits, the worker slot limit, and the original split after live switches to half-rate or XMOD. Worker rollback, the web emulator, the installer and the patch editor tests passed.

The installed build held 30 dense PM notes through all three paced replacement runs at a median of 118,500 ticks. Live PM depth and oscillator fine-tune edits held 29 and 30 notes. At 19 dry notes in Safe, ticks fell from 55,890 on M8.9.15 to 50,464 on M8.9.16. The installed build also held 20 dry notes in Safe, 32 dry notes in Unsafe and 22 dense PM notes with F3, distortion and reverb in Unsafe. All 38 paced or live-edit runs completed with zero xruns and zero second-core failures. Two separate 30-Note-On bursts each logged one xrun and settled at 29, as did both original-split burst trials. The runner verified all four banks, saved settings, slot B128 and all 525 live values after restoration.

## M8.9.17 oscillator-specific XMOD

The settled Triangle, Pulse, FM 2OP, Phase Distortion and Fold paths retune only the values each oscillator uses. Phase accumulation, the cubic pitch factor, the previous-sample matrix feedback, BLEP and BLAMP corrections, and the DC updates use the existing arithmetic. A model crossfade continues to feed both oscillators a fully retuned frame. The Fold triangle source still uses the corrected Triangle.

The B36014 A/B ran with USB audio active at 360 MHz, 44.1 kHz Full and 256-frame blocks on the same diagnostic image. The oscillator counter measures the sampled XMOD carrier render and includes the two timer reads. Measurements use 24 MHz ticks. All rows held the stated load with zero new xruns and zero worker failures.

| Unsafe fixture | Sounding notes | Total ticks/block, before → after | Sampled XMOD ticks/carrier, before → after |
| --- | ---: | ---: | ---: |
| Triangle receiving XMOD | 6 | 100,346 → 83,396 | 37.3 → 18.9 |
| Pulse receiving XMOD | 6 | 100,744 → 84,887 | 40.9 → 20.8 |
| Triangle and Pulse exchanging XMOD | 4 | 84,981 → 63,306 | 38.9 → 19.3 |
| FM 2OP receiving XMOD | 4 | 71,845 → 59,846 | 45.3 → 22.8 |
| Phase Distortion receiving XMOD | 4 | 68,416 → 60,250 | 40.2 → 23.1 |
| Fold receiving XMOD, sine source | 4 | 71,641 → 59,251 | 44.0 → 21.2 |
| Fold receiving XMOD, triangle source | 4 | 71,678 → 61,192 | 46.3 → 24.2 |
| Stored D016 Gravity Engine | 2 | 111,238 → 105,133 | 42.3 → 22.9 |

With eight notes requested, the individual Triangle and Pulse fixtures each held eight instead of six. At a seven-note request the combined Triangle and Pulse fixture moved from four to seven. D016 routes XMOD to Phase Distortion and PM to FM 2OP and Fold. D016 still held two in Unsafe. The four-note overload settled at two with one xrun on each version. Safe held three on the individual Triangle and Pulse fixtures and one on D016, with lower ticks.

The conditional reciprocal trial skipped division away from BLEP and BLAMP edges. It cost about 1,842 more block ticks on Triangle at six notes and 6,517 more on triangle-source Fold at four. It yielded no clean capacity gain. The selected paths compute the original reciprocal whenever the model uses it.

Build 13477873 uses 451,272 B of flash, up 4,800 B. Packed SRAM is 463,292 B of 475,136 B and RAM code is 32,036 B. The 11,844 B free include the 8,192 B reserve. [Hardware logs and audio comparisons](../build/xmod-model)

The final host build matched all 258 stereo Bank C and D016 comparison renders and all 40 targeted renders bit for bit. The targeted fixtures used mixed PM and XMOD, narrow and wide Pulse settings, high and low notes, model fades through Sync and String, and both engine rates and quality settings. The simulator's overload guard uses wall-clock timing, so the final PCM comparison ran separately from compilation and other host tests. The DSP regression compared each of the five model outputs, phase and feedback state against a fully retuned frame under ten seconds of randomized XMOD. Existing oscillator alias tests, host simulation, the web emulator, installer and Patch Manager tests passed.

The installed build held and replaced eight notes on both individual waveforms, the combined Triangle and Pulse fixture, and each of the four FM 2OP, Phase Distortion and Fold fixtures. D016 held and replaced two notes in Full-rate Unsafe and held three at half rate. At two held notes, the installed D016 build used a median of 106,216 ticks versus 109,628 on M8.9.16. The previous dense PM fixture still held and replaced 30 notes in Full-rate Unsafe. The 45 final hardware runs recorded zero xruns and zero second-core failures. The runner verified all four banks, saved settings, slot C058 and all 525 live values after restoration.

## M8.9.18 same-block voice and reverb overlap

The measured path handles dense all-sine PM with a static Moog F1 and Plate or Hall as the only active effect, at Full rate from 18 active voices. The primary emits the previous 64-frame slice while the worker renders its portion of the next. Voice coefficients, integer oscillator phases, reverb taps and the gain ramp carry across all four slices of the 256-frame callback. Audio is emitted in the original callback. The existing per-voice modulation, F3, distortion, Lite mode and queued CPU2 FX paths remain available through the normal renderer.

The worker receives two extra slots for Plate and one for Hall, within its 16 slots. A 64-frame job checkpoints only the voice fields it writes. The checkpoint uses the ordinary worker rollback area. The primary consumes a slice after that slice has joined. If the next job fails, its voice state is restored and that slice is rendered again, with all earlier reverb ring writes still valid.

The B36014 A/B ran at 360 MHz on both cores, 44.1 kHz Full in Unsafe, with USB audio active. The before and after rows are from the same diagnostic image. The time values are 24 MHz ticks per 256-frame block. All matched rows were clean at their stated load.

| Fixture | Primary/worker slots, before → after | Total ticks/block, before → after |
| --- | ---: | ---: |
| Plate, 20 notes | 10/10 → 8/12 | 106,919 → 93,649 |
| Plate, 24 notes | 12/12 → 10/14 | 122,865 → 109,966 |
| Hall, 20 notes | 10/10 → 9/11 | 100,424 → 93,048 |
| Hall, 24 notes | 12/12 → 11/13 | 116,472 → 108,688 |

With 26 notes requested, the original schedule settled at 23 on Plate and 25 on Hall in the matched sweep. The selected schedules held all 26 at 116,639 ticks on Plate and 110,994 on Hall. At 24 notes the original Plate schedule fell to 23 after paced replacements, while the 64-frame Plate trial held all 24. At 20 notes the best 128-frame Plate trial took 97,585 ticks. The F3 and distortion trials sometimes improved at 20 notes, but some schedules dropped sounding notes. Those combinations keep the existing channel-split output path.

The same-split diagnostic renders matched bit for bit at both slice sizes. Every injected worker failure replayed to identical PCM. The final output matched the old F3 and distortion fixtures bit for bit. The rebalanced Plate and Hall fixtures differed by at most one 16-bit PCM step, with a maximum RMS difference of 0.159 steps, from the revised order of voice sums. Host simulation, the web emulator, the installer and the patch editor tests passed.

Build B83CEC81 uses 459,560 B of flash and 466,256 B of 475,136 B packed SRAM, up 8,288 B of flash and 2,964 B of SRAM from M8.9.17. RAM code is 32,036 B. The 8,880 B free include the 8,192 B reserve. [Device timing, audio comparisons and checkpoints](../build/fx-overlap)

The installed build held and replaced 26 notes on both reverbs in three repetitions each. Including held and replacement samples, Plate took a median of 118,362 ticks with an 11/15 split and Hall 116,254 with a 12/14 split. Live reverb edits kept 20 notes sounding on both algorithms. The F3 and distortion fallback held and replaced 20 notes, and dry dense PM held and replaced 30. Safe held three notes with each reverb through its existing renderer. All 34 runs reported zero xruns and zero second-core failures. Device readback verified B128, all 525 live values, saved settings and all four banks after restoration.

The 258 Bank C and D016 comparison renders were bit-identical at both sample rates in the isolated host pass.

## M8.9.19 String and Comb voice loops

The uncoupled single-filter renderer keeps each eligible ring cursor and feedback state local for the block. The String excitation counter enters the seeded fill path only while the tuned delay needs it, then reads the same fractional allpass tap. Static F1 Comb prepares its fractional position, damping and polarity once per block. The two paths share tap and feedback arithmetic with the sample renderer. They commit state at block end and keep one write per rendered sample, so the existing worker checkpoints cover the same ring windows. String model fades, moving PM/XMOD taps, and modulated or ramping Comb coefficients use the sample path.

The B36014 A/B ran on the same diagnostic image with two cores at 360 MHz, 44.1 kHz Full in Unsafe, and USB audio active. The values are 24 MHz ticks per 256-frame block. All matched rows finished with zero new xruns and zero worker failures.

| Fixture | Sounding notes | Total ticks/block, before → after |
| --- | ---: | ---: |
| String | 8 | 89,439 → 68,993 |
| Comb | 8 | 79,003 → 63,183 |
| String through Comb | 8 | 90,197 → 59,792 |
| D007 Cedar Keys | 6 | 102,430 → 85,561 |
| C075 | 4 | 90,908 → 79,014 |

At the larger requests, String held 14 where the original loop settled at 10, and Comb held 16 where it settled at 12. String through Comb moved from 10 to 12 with 12 requested. The shared 24-ring pool supplies two rings per voice for that patch. D007 held eight on the trial and six on the original schedule, which logged one xrun on the eight-note request. C075 held six on the trial and four on the original.

The original Safe caps admitted the same counts with either loop. At seven sounding String notes the matched result was 87,105 → 68,328 ticks. At six Comb notes it was 61,774 → 49,058, and at five notes through both rings it was 69,184 → 45,440. D007 and C075 held four in both configurations and used fewer ticks.

The isolated host comparison matched all 258 stereo Bank C and D016 renders, and all 18 targeted String and Comb renders and their worker replays, bit for bit at both rates. The targeted fixtures exercised retuning, fill, PM and XMOD fallback, delayed feedback, oscillator fades and note replacement. Ten seconds of random retuning also matched the sample renderer's output, cursor, feedback state and complete ring contents. The existing oscillator, host, web emulator, installer and Patch Manager tests passed.

Build DA085C28 uses 467,256 B of flash, up 7,696 B. Packed SRAM is 466,256 B of 475,136 B and RAM code is 32,036 B. The 8,880 B free include the 8,192 B reserve. The 4,096 B second-core stack and ring pool are the existing allocations. [Device timing and audio comparisons](../build/delay-voices)

The installed build repeated the gains through paced replacement at 14 String notes, 16 Comb notes, 12 String-through-Comb notes, eight D007 notes and six C075 notes. Larger requests settled at 14 on String and 16 on Comb. Live String retuning and Comb cutoff changes held six notes, and the keyed Comb and String XMOD fallback each held four. The existing loads still held 30 notes on dry dense PM and 26 with either Plate or Hall. All 53 final runs recorded zero xruns and zero second-core failures. Peak worker stack use was 2,904 B out of 4,096 B. Readback verified the restored C122 slot, all 525 live values, the saved settings and all four banks.

## M8.9.20 Safe calibration for complex patches

Measured build 70D99637 against M8.9.19 on B36014 with USB audio active, two cores at 360 MHz and 44.1 kHz Full. Times are 24 MHz ticks per 256-frame block. The held-note runs asked for at least 24 notes. The replacement runs played at the new cap and added eight more note-ons at a paced interval. The burst runs crowded the note-ons at high and low pitches, with coarse tuned up or down 24 semitones.

| Fixture | Sounding notes in Safe, before → after | Held ticks/block, before → after at those counts | Highest paced attack | Highest burst attack |
| --- | ---: | ---: | ---: | ---: |
| One Full Supersaw through F1 | 8 → 9 | 82,711 → 92,092 | 96,501 | 103,929 |
| One Formant through F1 | 8 → 10 | 69,991 → 86,774 | 90,940 | 98,461 |
| Mutual sine/triangle PM through parallel F1/F2 | 2 → 4 | 37,533 → 68,440 | 76,292 | 84,309 |
| Dense six-cell PM and Plate | 3 → 16 | 44,484 → 93,585 | 99,156 | 111,599 |
| Dense six-cell PM and Hall | 3 → 16 | 38,862 → 86,672 | 93,206 | 105,270 |

Safe retains its 108,654-tick target and the device deadline is about 139,320 ticks. Plate stepped down to 15 on both extreme bursts. The other fixtures held the listed capacities through those bursts. The ten-note Supersaw trial crossed the Safe target on bursts, so the installed cap is nine with four voices on the primary core and five on the worker. Formant and the parallel PM fixture retained timing margin at their chosen caps. The resonant Plate and Hall trials crossed the Safe target at 16, so the new dense PM profiles require zero resonance. Both final resonant fixtures admitted three notes.

The measured allowance requires the eligible Full-rate render topology, both cores, and the ordinary patch and global ceilings. The app checks it before MIDI admission and again before rendering. Switching Supersaw to Formant while held withdrew the extra credit and reduced 9 → 8. The existing oscillator crossfade reached 129,332 ticks during that edit. Enabling glide on Formant reduced 10 → 8, adding F3 to parallel PM reduced 4 → 2, and the combined cutoff/F3 edit on dense PM with reverb reduced 16 → 2. C113, C115, D015 and D016 each retained one note with their stored settings. Their multiple effects and modulation routes remain on the ordinary budget.

The DSP equations and parameter defaults are unchanged. All 258 stereo Bank C and D016 comparisons in Unsafe were bit-identical. Six targeted host comparisons through held and replacement notes at matched capacities were also bit-identical, including the nine-note Supersaw worker split. Safe can admit, steal or release different notes at the new limits. The device tests measured timing and sounding note counts over USB.

All 45 installed-build device runs logged zero xruns and zero second-core failures. The Unsafe regression runs held and replaced 30 dry dense PM notes and 26 with either Plate or Hall. Peak worker stack use was 2,676 B of 4,096 B. Final readback verified C122, all 525 live values, the saved settings and all four banks.

The build uses 468,328 B of flash, 1,072 B more than M8.9.19. Packed SRAM is 466,272 B of 475,136 B, including 32,036 B of RAM code, 158,884 B of data and BSS, and a 275,340 B pool. Free SRAM is 8,864 B including the 8,192 B reserve. [Device timing, audio comparisons and build logs](../build/safe-complex)

## Performance candidates after M8.9.20

The app-only comparison builds each enabled one candidate. The combined trial image was used for host integration checks.

| Candidate | App image | Total SRAM | RAM code |
| --- | ---: | ---: | ---: |
| Trial control | 468,264 B | 466,272 B | 32,036 B |
| D016 mixed voice loop | 464,472 B | 466,272 B | 32,036 B |
| Full Supersaw and Formant | 468,804 B | 466,752 B | 32,528 B |
| Plate and Hall frame groups | 488,808 B | 466,272 B | 32,036 B |
| Compact prepared flags | 468,008 B | 465,440 B | 32,036 B |
| Same-block front FX overlap, 64 frames | 468,648 B | 466,432 B | 32,036 B |
| Combined, build 908501BF | 486,020 B | 466,080 B | 32,528 B |

The compact trial saves 832 B of SRAM by packing the small flags in prepared render parameters. Packing filter fields as well increased device RAM code, so the final candidate keeps the filter fields at their original widths. The combined build leaves 9,056 B free, including the 8,192 B reserve.

Host captures matched the control bit for bit for D016 through routing and oscillator edits, Full Supersaw and Formant through shape edits, Plate and Hall through tap and modulation edits, and four stored patches with compact parameters. The combined build matched all 258 Bank C and D016 captures at both engine rates. At 20 held dense PM notes with F3, Hard distortion and Classic, Plate or Hall, all three slice widths stayed within one 16-bit PCM step of the control. Injecting a failure at each slice reproduced that candidate's successful audio exactly. Slicing can change the order of the voice sums. The overlap candidate extends the dense sine kernel to the front FX chain. D015 and D016 retain their voice topology and serve as workload regressions for that candidate.

Device acceptance uses Full 44.1 kHz in both guard modes. Compare matched sounding notes and search the clean capacity through held notes, replacements and live edits. Retain a DSP trial after at least one additional clean sounding note or a repeatable 10% reduction in total block ticks at the same load, with zero xruns and zero worker failures. [Comparison packages and logs](../build/perf-next)

### B36014 device comparisons

The device ran Full 44.1 kHz at 360 MHz on two cores with USB audio open. The table shows elapsed 24 MHz ticks per 256-frame block at matched sounding loads. Replacement counts are the highest tested counts that survived the full paced replacement run.

| Candidate | Matched timing | Capacity and disposition |
| --- | --- | --- |
| D016 mixed voice loop | Two Unsafe notes, 110,730 → 102,955 ticks (−7.0%) | One Safe and two Unsafe with either loop. A three-note Unsafe request added one xrun on each build. Below the release threshold. |
| Full Supersaw | Nine Safe notes, 91,860 → 88,705 ticks (−3.4%). Twelve held Unsafe notes, 120,910 → 118,995 ticks. | Safe held nine. Unsafe held 12 on both builds, and paced replacement improved from 11 to 12 in the first comparison. |
| Full Formant | Twelve Unsafe notes, 101,964 → 103,275 ticks (+1.3%) | Both held and replaced 12 in Unsafe and 10 in Safe. Retain the original path. |
| Same-block front FX overlap | At 20 Unsafe notes, Classic was 5–7% slower across all three widths and Hall was 5–10% slower. Plate was within 1% at 32 and 64 frames. | Classic still replaced 22 and Hall 20. Plate replaced 20 on the baseline and 18–20 in the trials. The existing output path can split F3 across cores. The trial uses core 2 for voices during this stage. Retain the original path. |
| Plate and Hall frame groups | At 28 Hall notes in Unsafe, 121,411 → 115,302 ticks (−5.0%). At 26 Plate notes, 118,885 → 118,158 (−0.6%). | Both held and replaced 16 in Safe. Unsafe held and replaced 26 with Plate and 28 with Hall. Below the release threshold. |
| Compact prepared flags | Matched load changes ranged from −1.4% to +2.0% on C017, C097, C113 and D016. | Capacity matched the baseline. Saves 832 B of SRAM for the Supersaw build. |

Exploratory overloads on D016, Plate and C113 logged xruns on both the original and trial builds. Safe live reverb edits on the dense PM fixtures, and the Unsafe live FM edit on D016, ran without xruns at their tested loads. The runner verified slot B128, all 525 live values, the settings file and all four banks after restoring M8.9.20 from the seven-candidate comparison. [Device comparison log](../build/perf-next/device-session.log)

### M8.9.21 release

The installed build enables the Full Supersaw candidate and prepared flag compaction. The separate Formant change remains disabled. The Supersaw loop keeps the six existing anti-aliased side oscillators and their order of addition. The isolated path keeps the six phase values local for the block, then commits them to the voice state.

The first M8.9.20 comparison held 12 Supersaw notes and dropped to 11 during replacements. In three fresh M8.9.20 attempts, two held all 12 through replacements and one backed off to 10 during the initial note-ons. M8.9.21 held and replaced all 12 in all three repetitions with zero xruns and zero second-core failures. Its six held and replacement windows took a median of 119,389 ticks. At the two high-pitch Safe bursts it held nine notes at 88,546 and 89,171 ticks. The maximum burst attack was 99,610 ticks. A live oscillator-model edit withdrew the Safe credit and settled at eight with zero xruns.

Build B039D7E0 uses 468,772 B of app flash and 466,144 B of 475,136 B packed SRAM. This includes 32,752 B of RAM code, 158,052 B of static data/BSS and a 275,340 B pool. Free SRAM is 8,992 B including the 8,192 B reserve. The release host suite, web emulator, installer and Patch Manager tests passed. [Release device verification](../build/perf-next/release-verification.log)

All 28 installed-build runs logged zero xruns and zero second-core failures. Peak worker stack use was 2,716 B of 4,096 B. Dense PM held and replaced 30 dry notes, 26 with Plate and 28 with Hall in Unsafe. Both reverbs held 16 during live edits in Safe. The five stored patches held and replaced two notes in Unsafe. D015 held one in Safe. Readback verified B128, all 525 live values, settings and all four banks. All 258 stereo Bank C and D016 host comparisons at both engine rates were bit-identical with the released selection. [Final effect checks](../build/perf-next/release-fx.log) · [Final PCM comparison](../build/perf-next/release-pcm.log)

### Plate and Hall settled-ring trial

The trial selected the settled loop after every network ring had filled. It skipped the per-tap validity checks and retained the ring lengths, interpolation, modulation, feedback and pre-delay. Four host WAV comparisons at four and 20 sounding notes matched bit for bit through idle startup, modulation and size edits, and switches between Plate and Hall. The diagnostic added 4,528 B of flash and used the same SRAM as M8.9.21.

On B36014 at Full 44.1 kHz, the median held Safe output cost at 16 notes went from 24,621 to 25,533 ticks for Plate and from 18,966 to 18,811 for Hall. Both held 16 through live reverb edits with zero xruns. At 26 Unsafe notes Plate took 118,401 → 118,483 total ticks. At 28 Unsafe notes Hall took 121,110 → 121,388. All four matched capacity runs and their replacements recorded zero xruns.

At 27 Plate notes, the first diagnostic completed a clean replacement run where the installed build dropped to 26 and logged four xruns. In a follow-up that toggled the candidate in the same image and reversed test order, the control backed off to 26 in all four replacement runs and logged five xruns in total. The candidate kept 27 twice and backed off to 26 twice, with zero xruns across those four runs. Its output stage took more ticks, and Hall's clean replacement capacity remained 28. Keep the original loop and archive the diagnostic sources and results. [Initial device A/B](../build/reverb-rings/device.log) · [Same-image repeat](../build/reverb-rings/repeat-device.log) · [Host audio checks](../build/reverb-rings/audio.log)

## Diode, split phaser and voice-control diagnostics

The six app-only variants isolate the Diode/Biquad voice pair, split phaser, previous ADAA integral cache, oscillator tiles, shared modulation sends and crossfade continuation. Production defaults leave these switches off. The Diode trial also updates the cached coefficients at the original 16-frame boundaries on D016, where both filters are dynamic. Cutoff ramps retain the existing loop. The stereo output trial runs the phaser in the existing F3 job with a shared coefficient schedule and a private right-channel checkpoint when chorus and Block LFO are off.

The oscillator trial uses 16-frame tiles for eligible uncoupled Full stacks. It starts before release and keeps summation order. The modulation trial reuses shared integer contributions through the final per-voice clamp, including when a global source is scaled by a per-voice VIA. The fade trial renders the full existing crossfade and uses the settled float loop for the remainder of an eligible block.

The 44 focused comparisons were bit-identical at both engine rates. They cover the D015 and D016 output chain, C034 and C087, a three-Supersaw stack, C113 and C115, all 42 modulation assignments, oscillator model changes, and injected right-channel worker failure. All 258 stereo Bank C and D016 comparisons against M8.9.21 also matched exactly with every candidate enabled.

Combined diagnostic build 40DEE7C2 uses 478,496 B of flash and 466,300 B of packed SRAM. This includes 32,732 B of RAM code and leaves 8,836 B free including the 8,192 B reserve. Acceptance requires a repeatable additional sounding note or 10% fewer matched-load ticks in Full at 44.1 kHz, with zero xruns and zero worker failures through the verified load. [Host and build logs](../build/second-pass)

### B36014 device comparisons

The board ran at 360 MHz on two cores in Full 44.1 kHz with USB audio active. Timings are 24 MHz ticks per 256-frame block. The test flashed each change separately and alternated guard modes on matched workloads.

| Candidate | Measured result | Selection |
| --- | --- | --- |
| Diode/Biquad voice pair | D016 at two held Unsafe notes, 106,682 → 102,623 ticks. Both builds replaced two notes cleanly. | Leave disabled. The held saving was 3.8% and the replacement interval was slower. |
| Phaser inside the split F3 job | D016 at two held Unsafe notes, 40,543 → 36,267 output ticks and 106,682 → 102,855 total ticks. | Leave disabled. Clean replacement capacity stayed at two. |
| Reused ADAA integral | D016 at two held Unsafe notes, 40,543 → 40,013 output ticks and 106,682 → 106,517 total ticks. | Leave disabled. Clean capacity stayed the same. |
| Tiled oscillator stacks | C087 at six held Unsafe notes, 105,854 → 99,629 ticks, and clean replacement capacity 6 → 8. C034 at eight Unsafe notes during replacements, 113,260 → 105,310 ticks. C087 and the three-Supersaw fixture held 4 → 5 in Safe. | Select for eligible Full stacks. |
| Shared modulation sends | The 42-send fixture at 12 held Unsafe notes, 8,913 → 5,925 control ticks and 88,313 → 85,313 total ticks. | Leave disabled. C113 and C115 kept their existing limits, and the 42-send fixture still replaced 12 notes cleanly. |
| Resume the settled loop after a model crossfade | Three nine-note Safe switch runs ended at 5 → 6 sounding notes, with one → zero xruns per run. At 12 requested in Unsafe, the last model-switch window peaked at roughly 172,000 → 139,000 ticks, and xruns per sequence went from four to three. | Select in Safe. Keep the existing Unsafe path. |

Over-limit trial requests caused expected backoff and some xruns. The runner restored the original M8.9.21 app and verified the selected slot, live parameters, settings and all four banks before release verification. [Device A/B log](../build/second-pass/device.log)

### M8.9.22 release

The app enables tiled Full oscillator stacks and resumes the settled float loop after eligible model crossfades in Safe. C087 replaced five notes in Safe and eight in Unsafe in three repetitions each with zero xruns, up from four and six sounding notes on the repeated baseline. The three-Supersaw fixture also replaced five in Safe in all three repetitions, up from four held on the baseline.

Build B9081B43 uses 474,048 B of app flash and 466,148 B of 475,136 B packed SRAM. RAM code is 32,732 B, with 8,988 B free including the 8,192 B reserve. The 258 final Bank C and D016 host comparisons and the two focused Safe crossfade comparisons matched M8.9.21 bit for bit. The host suite, web emulator, installer and Patch Manager tests passed. [Release device verification](../build/second-pass/release-device.log) · [Final PCM comparison](../build/second-pass/release-bank-audio.log)

All 33 release runs recorded zero xruns and zero second-core failures. Peak worker stack use was 2,540 B. All three live Safe crossfade runs settled at six notes after starting with nine. C087 settled at two during live edits. D016 still held and replaced two notes in Unsafe and dry dense PM held and replaced 30. Readback verified B128, all 525 live values, the settings file and all four banks.

## FM-1 integer and adaptive DSP pass

Device testing used the B36014 FM-1 at 360 MHz on two cores, with USB audio active. The block tests use Full at 44.1 kHz, 256-frame blocks, and the USB MIDI attack/replacement fixtures. Block timings are 24 MHz timer ticks. The nominal audio period is 139,320 ticks. For the arithmetic test, each median represents nine passes of 256 dependent operations or filter steps. The table converts the same timer ticks to CPU-equivalent cycles per item and includes input, loop and accumulation overhead. The fixed-point steps use provided Q15 coefficients. They do not model production ladder resonance or saturation.

| Primitive | Integer or Q15 cycles | Float cycles |
| --- | ---: | ---: |
| Dependent multiply-accumulate | 32.34 | 36.33 |
| Int16 saturated add or float clamp | 35.33 | 42.89 |
| Rotate using shifts/OR, then XOR | 32.93 | — |
| Word accumulation with one branch per word | 10.31 | — |
| Same word accumulation, hardware repeat in groups of four | 9.43 | — |
| Linear four-pole step | 92.99 | 124.22 |
| Two-integrator SVF step | 79.51 | 102.25 |

The first run's 256-word single `rep` failed its checksum. Repeating four loads and adds at a time matched the software reference on the device. Plain C used a counted branch and lowered int16 saturation to a compare and `smax`. The JieLi clang 4.0.1 frontend exposes `__builtin_pi32v2_qasl`, which emits `<<<=`. The signed and unsigned 64-bit MAC builtins emit target IR. The R3 code generator rejected both tests with “Cannot select,” so the MAC row uses ordinary C. The synthetic integer gains measure primitives in isolation. [Raw device timings](../build/next-dsp/device-report.txt) · [Benchmark summary](../build/next-dsp/bench-device-v2.log) · [PI32v2 repeat instruction](https://raw.githubusercontent.com/jvitkauskas/pi32v2-isa/main/isa/pi32v2.toml)

### Disassembly audit

Addresses are from the M8.9.22 reference build. The output audits both the dry RAM path and the general FX path. [Reference disassembly](../firmware/build/gravitone.dis)

| Path | Register traffic and repeated work |
| --- | --- |
| Dense PM RAM kernel `render_pm_dense` | 80 B local frame beyond saved registers. The sample loop reloads and spills `[sp+76]` at `0x01c031b8` and `0x01c03286`. It reloads a base at `0x01c03234` and spills another live value at `0x01c03246`. Packing several live phase and feedback values into one loop is consuming the registers that could otherwise carry the mix bases. |
| Moog inlined in `render_sine_ladder` | 40 B local frame. `0x01c014fa–0x01c01500` reloads the coefficient pointer and input drive, `0x01c01504` materializes the sine-table address, and `0x01c0154a–0x01c015ae` repeatedly forms the filter base and reloads coefficients and mode. The resonance test at `0x01c01558` and shape test at `0x01c015a2` use block-invariant inputs on this settled path. State loads and stores inside the cascade are separate from those repeated coefficient loads. |
| General output chain `output_chain` | 1,836 B local frame for stages and split-worker scratch. The prologue reloads saved arguments at `0x020388b8–0x020388c0`. The Lite branch at `0x020388e0–0x020388ee` copies 128 B of FX controls to adapt a subset. That is once per block when taken. The dry RAM path bypasses this frame. Worker checkpointing and fallback serve replay and are required. |
| Dry output RAM kernel `output_dry` | 20 B local frame. The loop reloads the literal 0.75 from `[sp+4]` at `0x01c07eae` and the ramp increments from `[sp+12]` and `[sp+8]` at `0x01c07f1a` and `0x01c07f20`. Mono/stereo and limiter specialization could ease the register pressure. The nonlinear limiter division is part of the transfer function. |

The most direct follow-up to the disassembly is to carry steady ladder and PM state in registers over a smaller static kernel, then verify the actual emitted loads and replacement capacity. The compiler flag A/B did not remove the whole bottleneck.

### Hot translation unit compiler A/B

All flags were applied independently to `engine/synth.c`. The table compares held steady blocks at matching sounding loads. D016's eight-note overload in Unsafe generated one xrun on each build and settled at two. At 32 requested dry dense PM notes all four builds settled at 30. The additional replacement runs at the clean boundaries are in the raw log. [Device A/B](../build/next-dsp/flags-device.log)

| Build | C087 Safe 5 | C087 Unsafe 8 | D016 Unsafe 2 | Dense PM Unsafe 30 | RAM code, B |
| --- | ---: | ---: | ---: | ---: | ---: |
| M8.9.22 `-O2` | 100,725 | 121,087 | 110,124 | 119,685 | 32,732 |
| `-O3` | 100,083 | 119,256 | 105,364 | 118,740 | 32,940 |
| `-ffinite-math-only` | 100,402 | 119,402 | 104,054 | 120,121 | 32,744 |
| DSP-unit `-flto` | 99,090 | 119,115 | 104,694 | 119,682 | 32,740 |

`-funroll-loops` and `-fno-math-errno` made byte-identical DSP sections and relocations, including RAM code, so a second flash for either cannot test a different DSP implementation. LLVMgold was enabled only for the diagnostic app link. The rest of the app remains native objects, so this is not whole-app LTO. No flag added a clean sounding note across the tested requests. `-O3` exceeds the project’s 32,768 B code target by 172 B. Finite-only math also changes the optimizer’s contract for NaN and infinity. All flags remain at the release defaults.

### Flush, denormals and BSP

Matched loops outside the benchmark case switch measured **14.24 cycles/item** for both normal and subnormal input with multiply and accumulation. Adding `fm_flush` cost **19.28 cycles/item** in both cases, a difference of **5.04 cycles/item**. This detects no penalty for this subnormal multiply-and-accumulate pattern. The test does not establish whether the silicon rounds subnormals to zero internally or how other instructions handle them. `fm_flush` truncates below `1e-20f`, including many normal floats, so dropping it would also change very small DSP tails. A previous switch-based run mixed control overhead into the numbers. Keep the existing flushes.

BSP stock clock is CPU 360 MHz, HSB 180 MHz and LSB 60 MHz. Its startup preserves the bootloader’s flash divider. The BSP records register value 1 for both documented bootloaders. The stock `4_1_0_0` configuration selects quad-output `0x6B`; JieLi documents divider field 1 as divide by two, or a nominal 90 MHz from the 180 MHz HSB. Those are source-derived settings. The installed SFC mode and bus clock were not read live. The bootloader enables XIP caching and fm1-base is configured with zero cache ways reassigned to RAM, leaving its boot-time way masks inherited. No live cache mask readback was taken. The BSP was read only. [BSP clock](../third_party/fm1-base/bsp/chip/fm1_clock.h) · [BSP cache setup](../third_party/fm1-base/bsp/chip/fm1_cache_ram.h) · [Boot hand-off and flash configuration](https://github.com/jvitkauskas/m-bootloader/blob/main/docs/SPEC.md#36-cache-and-xip-setup) · [JieLi clock divider](https://doc.zh-jieli.com/AC79/zh-cn/release_v1.0.3/module_example/system/system_clock.html)

### Adaptive rendering and ring-memory trials

Each prototype was built and run independently. Capacity ranks count held notes that sounded with zero xruns in Unsafe. The repeated three-sine requests included paced replacements and USB audio. Quiet-release diagnostics time the active tail through a low-velocity sustain and note-off. The held-note counter properly reads zero during that particular release window. [Device A/B](../build/next-dsp/trials-device.log) · [Boundary confirmation](../build/next-dsp/confirm-device.log)

| Rank | Trial and device result | Sound or capacity difference |
| --- | --- | --- |
| 1 | Bandwidth-based per-voice half rate. Three sine oscillators with static Moog went from **18 to 32** clean sounding notes, with replacements. At 16 notes, 105,719 → 56,822 ticks. The Full-only bright fixture stayed at 16, 105,520 → 105,615 ticks. | Changes eligible sustained notes. The renderer evaluates eligible oscillator and ladder frames at 22.05 kHz and linearly interpolates to 44.1 kHz. This changes phase, spectral images and filter response. |
| 2, tied | Quiet-release detail. After 16 and 24 note requests, the release windows took 109,245 → 62,181 and 123,243 → 68,698 ticks, with zero xruns. Starting new notes over 16 releasing notes, both builds kept all 8, 12 and 16 requested notes with zero xruns. At 16 new notes the total was 118,390 → 120,248 ticks. | Changes eligible quiet tails below −54 dB per-voice amplitude. Envelope timing and note-off behavior use the existing full-rate update. |
| 2, tied | Slow global LFO control. Both builds reached 16 sounding notes with zero xruns in the 28-request run. The candidate had one xrun at 32 requested. At lower requests the sounding loads differed. | Holds eligible LFO2–6 sine and triangle outputs at or below 0.4 Hz for two blocks. Their phase keeps advancing at the original rate. The held value and repeated-destination cache can change the audible modulation steps. |
| 4 | Shared String/Comb rings. Both held 12 String+F1 Comb notes with F3 off. During repeated F3 Comb activation the reference kept 12, and the pooled build kept 11 with zero xruns. | With F3 Comb active, 22 of 24 rings are available to voices. The live ownership change can trim a voice if the patch is already at the shared ring ceiling. |

The bandwidth gate uses the highest enabled oscillator's phase step as a proxy for its highest source frequency. It only admits sustained sine stacks below about 4.19 kHz per oscillator through a settled, undriven, zero-resonance Moog low-pass below about 5.3 kHz. It keeps attacks, release, feedback, moving coefficients, other filter routings and the global half-rate setting on their existing paths. The 16-note comparison saved 46.3% of total block ticks on that fixture. At 32 sounding voices the measured 107,956 ticks leave roughly 22.5% of the nominal block period. The wider dry dense PM fixture held and replaced 30 on both builds with zero xruns. The bright bypass host WAVs matched. The held three-sine host chord's audio null was −35.9 dBFS against a −14.5 dBFS reference. [Reference sine chord](../build/next-dsp/ref-sine.wav) · [Half-rate sine chord](../build/next-dsp/bandwidth-sine.wav)

In the five-pitch test, summed reconstruction-image bands around 22.05 kHz minus each of the three oscillators' frequencies measured −85.6, −65.1, −53.9, −42.3 and −32.5 dBc at MIDI notes 36, 57, 69, 84 and 96. The corresponding Full reference measured −102.9, −102.8, −101.2, −97.9 and −87.7 dBc. The prototype exceeds the M0 −75 dB reference threshold on four pitches. These bands measure reconstruction images with a different fixture from M0's single-oscillator residual test.

Quiet release uses the same half-rate oscillator/filter loop with a per-voice amplitude gate, including basic saw, triangle and pulse candidates. In the host saw tail fixture the null was −100.4 dBFS RMS with an −84.3 dBFS peak from 1.25 to 2.4 seconds. The slow-control host sweep had a −75.7 dBFS null with a 51-count peak on 16-bit PCM. The MIDI-clocked and poly LFO control cases matched bit for bit. [Reference release WAV](../build/next-dsp/ref-saw.wav) · [Quiet-detail WAV](../build/next-dsp/detail-saw.wav) · [Host control and ring comparisons](../build/next-dsp/host-compare.log)

Each adaptive renderer passed a 441,088-frame host run with randomized filter cutoff, resonance, fine tuning and oscillator-model edits across repeated sustain and note-off. Peak raw voice sums were 2.94 and 2.93, within the test's pre-limiter bound, with DC magnitude below 0.006. The normal host suite, app build, web emulator build, installer tests and patch-manager tests passed.

The pooled build reuses the last two voice rings for F3 when its Comb is active. Each int16 ring is 2,048 samples, so two fewer rings reclaim **8,192 B**. Linker pool use was 275,340 → 267,148 B, with packed SRAM use 466,148 → 457,956 B and free SRAM 8,988 → 17,180 B including the reserve. Existing ring histories are copied when a surviving voice must migrate to make room. Two eight-note host fixtures matched bit for bit with F3 idle and while F3 was switched on and off. The bandwidth and quiet-release variants each used 384 B more SRAM, with 8,604 B free, and slow control used 144 B more, with 8,844 B free. All four used 32,732 B of RAM code.

Keep the adaptive paths and shared pool available as separate diagnostic builds. The only held-capacity winner changes patch sound, and sharing the rings can remove a sounding note. The release defaults remain selected. Reproduce the variants with `tools/build_hot_variants.py` and the integer test with `tools/build_dsp_bench.py --primitives`.

## PM and Moog register allocation trial

Two app-only candidates keep the M8.9.22 sample rate, oscillator math, filter equations, state rounding and allocator. Dense PM keeps its three phase words and final F1 output local until the kernel returns. The single-sine Moog candidate keeps its four filter states local until the voice block returns. Both are off by default.

| JieLi build | RAM code, B | Free packed SRAM, B | Static disassembly of affected loop |
| --- | ---: | ---: | --- |
| M8.9.22 control | 32,732 | 8,988 | Dense PM 357 instruction sites, 36 stack references, 44 other load sites. Sine/Moog 249, 18 and 30. |
| Dense PM local phase | 32,672 | 9,052 | Dense PM 352 instruction sites, 43 stack references, 39 other load sites. |
| Sine/Moog local filter state | 32,760 | 8,956 | Sine/Moog 242 instruction sites, 29 stack references, 19 other load sites. |

The counts describe the code between the main sample-loop back edge and its target. Some branches are mutually exclusive. Counts are therefore shorthand for layout and spill pressure, not executed instruction counts. The first PM attempt made both phase and filter state local, then emitted 61 stack references in the dense loop and reached 32,844 B of RAM code. Restrict qualifiers alone yielded the control's layout. Keeping only the phase words and final tap gave the smaller build, with more stack references still visible in the dense loop.

The native host check measured the median of five 2,200-block runs with 12 voices and 256 frames per block. The PM candidate measured 106.58 → 105.98 µs with zero resonance and 179.03 → 178.88 µs with resonance 61. The Moog candidate measured 71.74 → 68.80 µs with zero resonance and 159.72 → 160.39 µs with resonance 61. These are native host figures. Cycle cost on JieLi and held notes at zero xruns still need the authorized device A/B. [Host timing](../build/register-pass/host-timing-final.log)

Seven matched host renders were PCM-identical through attacks, replacement, release, cutoff and filter-mode edits, and PM edits. They included sparse PM, dense PM, dense PM with Plate and spread unison. The PM trial also passed worker rollback and Plate/Hall replay with F3 fallback. The host suite, web emulator, installer, and patch-manager tests passed. Rebuild the separate packages with `tools/build_hot_variants.py pm-registers` and `tools/build_hot_variants.py moog-registers`. [PCM comparisons](../build/register-pass/host-compare.log) · [Worker replay](../build/register-pass/host-replay.log)

### Brief FM-1 A/B

Full 44.1 kHz, Unsafe, USB audio active. The dense PM candidate settled at 29 sounding notes at both 30 and 32 requested. M8.9.22 held and replaced 30. The PM candidate took 123,007 ticks at 29 sounding notes on the 30-request run, compared with 119,083 ticks at 30 sounding notes on the reference. All runs had zero xruns and worker failures.

The Moog candidate held and replaced the same 32 dry notes and 20 resonant notes as the reference. At those loads, held block timings went from 86,706 to 84,911 dry ticks and from 66,820 to 61,948 ticks at resonance 61. The corresponding replacement intervals went from 86,232 to 84,525 and from 67,036 to 62,055 ticks. The brief A/B established timing savings for Moog at matched loads. [Device log](../build/register-pass/device.log)

### M8.9.23 Gravitone Prism

Build 0D65DEA0 enables the tested single-sine Moog optimization. The renamed app uses 531,532 B of flash, including the native 240×240 RGB565 splash, and 466,132 B of packed SRAM. RAM code is 32,760 B, with 9,004 B free including the 8,192 B reserve. The performance figures above come from the matched Moog device A/B. The new image passed the host and web builds.

## M8.9.24 Rectified Sine and Shared Noise

Rectified Sine uses one existing sine evaluation, a positive half-wave clamp and subtraction of the waveform mean. A coherent host FFT at 65.9, 219.4, 440.1, 2,092.8 and 10,451.7 Hz measured residual alias energy of −82.1, −66.6, −57.7, −37.7 and −21.0 dBc, below the −17 dBc test threshold. The raw mean was approximately −0.000004 at all five pitches.

Shared Noise is off by default. When set to White, the primary core produces a separate 8-bit White Noise stream for each active oscillator position. Both render lanes read the streams, and each voice still applies its own filter and envelope. A voice that is crossfading or receiving oscillator FM or XMOD uses the existing independent noise path. Pink, Pink Fast, Brown and the separate Noise section keep the existing renderer. No cycle or polyphony gain is established on the FM-1 yet.

Build 7B43CC7F uses 534,172 B of app flash and 466,928 B of packed SRAM. The shared streams use 768 B of pool storage. RAM code is 32,760 B, with 8,208 B free including the 8,192 B reserve. Legacy Square and independent White reference renders matched bit for bit in the checked fixtures. The simulator held eight notes on Saw plus Shared White at both rates.

## M8.9.25 Device settings

Build E8079566 uses 532,156 B of app flash and 466,132 B of packed SRAM. Removing Shared Noise restores its 768 B pool allocation. RAM code is 32,760 B, with 9,004 B free including the 8,192 B reserve. The simulator enforced 3-, 5-, and 6-voice ceilings, restored all eight Device choices after SAVE and reboot, and applied the new defaults when loading an older firmware’s saved flash image while retaining its saved knob acceleration.

## Six-voice target

Use six sounding voices in Unsafe for release performance comparisons. Record effective notes and xruns separately. Take a lower-count reading only as context when a patch cannot sustain six notes. The public ceiling tops out at eight voices.

### Fixed output costs

Baseline on the B36014 FM-1 at 360 MHz, Full 44.1 kHz with 256-frame blocks. Values are 24 MHz timer ticks. Each isolated stage uses the Full FX and inline routing settings to expose its cost without Lite or the FX Pipeline. The ALSA capture device was unavailable on this first run. The later candidate comparisons opened it under the renamed USB card.

| Output path | Idle output ticks | Six-voice output ticks | Six-voice increase over dry | Six-voice total ticks |
| --- | ---: | ---: | ---: | ---: |
| Dry | 1,739 | 1,765 | 0 | 18,957 |
| Chorus | 13,617 | 13,989 | 12,224 | 31,872 |
| Phaser | 9,597 | 9,610 | 7,845 | 26,888 |
| Delay | 9,804 | 10,306 | 8,541 | 27,985 |
| Classic reverb | 11,280 | 11,596 | 9,831 | 29,332 |
| Compressor | 7,076 | 7,786 | 6,021 | 25,461 |
| F3 | 9,969 | 10,762 | 8,997 | 28,117 |
| Distortion | 10,380 | 10,871 | 9,106 | 28,021 |
| Full chain | 48,411 | 50,100 | 48,335 | 69,896 |

Dry output accounts for about 9% of the light fixture’s total. With the full chain, the output stage accounts for about 72%. Initial matched six-note Bank D captures measured D006 at 109,559 ticks, D007 at 79,913, D008 at 73,307 and D011 at 94,663, all with zero xruns. D009 varied between three and six notes. D010, D012 and D016 xrunned and backed off. D013 held one with its arp, and D014 and D015 settled at two. [Baseline log](../build/six-voice/base.log)

The six-note dry, dense PM and 42-send baselines all reported a 3/3 lane split. The old dense-PM worker bias requires at least 21 copies and is outside the public ceiling. The 16-frame oscillator tiles already live outside RAM code. Turning them off changes flash cost but does not free RAM code. The dense PM flash-placement candidate frees 1,524 B of RAM code at link time. Its sound and device timing are separate checks.

### Six-note candidate A/B

All times below are total block ticks at matched load unless identified as control or output ticks. The candidate runs used USB audio capture, Full FX and inline routing. The release’s Lite+Merge, Fast clip and Pipeline defaults select different paths in some cases.

| Candidate | Held-note result | Selection |
| --- | --- | --- |
| Shared modulation contributions | Six notes through the 42-send fixture, 48,073 → 47,198 total and 5,938 → 5,242 control ticks, zero xruns. Host PCM matched. | Enable. |
| ADAA state reuse | Six notes with Hard distortion, 28,616 → 28,584 total and 10,991 → 10,752 output ticks, zero xruns. | Keep diagnostic. The total difference was 32 ticks, and this trial used Reference clip. |
| Post-fade continuation | Both builds held six through the model edits with zero xruns. Patch edits reset the counters, so the sampled intervals did not give comparable transition ticks. | Keep the existing Safe-only selection. |
| Reverb frame groups | Six notes, Classic 38,681 → 39,422, Plate 52,693 → 52,439, Hall 46,562 → 45,682, zero xruns. | Keep diagnostic. Costs varied by model. |
| FX overlap | Six notes, Plate 51,772 → 43,216 and Hall 46,553 → 38,470, zero xruns. With F3 and distortion, Plate 63,852 → 64,338 and Hall 57,706 → 61,430. The no-front overlap host render differed by one 16-bit PCM count. | Keep diagnostic under the exact-audio requirement. |
| Forced alternating split | Six notes, dry 19,440 → 18,878, dense PM 28,827 → 28,749, and 42 sends 47,926 → 48,096, zero xruns. The reference already split 3/3 on all three. | Keep the existing scheduler. |
| Mixed feedback fallback | Six notes on the sparse mixed-send fixture, 91,114 → 89,258 held and 94,251 → 81,058 during replacement. Zero xruns and PCM matched. | Enable. Dense all-sine mixed PM/XMOD already uses another kernel. |
| Diode/Biquad stereo specialization | Six notes, 60,919 → 48,097 held and 61,414 → 49,180 during replacement. Zero xruns and PCM matched. D016 settled at two with one xrun on each build at a request of six. | Enable. |
| Oscillator tiles off | Six notes on triple Supersaw, 101,558 → 113,458 with zero xruns. RAM code stayed at 32,760 B. | Keep tiles. |
| Dense PM in flash | RAM code 32,760 → 31,236 B. Dry dense PM fell from 29,057 to 28,484 ticks, while Hall rose from 46,312 to 47,599. Plate and Hall replacements also took longer. Zero xruns and host PCM matched. | Keep the RAM placement. |

[Candidate log](../build/six-voice/ab.log) · [Fallback and RAM placement log](../build/six-voice/extra.log) · [Mixed baseline](../build/six-voice/mixed-light-ref.log) · [Host audio comparisons](../build/six-voice/host-ab.log)

### M8.9.26 release verification

Build 66A46C96 uses 533,468 B of app flash and 466,132 B of packed SRAM. RAM code remains 32,760 B, with 9,004 B free including the reserve. With the shipped Lite+Merge, Fast clip and Pipeline defaults, the installed release held and replaced six notes on the dry, 42-send, D006, D007, D008 and D011 fixtures. All twelve runs had zero xruns and zero worker failures. Held block ticks were 18,567 dry, 46,190 for 42 sends, 106,049 on D006, 80,391 on D007, 73,535 on D008 and 97,682 on D011. The release readback verified B005, the fresh Device defaults, the saved settings file and all four banks. [Installed release log](../build/six-voice/release.log)

## M8.9.27 Slim model set

The build uses 512,924 B of app flash and 459,568 B of packed SRAM, down by 20,544 B and 6,564 B from M8.9.26. The Classic-only ring pool is 3,584 B smaller. RAM code remains 32,760 B, with 15,568 B of packed SRAM free including the reserve. Six-note host renders matched M8.9.26 bit for bit for Classic and for legacy Square translated to fixed-width Pulse. The memory savings come from the firmware build. Six-voice CPU savings remain unmeasured on the device.

## M8.9.30 Chord strum

Build E76D0110 uses 513,308 B of app flash and 459,584 B of packed SRAM. Total RAM code is 32,760 B, with 15,552 B of SRAM free including the reserve. Strum schedules note events in the panel input loop and adds no oscillator, filter or FX work per sample. Device timing and xruns remain unmeasured.

## Release voice storage at the eight-voice ceiling

Device build 9694C74D compared with 54CDBA3E, including USB unity gain and patch bend ranges in both. Sizes are linked bytes.

| Region | Before | After |
| --- | ---: | ---: |
| App flash | 513,692 | 515,068 |
| RAM code | 32,760 | 32,760 |
| Data and BSS | 155,076 | 104,964 |
| Pool | 271,756 | 271,756 |
| Total SRAM used | 459,600 | 409,488 |
| Free above the 8,192-byte reserve | 7,344 | 57,456 |

Of the 50,112 bytes recovered, prepared voice parameters account for 21,600, synth state for 15,552, worker snapshots for 4,800, per-voice LFOs for 4,032, cached modulation targets for 2,016, and extra envelopes for 1,728. Smaller arrays and alignment account for the remaining 384 bytes.

Twenty host USB audio captures matched the 32-slot reference byte for byte. Each combination of six or eight requested voices and Safe or Unsafe exercised dry playing, unison, String with Comb, forced worker replay, and velocity modulation, including held sustain, replacement and release. The host simulator recalled all 47 factory patches with matching stored values and default bend endpoints. Device timing and xruns are unmeasured for this build.

### ARP rhythm presets and patch octave

The device build uses 515,468 B of app flash and 409,512 B of SRAM, including 32,760 B of RAM code, 104,980 B of data and BSS, and 271,764 B of pool. The rhythm presets use the existing ARP step scheduler. The octave offset is folded into the existing tuning coefficient during control preparation and adds no per-sample operations.

### ALGORITHM assignments and favorites

The device build uses 516,988 B of app flash and 409,644 B of SRAM, including 32,760 B of RAM code, 105,108 B of data and BSS, and 271,768 B of pool. Favorites and the popup run in the panel loop. Mod Wheel reuses the existing CC1 source, and the wider octave range uses the existing tuning coefficient.

## Five-model OSC1 audition

Build 7202FE3C links 526,940 B of app flash and 409,644 B of SRAM, including 32,760 B of RAM code and 271,768 B of pool. SRAM free is 65,492 B, including the 8,192 B reserve.

At one sounding voice with the same driven ladder, envelope and output limiter, native median times were 89.6 ns/frame for FM 2OP, 71.1 for Rect Sine, 70.6 for Octave Color, 72.4 for Chip Steps, 74.2 for Skew Tri and 72.8 for CZ Bend. These are whole-voice host measurements. The five-pitch FFT checks passed at 44.1 and 22.05 kHz. Rect Sine tapers to sine at high normalized pitch to suppress folded harmonics at half rate. The six-note FM-1 comparison is pending.

### Six-note FM-1 comparison

Three repetitions per model and routing at Full 44.1 kHz with USB audio active. The fixture used OSC1, one Moog filter, six notes and Unsafe mode. Incoming XMOD used OSC2 sine at amount 35, with its mixer level at zero. Replacement moved the held notes up an octave. The Shape test stepped P1 and P2 through three settings while all notes sounded. Values below are medians in 24 MHz ticks per audio block.

| Model | Held | Replacement | Shape steps | XMOD held | XMOD replacement | XMOD shape steps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FM 2OP | 66,948 | 67,538 | 66,600 | 91,877 | 93,678 | 91,854 |
| Rectified Sine | 59,562 | 61,990 | 59,776 | 89,529 | 89,777 | 89,415 |
| Octave Color | 63,352 | 63,119 | 63,072 | 92,830 | 92,975 | 92,888 |
| Chip Steps | 64,346 | 64,862 | 64,756 | 94,411 | 94,640 | 94,461 |
| Skew Triangle | 64,883 | 65,682 | 65,602 | 95,680 | 95,267 | 95,256 |
| CZ Bend | 64,667 | 64,334 | 64,368 | 93,923 | 93,907 | 93,812 |

All 36 runs held six notes at each checkpoint with zero xruns and zero worker failures. All five models cost less than FM 2OP without XMOD. Rectified Sine was the only model with lower ticks in all three incoming-XMOD comparisons. The runner restored all live parameters and verified the four stored banks and saved settings byte for byte. [Device log](../build/osc1-audition/hardware.log)

### Feedback Sine, Pulse Divider and Grain Swarm

Audition build 7EEDE4E6 uses 536,236 B of flash, 409,644 B of packed SRAM and 32,760 B of RAM code. The pulse tables are generated in flash. Grain phase and window position fit in the existing model-state union, with per-lane seeds packed into an existing phase word. No additional device SRAM or pool allocation is required.

The native single-voice fixture measured 91.0 ns/frame for FM 2OP, 77.0 for Feedback Sine, 75.4 for Pulse Divider and 85.3 for Grain Swarm at the fixture's control settings. These are host timings. Six-note measurements with incoming XMOD and the worst-case Grain Swarm voice limit are pending on the FM-1.

The FM-1 comparison below uses Full 44.1 kHz, six sounding notes, USB audio, Unsafe mode and one Moog filter. Incoming XMOD used OSC2 sine at amount 35 with zero mixer level. Values are median 24 MHz ticks per audio block across three runs per model and routing. All 18 comparison runs retained six notes at each checkpoint with zero xruns and zero worker failures.

| Model | Held | Replacement | Shape steps | XMOD held | XMOD replacement | XMOD shape steps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FM 2OP | 67,231 | 67,494 | 67,255 | 91,301 | 91,385 | 91,362 |
| Feedback Sine | 66,364 | 66,800 | 66,549 | 95,358 | 96,331 | 96,003 |
| Pulse Divider | 68,227 | 68,574 | 68,151 | 96,641 | 96,933 | 97,012 |

Grain Swarm at maximum Density, Spread and Mix passed eight dry voices and four voices with incoming XMOD, including replacements and held model edits, in three runs each. With XMOD, six notes held and replaced in the initial sweep, then dropped to five after switching away and back. The eight-note XMOD request produced one xrun. Both sessions restored live parameters and verified the four stored banks and saved settings byte for byte. [Initial device log](../build/osc1-audition/extension-hardware.log) · [Repeated Grain Swarm boundary](../build/osc1-audition/extension-repeat.log)


## Exact-audio cleanup and output pass

Cleaned out the rejected bandwidth-rate, quiet-release, slow-control and dense-PM register trials. The installed build 1727D2A5 uses 536,268 B of flash, 409,644 B of SRAM and 32,760 B of RAM code. The final output path shares stereo chorus and delay tap indices. When queued FX has settled Moog F3, distortion and a time effect, it uses the existing stereo split on the queued block at the original output time. A separate single-send XMOD trial offered no repeatable whole-block gain worth keeping.

Three hardware repetitions per fixture at 44.1 kHz, Unsafe, with USB audio and Pipeline enabled. Dry and Pulse Divider with XMOD use six sounding voices. The three Bank D fixtures use two. Times are median 24 MHz ticks per audio block.

| Fixture | Held | Replacement | Attack peak | Held change |
| --- | ---: | ---: | ---: | ---: |
| dry | 19,107 → 19,172 | 20,017 → 19,233 | 25,978 → 25,540 | +0.3% |
| D120 | 92,710 → 85,334 | 94,849 → 87,932 | 101,515 → 93,869 | -8.0% |
| D123 | 99,835 → 92,177 | 101,409 → 94,639 | 107,376 → 100,793 | -7.7% |
| D127 | 95,639 → 88,890 | 96,621 → 89,932 | 104,052 → 97,205 | -7.1% |
| divider-xmod | 96,729 → 97,133 | 97,439 → 97,163 | 103,918 → 103,931 | +0.4% |

All 15 matched-load final runs kept the requested notes with zero xruns and zero worker failures. The third-note attempts returned to two sounding notes on all three heavy patches. Those overload attempts registered 5 xruns and zero worker failures. The final build remains installed. Live parameters were restored and all stored files were verified byte for byte.

Host PCM matched in 32 captures per build across both engine rates and FX CPU2 modes, including heavy Bank D, 42 sends, Grain Swarm and Full FX. The forced right-channel output replay also matched its reference PCM. [Baseline log](../build/exact-pass/device-baseline-matched.log) · [Final matched-load log](../build/exact-pass/final/device-compare.log) · [Capacity log](../build/exact-pass/final/capacity.log)

## Factory Bank A and Feedback Sine XMOD

Build B71C850B uses 536,620 B of flash, 409,644 B of SRAM and 32,760 B of RAM code. The baseline and screening candidate each ran 63 trials covering all eight audition models, FM 2OP, the two new-model Bank A presets and D127. The initial Pulse Divider changes improved incoming XMOD but increased dry held ticks by 6.2–6.6%, so they were dropped. The Grain Swarm coefficient cache raised RAM code to 32,792 B in the trial link and was dropped.

The Feedback Sine-only build uses the same phase evaluation, sample feedback and DC tracking without retuning and restoring the generic oscillator frame on each settled XMOD sample. At Full 44.1 kHz with USB audio and Unsafe mode, all 21 final trials retained their requested load with zero xruns and zero worker failures. Values are median 24 MHz ticks per audio block across three repetitions.

| Fixture | Notes | Held | Replacement | Attack peak |
| --- | ---: | ---: | ---: | ---: |
| Feedback Sine, XMOD 35 | 6 | 96,197 → 85,227 | 95,756 → 85,011 | 102,856 → 91,852 |
| A049 Ye Prince`s Land | 4 | 77,723 → 69,190 | 80,862 → 72,624 | 85,107 → 76,565 |
| Feedback Sine, dry | 6 | 66,196 → 66,268 | 66,766 → 66,098 | 73,289 → 72,858 |
| Pulse Divider, dry | 6 | 68,248 → 68,027 | 69,960 → 67,887 | 75,595 → 74,807 |
| Pulse Divider, XMOD 35 | 6 | 97,529 → 97,143 | 97,650 → 96,872 | 103,889 → 104,092 |
| A050 Bot Leg | 4 | 94,130 → 93,936 | 93,731 → 93,879 | 97,891 → 97,710 |
| D127 Prism Matrix | 2 | 88,109 → 89,590 | 89,758 → 90,218 | 97,585 → 98,590 |

Thirty focused dry and modulated host PCM comparisons matched the reference, including all eight added OSC1 models and both factory patches. The isolated forced worker replay passed. Device settings and stored banks were verified after the comparison. [Baseline log](../build/osc1-final/baseline.log) · [Final candidate log](../build/osc1-final/feedback.log)

## Six-copy heavy oscillator trials

The Full 44.1 kHz fixtures use three identical oscillator models at level 45 and P1/P2 at 58/72, one Moog filter with cutoff 83, resonance 75 and drive 25, and dry stereo output. Six single notes and two notes at 3× unison both occupy six voice slots. The 3× case uses detune 18, spread 60 and unison phase 100.

Callgrind on the native reference attributes the following exclusive x86 instructions per copy per sample. The dispatch row includes residual render-loop and mixing bookkeeping. Math helpers include inlined denormal, absolute-value, and square-root operations.

| Per-copy stage | FM 2OP | Formant | String |
| --- | ---: | ---: | ---: |
| Oscillator DSP | 339 | 521 | 186 |
| Voice filter | 137 | 118 | 139 |
| Dispatch and bookkeeping | 103 | 40 | 131 |
| Math helpers | 111 | 48 | 98 |
| Amp, pan and stereo accumulation | 34 | 28 | 26 |

The dry output pass took about 51 instructions per stereo frame, shared across all six copies. Native instruction counts rank work on the host. The FM-1 uses different instructions and schedules the two voice lanes concurrently.

Seven simulator runs per fixture put the combined trial at the following median 24 MHz host timer ticks per 256-frame block. Inline dry output took 28–29 ticks per block. The simulator held the requested load in each row.

| Triple model | Six single notes, baseline → trial | Two notes at 3×, baseline → trial |
| --- | ---: | ---: |
| FM 2OP | 4,987 → 4,328 | 5,074 → 4,431 |
| Formant | 4,422 → 4,147 | 4,472 → 4,168 |
| String | 3,599 → 3,533 | 3,624 → 3,552 |

The isolated FM 2OP, float Formant table, triple String, and detune/pan trials matched the reference USB PCM. The combined trial matched through held notes, P1, pitch and model edits, phase modulation, replacement and release at both rates. Forced String worker replay also matched. The simulator does not model hardware xruns. [Profile logs](../build/heavy-unison)

The app-only baseline and combined trial link at 533,772 B and 537,612 B of app flash. RAM code is 32,760 B on the baseline and 32,792 B on the trial. Packed SRAM is 409,708 B and 411,788 B respectively, with 8,192 B reserved in both. The candidate is a diagnostic package pending the matched six-copy hardware gate.

### Brief FM-1 comparison

One USB run per row on the B36014 device with Inline output, Full 44.1 kHz, Unsafe and USB audio open. The numbers are elapsed 24 MHz ticks per 256-frame block from the held and replacement diagnostic reports. Both builds had zero new xruns and zero worker failures.

| Triple model | Requested notes × copies | Held ticks, baseline → trial | Replacement ticks, baseline → trial | Replacement active copies |
| --- | ---: | ---: | ---: | ---: |
| FM 2OP | 6 × 1 | 85,570 → 65,579 | 99,228 → 65,266 | 6 → 6 |
| FM 2OP | 2 × 3 | 112,657 → 65,659 | 112,343 → 65,626 | 5 → 6 |
| Formant | 6 × 1 | 86,068 → 77,230 | 85,957 → 79,892 | 6 → 6 |
| Formant | 2 × 3 | 85,565 → 83,745 | 86,576 → 83,472 | 6 → 6 |
| String | 6 × 1 | 57,352 → 56,789 | 63,587 → 62,687 | 6 → 6 |
| String | 2 × 3 | 57,405 → 57,369 | 65,112 → 64,845 | 6 → 6 |

The FM 2OP 3× replacement timing compares different loads. Its held window matched six copies and consumed about 81% → 47% of the block deadline. Inline dry output occupied 1,810–2,138 ticks across the held and replacement windows. Panel CPU remains for the owner checklist. The one-pass Inline results are preliminary. [Baseline log](../build/heavy-unison/baseline-hardware.log) · [Trial log](../build/heavy-unison/combined-hardware.log)

The native 24-bit output capture and final String ring samples matched byte for byte at both engine rates through pitch changes, model fades, replacement and release. The host suite and the packaged candidate's emulator, installer and Patch Manager checks passed.

To reproduce the diagnostic package, append `-DPRISM_TRIAL_TRIPLE_FM=1`, `-DPRISM_TRIAL_FORMANT_FLOAT=1`, `-DPRISM_TRIAL_TRIPLE_STRING=1`, `-DPRISM_TRIAL_DETUNE=1` and `-DPRISM_TRIAL_LOCAL_PAN=1` to `o2_cflags` in a separate firmware build directory. Use `host/profile_heavy.py BASELINE_HOST CANDIDATE_HOST` with `PYTHONPATH=host:third_party/fm1-base/tools` for the host comparison.

After the smoke test, the baseline app was reinstalled. Readback verified the original selected slot A032, all 527 live parameters, the four stored banks, and the settings file.

## M8 oscillator tiles, cutoff ramps and 2× trials

Each trial used six active voices at Full 44.1 kHz, with reference and candidate rendered independently in 256-frame blocks. Values are median x86 TSC cycles per sample from three paired runs. The voice column divides the six-voice lane time by six. The output column includes the global output path once. Run `PYTHONPATH=host:third_party/fm1-base/tools python3 host/profile_m8_trials.py` to reproduce.

| Isolated change | Voice cycles/copy/sample, before → after | Output cycles/sample, before → after | Total cycles/sample, before → after |
| --- | ---: | ---: | ---: |
| 32-frame oscillator-major Formant tile | 402.52 → 397.35 | 15.65 → 15.58 | 2,430.63 → 2,399.68 |
| 16-sample envelope cutoff coefficient ramp | 235.21 → 270.54 | 14.99 → 15.04 | 1,426.21 → 1,638.30 |
| Feed-forward sine phase FM at 2× | 177.07 → 296.32 | 14.99 → 15.13 | 1,077.42 → 1,793.20 |
| Hard clip at 2× | 224.42 → 223.46 | 78.32 → 80.40 | 1,424.84 → 1,420.60 |

The tile matched the 24-bit reference exactly. The envelope ramp measured −33.3 dBFS peak and −62.1 dBFS RMS residual, above the −80/−90 dBFS default gate. The Hard clip's global stage cost two additional host cycles per sample. Its total difference was smaller than the variation between runs.

The three coherent spectral frequencies were approximately 1.86, 2.77 and 3.87 kHz. Energy outside harmonic bins is relative to total non-DC energy and includes folded energy. Phase FM improved by 1.94, 7.97 and 16.65 dB. Hard clip improved by 3.14, 3.37 and 2.47 dB. Each prototype missed the 3 dB improvement at one pitch. The measurements qualify neither as a public option. Phase FM also incurred the cost of leaving the existing fused renderer. [Host measurements](../build/m8-backlog/host-final.txt)

### FM-1 dry ramp and tile diagnostic

On the B36014 FM-1, USB audio open and Pipeline selected, INIT peaked at 24,632 ticks at seven notes, 26,767 at eight, and 32,695 during the eight-note burst. The dry three-oscillator fixture peaked at 74,538, 75,271 and 81,119 respectively. Every checkpoint held all requested notes with zero new xruns and zero worker failures.

Both historical M5 incidents missed the 139,320-tick DMA deadline on their seven-voice block. The guard could reduce the following load only after that block rendered. The historical records contain aggregate peaks and no stage trace, so they cannot assign the spike to cold voice/filter state or the worker hand-off. Current dry stress passes on both paths at eight, so there is no evidence for a new cap or initialization change here. The host regression injects the recorded late-block timings and checks the ensuing backoff. The USB regression reads the actual platform xrun counter and fails on a miss or on a voice-count drop.

The same-image tile A/B used six sounding Formant notes at 44.1 kHz with Inline output and USB capture. Pairs below are 16 → 32-frame tile total ticks per block. All six windows had zero new xruns and zero worker failures.

| Pair | Total ticks |
| --- | ---: |
| 1 | 80,974 → 73,496 |
| 2 | 88,637 → 70,179 |
| 3 | 80,573 → 81,237 |

The third pair regressed, so the 16-frame renderer remains selected. The diagnostic image used 533,996 B app flash, 32,728 B RAM code, and 409,680 B packed SRAM. [Device tile log](../build/m8-backlog/tile-device.log)

## Patch sculpting and lower-zone MPE

Sculpting keeps its endpoint and candidate buffers in static RAM and prepares candidate costs in the panel loop. It adds no sample-loop work. The native firmware and offline sculpt module share the same parameter arithmetic, synth preparation, and FX cost model. That estimate reserves modulation headroom and checks both lane budgets. Actual FM-1 deadline admission remains with the existing block guard.

MPE keeps bounded member state by MIDI input source and computes member tuning before each render block. Note expression matrix work uses the existing per-voice control cadence. The host checks exercise isolated bend, pressure, and slide on two concurrent voices. FM-1 load and listening checks remain pending.

Build A/B verification for the final feature image used 544,796 B of app flash and 416,788 B of packed SRAM, including 32,728 B of RAM code and 271,776 B of pool. The linker reports 58,348 B free including the 8,192 B reserve. The sculpt module matched the native result on 24 seeded Randomize, Mutate, and Morph vectors. The MPE-off comparison also matched the earlier USB PCM for heavy held notes, edits, replacement, release, and String worker replay.
