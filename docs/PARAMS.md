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
| 12 | FILTER 1 | K4 | MODE | 0 | 8 | 0 |  | LP24, BP, HP, LP12, LP6, NOTCH, PEAK, LOW SHELF, HIGH SHELF | 0 |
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
| 120 | F1 SETUP | K1 | MODEL | 0 | 6 | 0 |  | MOOG, POLYVOX, DIODE, BIQUAD, SALLEN-KEY, FORMANT, COMB | 0 |
| 121 | F1 SETUP | K2 | KEY | 0 | 100 | 0 | % |  | 1 |
| 122 | F1 SETUP | K3 | ENV AMT | -100 | 100 | 0 | % |  | 1 |
| 123 | F1 SETUP | K4 | ENV SRC | 0 | 1 | 0 |  | FILTER, AMP | 0 |
| 124 | F1 FM | K1 | SOURCE | 0 | 8 | 0 |  | OFF, OSC1, OSC2, OSC3, SUB, NOISE, F1, F2, RING | 0 |
| 125 | F1 FM | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 126 | F1 FM | K3 | SHAPE | 0 | 100 | 50 | % |  | 1 |
| 127 | F1 FM | K4 | SHIFT | -100 | 100 | 0 | % |  | 1 |
| 128 | FILTER 2 | K1 | CUTOFF | 0 | 100 | 100 | % |  | 1 |
| 129 | FILTER 2 | K2 | RESO | 0 | 100 | 0 | % |  | 1 |
| 130 | FILTER 2 | K3 | DRIVE | 0 | 100 | 0 | % |  | 1 |
| 131 | FILTER 2 | K4 | MODE | 0 | 8 | 0 |  | LP24, BP, HP, LP12, LP6, NOTCH, PEAK, LOW SHELF, HIGH SHELF | 0 |
| 132 | F2 SETUP | K1 | MODEL | 0 | 6 | 0 |  | MOOG, POLYVOX, DIODE, BIQUAD, SALLEN-KEY, FORMANT, COMB | 0 |
| 133 | F2 SETUP | K2 | KEY | 0 | 100 | 0 | % |  | 1 |
| 134 | F2 SETUP | K3 | ENV AMT | -100 | 100 | 0 | % |  | 1 |
| 135 | F2 SETUP | K4 | ENV SRC | 0 | 1 | 0 |  | FILTER, AMP | 0 |
| 136 | F2 FM | K1 | SOURCE | 0 | 8 | 0 |  | OFF, OSC1, OSC2, OSC3, SUB, NOISE, F1, F2, RING | 0 |
| 137 | F2 FM | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 138 | F2 FM | K3 | SHAPE | 0 | 100 | 50 | % |  | 1 |
| 139 | F2 FM | K4 | SHIFT | -100 | 100 | 0 | % |  | 1 |
| 140 | FILTER 3 | K1 | CUTOFF | 0 | 100 | 100 | % |  | 1 |
| 141 | FILTER 3 | K2 | RESO | 0 | 100 | 0 | % |  | 1 |
| 142 | FILTER 3 | K3 | DRIVE | 0 | 100 | 0 | % |  | 1 |
| 143 | FILTER 3 | K4 | MODE | 0 | 8 | 0 |  | LP24, BP, HP, LP12, LP6, NOTCH, PEAK, LOW SHELF, HIGH SHELF | 0 |
| 144 | F3 SETUP | K1 | MODEL | 0 | 6 | 0 |  | MOOG, POLYVOX, DIODE, BIQUAD, SALLEN-KEY, FORMANT, COMB | 0 |
| 145 | F3 SETUP | K2 | KEY | 0 | 100 | 0 | % |  | 1 |
| 146 | F3 SETUP | K3 | ENV AMT | -100 | 100 | 0 | % |  | 1 |
| 147 | F3 SETUP | K4 | ACTIVE | 0 | 1 | 0 |  | OFF, ON | 0 |
| 148 | F3 FM | K1 | SOURCE | 0 | 8 | 0 |  | OFF, OSC1, OSC2, OSC3, SUB, NOISE, F1, F2, RING | 0 |
| 149 | F3 FM | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 150 | F3 FM | K3 | SHAPE | 0 | 100 | 50 | % |  | 1 |
| 151 | F3 FM | K4 | SHIFT | -100 | 100 | 0 | % |  | 1 |
| 152 | ROUTING | K1 | ROUTE | 0 | 8 | 0 |  | SINGLE, SERIAL4, SERIAL6, SERIAL, PARALLEL, PARA MIX, SPLIT, STEREO, LP/HP SPLIT | 0 |
| 153 | ROUTING | K2 | BLEND | 0 | 100 | 50 | % |  | 1 |
| 154 | ROUTING | K3 | LINK | -100 | 100 | 0 | % |  | 1 |
| 155 | DISTORTION | K1 | TYPE | 0 | 11 | 0 |  | OFF, LIGHT, SOFT, MIDDLE, HARD, DIGITAL, SHAPER, RECTIFY, BIT REDUCE, RATE REDUCE, LOW PASS, HIGH PASS | 0 |
| 156 | DISTORTION | K2 | INTENSITY | 0 | 100 | 0 | % |  | 1 |
| 157 | DISTORTION | K3 | BOOST | 0 | 100 | 0 | % |  | 1 |
| 158 | DISTORTION | K4 | MIX | 0 | 100 | 100 | % |  | 1 |
| 159 | DIST SHAPE | K1 | SHAPE | 0 | 100 | 50 | % |  | 1 |
| 160 | FILTER ENV | K1 | ATTACK | 0 | 100 | 0 | % |  | 1 |
| 161 | FILTER ENV | K2 | DECAY | 0 | 100 | 0 | % |  | 1 |
| 162 | FILTER ENV | K3 | SUSTAIN | 0 | 100 | 100 | % |  | 1 |
| 163 | FILTER ENV | K4 | REL | 0 | 100 | 0 | % |  | 1 |
| 164 | ENV5 | K1 | ATTACK | 0 | 100 | 0 | % |  | 1 |
| 165 | ENV5 | K2 | DECAY | 0 | 100 | 0 | % |  | 1 |
| 166 | ENV5 | K3 | SUSTAIN | 0 | 100 | 100 | % |  | 1 |
| 167 | ENV5 | K4 | REL | 0 | 100 | 0 | % |  | 1 |
| 168 | ENV5 GATE | K1 | TRIGGER | 0 | 2 | 0 |  | EVERY NOTE, FIRST NOTE, LEGATO ONLY | 0 |
| 169 | ENV5 GATE | K2 | KEY PRIO | 0 | 1 | 0 |  | LAST, HIGH | 0 |
| 170 | FM TO OSC1 | K1 | OSC1 | -100 | 100 | 0 | % |  | 1 |
| 171 | FM1 TYPES | K1 | OSC1 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 172 | FM TO OSC1 | K2 | OSC2 | -100 | 100 | 0 | % |  | 1 |
| 173 | FM1 TYPES | K2 | OSC2 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 174 | FM TO OSC1 | K3 | OSC3 | -100 | 100 | 0 | % |  | 1 |
| 175 | FM1 TYPES | K3 | OSC3 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 176 | FM1 AUX | K1 | SOURCE | 0 | 3 | 0 |  | OFF, SUB, NOISE, RING | 0 |
| 177 | FM1 AUX | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 178 | FM1 AUX | K3 | TYPE | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 179 | FM TO OSC2 | K1 | OSC1 | -100 | 100 | 0 | % |  | 1 |
| 180 | FM2 TYPES | K1 | OSC1 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 181 | FM TO OSC2 | K2 | OSC2 | -100 | 100 | 0 | % |  | 1 |
| 182 | FM2 TYPES | K2 | OSC2 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 183 | FM TO OSC2 | K3 | OSC3 | -100 | 100 | 0 | % |  | 1 |
| 184 | FM2 TYPES | K3 | OSC3 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 185 | FM2 AUX | K1 | SOURCE | 0 | 3 | 0 |  | OFF, SUB, NOISE, RING | 0 |
| 186 | FM2 AUX | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 187 | FM2 AUX | K3 | TYPE | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 188 | FM TO OSC3 | K1 | OSC1 | -100 | 100 | 0 | % |  | 1 |
| 189 | FM3 TYPES | K1 | OSC1 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 190 | FM TO OSC3 | K2 | OSC2 | -100 | 100 | 0 | % |  | 1 |
| 191 | FM3 TYPES | K2 | OSC2 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 192 | FM TO OSC3 | K3 | OSC3 | -100 | 100 | 0 | % |  | 1 |
| 193 | FM3 TYPES | K3 | OSC3 | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 194 | FM3 AUX | K1 | SOURCE | 0 | 3 | 0 |  | OFF, SUB, NOISE, RING | 0 |
| 195 | FM3 AUX | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
| 196 | FM3 AUX | K3 | TYPE | 0 | 1 | 0 |  | FM, XMOD | 0 |
| 197 | RING MOD | K1 | SOURCE | 0 | 8 | 0 |  | OFF, OSC1, OSC2, OSC3, SUB, NOISE, F1, F2, RING | 0 |
| 198 | RING MOD | K2 | AMOUNT | -100 | 100 | 0 | % |  | 1 |
