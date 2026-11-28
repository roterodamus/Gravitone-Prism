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
| 21 | OSC 1 | K1 | MODEL | 0 | 19 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE, SAW BLEND, FM 2OP, PHASE DIST, FOLD, HARD SYNC, WHITE, PINK, PINK FAST, BROWN, STRING, SUPERSAW, FORMANT, EVO WALKER, EVO TABLE, EVO FB | 0 |
| 22 | OSC 1 | K2 | LEVEL | 0 | 100 | 100 | % |  | 1 |
| 23 | OSC 1 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 24 | OSC 1 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 25 | OSC WIDTH | K1 | OSC1 | 5 | 95 | 50 | % |  | 1 |
| 29 | OSC 2 | K1 | MODEL | 0 | 19 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE, SAW BLEND, FM 2OP, PHASE DIST, FOLD, HARD SYNC, WHITE, PINK, PINK FAST, BROWN, STRING, SUPERSAW, FORMANT, EVO WALKER, EVO TABLE, EVO FB | 0 |
| 30 | OSC 2 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 31 | OSC 2 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 32 | OSC 2 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 33 | OSC WIDTH | K2 | OSC2 | 5 | 95 | 50 | % |  | 1 |
| 37 | OSC 3 | K1 | MODEL | 0 | 19 | 0 |  | SINE, TRI, SAW, SQUARE, PULSE, SAW BLEND, FM 2OP, PHASE DIST, FOLD, HARD SYNC, WHITE, PINK, PINK FAST, BROWN, STRING, SUPERSAW, FORMANT, EVO WALKER, EVO TABLE, EVO FB | 0 |
| 38 | OSC 3 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 39 | OSC 3 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 40 | OSC 3 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 41 | OSC WIDTH | K3 | OSC3 | 5 | 95 | 50 | % |  | 1 |
| 45 | VOICE LIMIT | K1 | VOICES | 1 | 8 | 4 |  |  | 0 |
| 51 | OSC 1 SHP | K1 | P1 | 0 | 100 | 50 | % |  | 1 |
| 52 | OSC 1 SHP | K2 | P2 | 0 | 100 | 50 | % |  | 1 |
| 53 | OSC 1 SHP | K3 | P3 | 0 | 100 | 0 | % |  | 1 |
| 54 | OSC 1 SHP | K4 | DRIFT | 0 | 100 | 0 | % |  | 1 |
| 55 | OSC 2 SHP | K1 | P1 | 0 | 100 | 50 | % |  | 1 |
| 56 | OSC 2 SHP | K2 | P2 | 0 | 100 | 50 | % |  | 1 |
| 57 | OSC 2 SHP | K3 | P3 | 0 | 100 | 0 | % |  | 1 |
| 58 | OSC 2 SHP | K4 | DRIFT | 0 | 100 | 0 | % |  | 1 |
| 59 | OSC 3 SHP | K1 | P1 | 0 | 100 | 50 | % |  | 1 |
| 60 | OSC 3 SHP | K2 | P2 | 0 | 100 | 50 | % |  | 1 |
| 61 | OSC 3 SHP | K3 | P3 | 0 | 100 | 0 | % |  | 1 |
| 62 | OSC 3 SHP | K4 | DRIFT | 0 | 100 | 0 | % |  | 1 |
| 65 | SUB | K1 | MODEL | 0 | 1 | 0 |  | SINE, PULSE | 0 |
| 66 | SUB | K2 | OCT | 0 | 1 | 0 |  | -1, -2 | 0 |
| 67 | SUB | K3 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 68 | SUB | K4 | WIDTH | 5 | 95 | 50 | % |  | 1 |
| 70 | NOISE | K1 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 71 | NOISE | K2 | COLOR | -100 | 100 | 0 | % |  | 1 |
| 72 | RING | K1 | PAIR | 0 | 3 | 0 |  | 1 X 2, 2 X 3, 1 X 3, SUB X 1 | 0 |
| 73 | RING | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 74 | RING | K3 | MIX | 0 | 100 | 100 | % |  | 1 |
| 76 | VOICE | K1 | TYPE | 0 | 5 | 0 |  | POLY, MONO LAST, MONO LOW, MONO HIGH, LEGATO, UNI MONO | 0 |
| 77 | VOICE | K2 | UNISON | 1 | 7 | 1 |  |  | 0 |
| 78 | VOICE | K3 | DETUNE | 0 | 100 | 18 | % |  | 1 |
| 79 | VOICE | K4 | SPREAD | 0 | 100 | 60 | % |  | 1 |
| 80 | VOICE LIMIT | K2 | STEAL | 0 | 2 | 0 |  | RELEASE, OLDEST, QUIETEST | 0 |
| 81 | GLIDE | K1 | TIME | 0 | 2000 | 0 | ms |  | 1 |
| 82 | GLIDE | K2 | MODE | 0 | 1 | 0 |  | ALWAYS, LEGATO | 0 |
| 83 | GLIDE | K3 | TYPE | 0 | 3 | 0 |  | TIME, RATE, EXP, STEP | 0 |
| 84 | GLIDE | K4 | CURVE | -100 | 100 | 0 | % |  | 1 |
| 85 | DRIFT | K1 | AMOUNT | 0 | 100 | 0 | % |  | 1 |
| 86 | DRIFT | K2 | RATE | 0 | 100 | 45 | % |  | 1 |
| 87 | DRIFT | K3 | AGE | 0 | 100 | 0 | % |  | 1 |
| 88 | VOICE LIMIT | K3 | PHASE | 0 | 100 | 100 | % |  | 0 |
| 101 | OSC 1 KEY | K1 | KEY | 0 | 100 | 100 | % |  | 0 |
| 102 | OSC 1 KEY | K2 | PHASE | 0 | 359 | 0 | deg |  | 0 |
| 103 | OSC 1 KEY | K3 | RESET | 0 | 2 | 0 |  | FIXED, RANDOM, FREE | 0 |
| 104 | OSC 2 KEY | K1 | KEY | 0 | 100 | 100 | % |  | 0 |
| 105 | OSC 2 KEY | K2 | PHASE | 0 | 359 | 0 | deg |  | 0 |
| 106 | OSC 2 KEY | K3 | RESET | 0 | 2 | 0 |  | FIXED, RANDOM, FREE | 0 |
| 107 | OSC 3 KEY | K1 | KEY | 0 | 100 | 100 | % |  | 0 |
| 108 | OSC 3 KEY | K2 | PHASE | 0 | 359 | 0 | deg |  | 0 |
| 109 | OSC 3 KEY | K3 | RESET | 0 | 2 | 0 |  | FIXED, RANDOM, FREE | 0 |
