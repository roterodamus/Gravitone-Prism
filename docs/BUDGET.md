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
| M1 oscillator and filter models | Pending M1 | Per voice, with and without coupling as available |
| Effects | Pending implementation | Each effect enabled alone at representative settings |
| Combined voices and headroom | Pending implementation | Both cores, coupled and uncoupled, worst-case patch |

Record peak and median cycles, the clock, block length and build commit. Measure patch-store capacity in the standard data area before setting the bank slot count. Budget reductions, if required, follow SPEC §11.
