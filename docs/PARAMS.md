<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Parameters

Generated from `firmware/engine/params.tsv`. The LFO and MACROS controls are reserved for later milestones.

| ID | Page | Knob | Name | Min | Max | Default | Unit | Labels | Modulatable target |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | PLAY | K1 | LEVEL | 0 | 100 | 25 | % |  | 0 |
| 2 | PLAY | K2 | OCTAVE | -2 | 2 | 0 |  |  | 0 |
| 3 | PLAY | K3 | TUNE | -100 | 100 | 0 | ct |  | 0 |
| 4 | PLAY | K4 | PAN | -100 | 100 | 0 | % |  | 0 |
| 5 | AMP | K1 | ATTACK | 0 | 100 | 0 | % |  | 0 |
| 6 | AMP | K2 | DECAY | 0 | 100 | 50 | % |  | 0 |
| 7 | AMP | K3 | SUSTAIN | 0 | 100 | 100 | % |  | 0 |
| 8 | AMP | K4 | REL | 0 | 100 | 0 | % |  | 0 |
| 9 | FILTER 1 | K1 | CUTOFF | 0 | 100 | 100 | % |  | 1 |
| 10 | FILTER 1 | K2 | RESO | 0 | 100 | 0 | % |  | 1 |
| 11 | FILTER 1 | K3 | DRIVE | 0 | 100 | 0 | % |  | 1 |
| 12 | FILTER 1 | K4 | MODE | 0 | 3 | 0 |  | LP24, BP, HP, LP12 | 0 |
| 13 | LFO | K1 | RATE | 0 | 100 | 35 | % |  | 1 |
| 14 | LFO | K2 | DEPTH | 0 | 100 | 0 | % |  | 1 |
| 15 | LFO | K3 | SHAPE | 0 | 2 | 0 |  | SINE, TRI, SQ | 0 |
| 16 | LFO | K4 | PHASE | 0 | 100 | 0 | % |  | 1 |
| 17 | MACROS | K1 | MACRO1 | 0 | 100 | 0 | % |  | 1 |
| 18 | MACROS | K2 | MACRO2 | 0 | 100 | 0 | % |  | 1 |
| 19 | MACROS | K3 | MACRO3 | 0 | 100 | 0 | % |  | 1 |
| 20 | MACROS | K4 | MACRO4 | 0 | 100 | 0 | % |  | 1 |
| 21 | OSC 1 | K1 | MODEL | 0 | 4 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE | 0 |
| 22 | OSC 1 | K2 | LEVEL | 0 | 100 | 100 | % |  | 1 |
| 23 | OSC 1 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 24 | OSC 1 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 25 | OSC WIDTH | K1 | OSC1 | 5 | 95 | 50 | % |  | 1 |
| 29 | OSC 2 | K1 | MODEL | 0 | 4 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE | 0 |
| 30 | OSC 2 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 31 | OSC 2 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 32 | OSC 2 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 33 | OSC WIDTH | K2 | OSC2 | 5 | 95 | 50 | % |  | 1 |
| 37 | OSC 3 | K1 | MODEL | 0 | 4 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE | 0 |
| 38 | OSC 3 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 39 | OSC 3 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 40 | OSC 3 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 41 | OSC WIDTH | K3 | OSC3 | 5 | 95 | 50 | % |  | 1 |
| 45 | OSC WIDTH | K4 | VOICES | 1 | 8 | 4 |  |  | 0 |
