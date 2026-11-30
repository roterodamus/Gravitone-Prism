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
