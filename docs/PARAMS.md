<!-- SPDX-License-Identifier: GPL-3.0-only -->
# M0 parameters

Generated from `firmware/engine/params.tsv`. PLAY controls the test tone.
Other pages exercise the UI, persistence and companion transport.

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
| 9 | FILTER | K1 | CUTOFF | 0 | 100 | 100 | % |  | 1 |
| 10 | FILTER | K2 | RESO | 0 | 100 | 0 | % |  | 1 |
| 11 | FILTER | K3 | DRIVE | 0 | 100 | 0 | % |  | 1 |
| 12 | FILTER | K4 | MODE | 0 | 2 | 0 |  | LP, BP, HP | 0 |
| 13 | LFO | K1 | RATE | 0 | 100 | 35 | % |  | 1 |
| 14 | LFO | K2 | DEPTH | 0 | 100 | 0 | % |  | 1 |
| 15 | LFO | K3 | SHAPE | 0 | 2 | 0 |  | SINE, TRI, SQ | 0 |
| 16 | LFO | K4 | PHASE | 0 | 100 | 0 | % |  | 1 |
| 17 | MACROS | K1 | MACRO1 | 0 | 100 | 0 | % |  | 1 |
| 18 | MACROS | K2 | MACRO2 | 0 | 100 | 0 | % |  | 1 |
| 19 | MACROS | K3 | MACRO3 | 0 | 100 | 0 | % |  | 1 |
| 20 | MACROS | K4 | MACRO4 | 0 | 100 | 0 | % |  | 1 |
