<!-- SPDX-License-Identifier: GPL-3.0-only -->
# MIDI expression audit

This table describes the input and modulation paths before lower-zone MPE was added.

| Input | Status | Previous behavior |
| --- | --- | --- |
| MPE | Missing | Note tracking distinguished input ports and channels, but there was no zone mode or member expression state. |
| Channel pressure | Works globally | The latest accepted channel pressure value fed the shared PRESSURE source, combined with the panel's maximum key pressure. |
| Polyphonic aftertouch | Partial | Note pressure messages were accepted, but their note number was discarded and their value replaced shared PRESSURE. |
| Pitch bend per channel | Partial | The latest accepted pitch wheel position bent the whole synth using the patch's up/down ranges. The BEND matrix source used the same shared wheel. |
| CC74 | Partial | CC74 could be learned or selected as CC A or CC B. Its value was global and had no slide role. |

MIDI dispatch lives in `firmware/app.c` and matrix source preparation in `firmware/src/modulation.h`. The earlier per-note pressure work remained in the backlog, so lower-zone mode introduces member state while reusing the existing per-voice modulation pass. [MIDI Association MPE specification](https://midi.org/mpe-midi-polyphonic-expression)
