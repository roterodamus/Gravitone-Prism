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
