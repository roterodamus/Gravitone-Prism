<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Parameters

Generated from `firmware/engine/params.tsv`. Matrix destinations use stable parameter IDs. Zero disables the destination.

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
| 15 | LFO | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 16 | LFO | K4 | PHASE | 0 | 100 | 0 | % |  | 1 |
| 17 | MACROS | K1 | MACRO1 | 0 | 100 | 0 | % |  | 1 |
| 18 | MACROS | K2 | MACRO2 | 0 | 100 | 0 | % |  | 1 |
| 19 | MACROS | K3 | MACRO3 | 0 | 100 | 0 | % |  | 1 |
| 20 | MACROS | K4 | MACRO4 | 0 | 100 | 0 | % |  | 1 |
| 21 | OSC 1 | K1 | MODEL | 0 | 15 | 0 |  | SINE, TRI, SAW, PULSE, SAW BLEND, FORMANT, STRING, FM 2OP, RECT SINE, OCTAVE COLOR, CHIP STEPS, SKEW TRI, CZ BEND, FEEDBACK SIN, PULSE DIV, GRAIN SWARM | 0 |
| 22 | OSC 1 | K2 | LEVEL | 0 | 100 | 100 | % |  | 1 |
| 23 | OSC 1 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 24 | OSC 1 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 25 | OSC 1 SHP | Model-dependent | WIDTH | 5 | 95 | 50 | % |  | 1 |
| 29 | OSC 2 | K1 | MODEL | 0 | 7 | 0 |  | SINE, TRI, SAW, PULSE, SAW BLEND, FORMANT, STRING, FM 2OP | 0 |
| 30 | OSC 2 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 31 | OSC 2 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 32 | OSC 2 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 33 | OSC 2 SHP | Model-dependent | WIDTH | 5 | 95 | 50 | % |  | 1 |
| 37 | OSC 3 | K1 | MODEL | 0 | 7 | 0 |  | SINE, TRI, SAW, PULSE, SAW BLEND, FORMANT, STRING, FM 2OP | 0 |
| 38 | OSC 3 | K2 | LEVEL | 0 | 100 | 0 | % |  | 1 |
| 39 | OSC 3 | K3 | COARSE | -24 | 24 | 0 | st |  | 1 |
| 40 | OSC 3 | K4 | FINE | -100 | 100 | 0 | ct |  | 1 |
| 41 | OSC 3 SHP | Model-dependent | WIDTH | 5 | 95 | 50 | % |  | 1 |
| 45 | VOICE LIMIT | K1 | VOICES | 1 | 32 | 4 |  |  | 0 |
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
| 123 | F1 SETUP | K4 | ENV SRC | 0 | 3 | 0 |  | FILTER, AMP, ENV3, ENV4 | 0 |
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
| 135 | F2 SETUP | K4 | ENV SRC | 0 | 3 | 0 |  | FILTER, AMP, ENV3, ENV4 | 0 |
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
| 220 | AMP TIME | K1 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 221 | AMP TIME | K2 | HOLD | 0 | 100 | 0 | % |  | 0 |
| 222 | AMP TIME | K3 | VEL | 0 | 100 | 0 | % |  | 0 |
| 223 | AMP TIME | K4 | KEY | -100 | 100 | 0 | % |  | 0 |
| 224 | AMP CURVE | K1 | A SLOPE | -100 | 100 | 0 | % |  | 0 |
| 225 | AMP CURVE | K2 | D SLOPE | -100 | 100 | 0 | % |  | 0 |
| 226 | AMP CURVE | K3 | R SLOPE | -100 | 100 | 0 | % |  | 0 |
| 227 | AMP CURVE | K4 | LOOP | 0 | 1 | 0 |  | OFF, AD | 0 |
| 228 | AMP RESET | K1 | RETRIGGER | 0 | 2 | 0 |  | AUTO, NOTE, LEGATO | 0 |
| 229 | FENV TIME | K1 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 230 | FENV TIME | K2 | HOLD | 0 | 100 | 0 | % |  | 0 |
| 231 | FENV TIME | K3 | VEL | 0 | 100 | 0 | % |  | 0 |
| 232 | FENV TIME | K4 | KEY | -100 | 100 | 0 | % |  | 0 |
| 233 | FENV CURVE | K1 | A SLOPE | -100 | 100 | 0 | % |  | 0 |
| 234 | FENV CURVE | K2 | D SLOPE | -100 | 100 | 0 | % |  | 0 |
| 235 | FENV CURVE | K3 | R SLOPE | -100 | 100 | 0 | % |  | 0 |
| 236 | FENV CURVE | K4 | LOOP | 0 | 1 | 0 |  | OFF, AD | 0 |
| 237 | FENV RESET | K1 | RETRIGGER | 0 | 2 | 0 |  | AUTO, NOTE, LEGATO | 0 |
| 238 | ENV3 | K1 | ATTACK | 0 | 100 | 0 | % |  | 1 |
| 239 | ENV3 | K2 | DECAY | 0 | 100 | 0 | % |  | 1 |
| 240 | ENV3 | K3 | SUSTAIN | 0 | 100 | 100 | % |  | 1 |
| 241 | ENV3 | K4 | REL | 0 | 100 | 0 | % |  | 1 |
| 242 | ENV3 TIME | K1 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 243 | ENV3 TIME | K2 | HOLD | 0 | 100 | 0 | % |  | 0 |
| 244 | ENV3 TIME | K3 | VEL | 0 | 100 | 0 | % |  | 0 |
| 245 | ENV3 TIME | K4 | KEY | -100 | 100 | 0 | % |  | 0 |
| 246 | ENV3 CURVE | K1 | A SLOPE | -100 | 100 | 0 | % |  | 0 |
| 247 | ENV3 CURVE | K2 | D SLOPE | -100 | 100 | 0 | % |  | 0 |
| 248 | ENV3 CURVE | K3 | R SLOPE | -100 | 100 | 0 | % |  | 0 |
| 249 | ENV3 CURVE | K4 | LOOP | 0 | 1 | 0 |  | OFF, AD | 0 |
| 250 | ENV3 RESET | K1 | RETRIGGER | 0 | 2 | 0 |  | AUTO, NOTE, LEGATO | 0 |
| 251 | ENV4 | K1 | ATTACK | 0 | 100 | 0 | % |  | 1 |
| 252 | ENV4 | K2 | DECAY | 0 | 100 | 0 | % |  | 1 |
| 253 | ENV4 | K3 | SUSTAIN | 0 | 100 | 100 | % |  | 1 |
| 254 | ENV4 | K4 | REL | 0 | 100 | 0 | % |  | 1 |
| 255 | ENV4 TIME | K1 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 256 | ENV4 TIME | K2 | HOLD | 0 | 100 | 0 | % |  | 0 |
| 257 | ENV4 TIME | K3 | VEL | 0 | 100 | 0 | % |  | 0 |
| 258 | ENV4 TIME | K4 | KEY | -100 | 100 | 0 | % |  | 0 |
| 259 | ENV4 CURVE | K1 | A SLOPE | -100 | 100 | 0 | % |  | 0 |
| 260 | ENV4 CURVE | K2 | D SLOPE | -100 | 100 | 0 | % |  | 0 |
| 261 | ENV4 CURVE | K3 | R SLOPE | -100 | 100 | 0 | % |  | 0 |
| 262 | ENV4 CURVE | K4 | LOOP | 0 | 1 | 0 |  | OFF, AD | 0 |
| 263 | ENV4 RESET | K1 | RETRIGGER | 0 | 2 | 0 |  | AUTO, NOTE, LEGATO | 0 |
| 264 | ENV5 TIME | K1 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 265 | ENV5 TIME | K2 | HOLD | 0 | 100 | 0 | % |  | 0 |
| 266 | ENV5 TIME | K3 | VEL | 0 | 100 | 0 | % |  | 0 |
| 267 | ENV5 TIME | K4 | KEY | -100 | 100 | 0 | % |  | 0 |
| 268 | ENV5 CURVE | K1 | A SLOPE | -100 | 100 | 0 | % |  | 0 |
| 269 | ENV5 CURVE | K2 | D SLOPE | -100 | 100 | 0 | % |  | 0 |
| 270 | ENV5 CURVE | K3 | R SLOPE | -100 | 100 | 0 | % |  | 0 |
| 271 | ENV5 CURVE | K4 | LOOP | 0 | 1 | 0 |  | OFF, AD | 0 |
| 272 | ENV5 RESET | K1 | RETRIGGER | 0 | 2 | 0 |  | AUTO, NOTE, LEGATO | 0 |
| 273 | LFO1 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 274 | LFO1 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 275 | LFO1 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 276 | LFO1 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 277 | LFO1 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 278 | LFO1 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 279 | LFO1 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 280 | LFO1 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 281 | LFO1 ENV | K1 | ATTACK | 0 | 100 | 0 | % |  | 0 |
| 282 | LFO1 ENV | K2 | DECAY | 0 | 100 | 0 | % |  | 0 |
| 283 | LFO1 ENV | K3 | ENV AMT | 0 | 100 | 0 | % |  | 0 |
| 284 | LFO2 | K1 | RATE | 0 | 100 | 35 | % |  | 0 |
| 285 | LFO2 | K2 | DEPTH | 0 | 100 | 0 | % |  | 0 |
| 286 | LFO2 | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 287 | LFO2 | K4 | PHASE | 0 | 100 | 0 | % |  | 0 |
| 288 | LFO2 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 289 | LFO2 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 290 | LFO2 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 291 | LFO2 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 292 | LFO2 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 293 | LFO2 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 294 | LFO2 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 295 | LFO2 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 296 | LFO2 ENV | K1 | ATTACK | 0 | 100 | 0 | % |  | 0 |
| 297 | LFO2 ENV | K2 | DECAY | 0 | 100 | 0 | % |  | 0 |
| 298 | LFO2 ENV | K3 | ENV AMT | 0 | 100 | 0 | % |  | 0 |
| 299 | LFO3 | K1 | RATE | 0 | 100 | 35 | % |  | 0 |
| 300 | LFO3 | K2 | DEPTH | 0 | 100 | 0 | % |  | 0 |
| 301 | LFO3 | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 302 | LFO3 | K4 | PHASE | 0 | 100 | 0 | % |  | 0 |
| 303 | LFO3 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 304 | LFO3 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 305 | LFO3 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 306 | LFO3 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 307 | LFO3 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 308 | LFO3 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 309 | LFO3 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 310 | LFO3 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 311 | LFO3 ENV | K1 | ATTACK | 0 | 100 | 0 | % |  | 0 |
| 312 | LFO3 ENV | K2 | DECAY | 0 | 100 | 0 | % |  | 0 |
| 313 | LFO3 ENV | K3 | ENV AMT | 0 | 100 | 0 | % |  | 0 |
| 314 | LFO4 | K1 | RATE | 0 | 100 | 35 | % |  | 0 |
| 315 | LFO4 | K2 | DEPTH | 0 | 100 | 0 | % |  | 0 |
| 316 | LFO4 | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 317 | LFO4 | K4 | PHASE | 0 | 100 | 0 | % |  | 0 |
| 318 | LFO4 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 319 | LFO4 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 320 | LFO4 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 321 | LFO4 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 322 | LFO4 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 323 | LFO4 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 324 | LFO4 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 325 | LFO4 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 326 | LFO5 | K1 | RATE | 0 | 100 | 35 | % |  | 0 |
| 327 | LFO5 | K2 | DEPTH | 0 | 100 | 0 | % |  | 0 |
| 328 | LFO5 | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 329 | LFO5 | K4 | PHASE | 0 | 100 | 0 | % |  | 0 |
| 330 | LFO5 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 331 | LFO5 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 332 | LFO5 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 333 | LFO5 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 334 | LFO5 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 335 | LFO5 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 336 | LFO5 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 337 | LFO5 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 338 | LFO6 | K1 | RATE | 0 | 100 | 35 | % |  | 0 |
| 339 | LFO6 | K2 | DEPTH | 0 | 100 | 0 | % |  | 0 |
| 340 | LFO6 | K3 | SHAPE | 0 | 7 | 0 |  | SINE, TRI, SQ, SAW UP, SAW DOWN, S&H, S&GLIDE, SMOOTH | 0 |
| 341 | LFO6 | K4 | PHASE | 0 | 100 | 0 | % |  | 0 |
| 342 | LFO6 SHAPE | K1 | SYM | 0 | 100 | 50 | % |  | 0 |
| 343 | LFO6 SHAPE | K2 | DELAY | 0 | 100 | 0 | % |  | 0 |
| 344 | LFO6 SHAPE | K3 | FADE | 0 | 100 | 0 | % |  | 0 |
| 345 | LFO6 SHAPE | K4 | KEY | 0 | 100 | 0 | % |  | 0 |
| 346 | LFO6 CLOCK | K1 | SCOPE | 0 | 1 | 0 |  | GLOBAL, VOICE | 0 |
| 347 | LFO6 CLOCK | K2 | RESET | 0 | 2 | 0 |  | FREE, NOTE, CLOCK | 0 |
| 348 | LFO6 CLOCK | K3 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 349 | LFO6 CLOCK | K4 | DIVISION | 0 | 6 | 3 |  | 4 BEATS, 2 BEATS, 1 BEAT, 1/2 BEAT, 1/4 BEAT, 1/8 BEAT, TRIPLET | 0 |
| 350 | MOD 1 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 351 | MOD 1 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 352 | MOD 1 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 353 | MOD 1 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 354 | MOD 1 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 355 | MOD 2 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 356 | MOD 2 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 357 | MOD 2 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 358 | MOD 2 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 359 | MOD 2 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 360 | MOD 3 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 361 | MOD 3 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 362 | MOD 3 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 363 | MOD 3 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 364 | MOD 3 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 365 | MOD 4 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 366 | MOD 4 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 367 | MOD 4 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 368 | MOD 4 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 369 | MOD 4 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 370 | MOD 5 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 371 | MOD 5 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 372 | MOD 5 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 373 | MOD 5 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 374 | MOD 5 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 375 | MOD 6 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 376 | MOD 6 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 377 | MOD 6 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 378 | MOD 6 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 379 | MOD 6 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 380 | MOD 7 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 381 | MOD 7 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 382 | MOD 7 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 383 | MOD 7 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 384 | MOD 7 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 385 | MOD 8 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 386 | MOD 8 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 387 | MOD 8 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 388 | MOD 8 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 389 | MOD 8 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 390 | MOD 9 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 391 | MOD 9 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 392 | MOD 9 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 393 | MOD 9 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 394 | MOD 9 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 395 | MOD 10 | K1 | SOURCE | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 396 | MOD 10 | K2 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 397 | MOD 10 | K3 | AMOUNT | -100 | 100 | 0 | % |  | 0 |
| 398 | MOD 10 | K4 | VIA | 0 | 27 | 0 |  | OFF, LFO1, LFO2, LFO3, LFO4, LFO5, LFO6, AMP, FILTER, ENV3, ENV4, ENV5, VELOCITY, PRESSURE, MOD WHEEL, BEND, KEY, RANDOM, MACRO1, MACRO2, MACRO3, MACRO4, CC A, CC B, CONSTANT, NOTE BEND, NOTE PRESS, NOTE SLIDE | 0 |
| 399 | MOD 10 CURVE | K1 | CURVE | 0 | 2 | 0 |  | LINEAR, EXP, STEP | 0 |
| 400 | MAC 1 MAP 1 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 401 | MAC 1 MAP 1 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 402 | MAC 1 MAP 1 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 403 | MAC 1 MAP 2 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 404 | MAC 1 MAP 2 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 405 | MAC 1 MAP 2 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 406 | MAC 1 MAP 3 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 407 | MAC 1 MAP 3 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 408 | MAC 1 MAP 3 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 409 | MAC 1 MAP 4 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 410 | MAC 1 MAP 4 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 411 | MAC 1 MAP 4 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 412 | MAC 1 MAP 5 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 413 | MAC 1 MAP 5 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 414 | MAC 1 MAP 5 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 415 | MAC 1 MAP 6 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 416 | MAC 1 MAP 6 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 417 | MAC 1 MAP 6 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 418 | MAC 1 MAP 7 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 419 | MAC 1 MAP 7 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 420 | MAC 1 MAP 7 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 421 | MAC 1 MAP 8 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 422 | MAC 1 MAP 8 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 423 | MAC 1 MAP 8 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 424 | MAC 2 MAP 1 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 425 | MAC 2 MAP 1 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 426 | MAC 2 MAP 1 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 427 | MAC 2 MAP 2 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 428 | MAC 2 MAP 2 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 429 | MAC 2 MAP 2 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 430 | MAC 2 MAP 3 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 431 | MAC 2 MAP 3 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 432 | MAC 2 MAP 3 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 433 | MAC 2 MAP 4 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 434 | MAC 2 MAP 4 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 435 | MAC 2 MAP 4 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 436 | MAC 2 MAP 5 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 437 | MAC 2 MAP 5 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 438 | MAC 2 MAP 5 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 439 | MAC 2 MAP 6 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 440 | MAC 2 MAP 6 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 441 | MAC 2 MAP 6 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 442 | MAC 2 MAP 7 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 443 | MAC 2 MAP 7 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 444 | MAC 2 MAP 7 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 445 | MAC 2 MAP 8 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 446 | MAC 2 MAP 8 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 447 | MAC 2 MAP 8 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 448 | MAC 3 MAP 1 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 449 | MAC 3 MAP 1 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 450 | MAC 3 MAP 1 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 451 | MAC 3 MAP 2 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 452 | MAC 3 MAP 2 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 453 | MAC 3 MAP 2 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 454 | MAC 3 MAP 3 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 455 | MAC 3 MAP 3 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 456 | MAC 3 MAP 3 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 457 | MAC 3 MAP 4 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 458 | MAC 3 MAP 4 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 459 | MAC 3 MAP 4 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 460 | MAC 3 MAP 5 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 461 | MAC 3 MAP 5 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 462 | MAC 3 MAP 5 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 463 | MAC 3 MAP 6 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 464 | MAC 3 MAP 6 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 465 | MAC 3 MAP 6 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 466 | MAC 3 MAP 7 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 467 | MAC 3 MAP 7 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 468 | MAC 3 MAP 7 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 469 | MAC 3 MAP 8 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 470 | MAC 3 MAP 8 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 471 | MAC 3 MAP 8 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 472 | MAC 4 MAP 1 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 473 | MAC 4 MAP 1 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 474 | MAC 4 MAP 1 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 475 | MAC 4 MAP 2 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 476 | MAC 4 MAP 2 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 477 | MAC 4 MAP 2 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 478 | MAC 4 MAP 3 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 479 | MAC 4 MAP 3 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 480 | MAC 4 MAP 3 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 481 | MAC 4 MAP 4 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 482 | MAC 4 MAP 4 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 483 | MAC 4 MAP 4 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 484 | MAC 4 MAP 5 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 485 | MAC 4 MAP 5 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 486 | MAC 4 MAP 5 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 487 | MAC 4 MAP 6 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 488 | MAC 4 MAP 6 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 489 | MAC 4 MAP 6 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 490 | MAC 4 MAP 7 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 491 | MAC 4 MAP 7 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 492 | MAC 4 MAP 7 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 493 | MAC 4 MAP 8 | K1 | DEST | 0 | 1023 | 0 |  |  | 0 |
| 494 | MAC 4 MAP 8 | K2 | DEPTH | -100 | 100 | 0 | % |  | 0 |
| 495 | MAC 4 MAP 8 | K3 | POLARITY | 0 | 2 | 0 |  | UNI+, UNI-, BIPOLAR | 0 |
| 496 | MOD CLOCK | K1 | BPM | 30 | 300 | 120 | BPM |  | 0 |
| 497 | MOD CLOCK | K2 | CC A | 0 | 119 | 16 |  |  | 0 |
| 498 | MOD CLOCK | K3 | CC B | 0 | 119 | 17 |  |  | 0 |
| 520 | FILTER DRIFT | K1 | F1 DEPTH | 0 | 100 | 0 | % |  | 1 |
| 521 | FILTER DRIFT | K2 | F2 DEPTH | 0 | 100 | 0 | % |  | 1 |
| 522 | FILTER DRIFT | K3 | F3 DEPTH | 0 | 100 | 0 | % |  | 1 |
| 530 | CHORUS | K1 | MIX | 0 | 100 | 0 | % |  | 1 |
| 531 | CHORUS | K2 | RATE | 1 | 100 | 22 | % |  | 1 |
| 532 | CHORUS | K3 | DEPTH | 0 | 100 | 40 | % |  | 1 |
| 533 | CHORUS | K4 | DELAY | 6 | 35 | 18 | ms |  | 1 |
| 534 | PHASER | K1 | MIX | 0 | 100 | 0 | % |  | 1 |
| 535 | PHASER | K2 | RATE | 1 | 100 | 16 | % |  | 1 |
| 536 | PHASER | K3 | DEPTH | 0 | 100 | 60 | % |  | 1 |
| 537 | PHASER | K4 | FEEDBACK | -85 | 85 | 25 | % |  | 1 |
| 538 | PHASER SETUP | K1 | STAGES | 0 | 2 | 1 |  | 4, 6, 8 | 0 |
| 539 | DELAY | K1 | MIX | 0 | 100 | 0 | % |  | 1 |
| 540 | DELAY | K2 | TIME | 10 | 550 | 250 | ms |  | 1 |
| 541 | DELAY | K3 | FEEDBACK | 0 | 92 | 38 | % |  | 1 |
| 542 | DELAY | K4 | TONE | 0 | 100 | 56 | % |  | 1 |
| 543 | DELAY CLOCK | K1 | CLOCK | 0 | 2 | 0 |  | FREE, INTERNAL, MIDI | 0 |
| 544 | DELAY CLOCK | K2 | DIVISION | 0 | 6 | 3 |  | 2 BEATS, 1 BEAT, 3/4 BEAT, 1/2 BEAT, 1/3 BEAT, 1/4 BEAT, 1/8 BEAT | 0 |
| 545 | DELAY CLOCK | K3 | SPREAD | 0 | 100 | 100 | % |  | 1 |
| 546 | REVERB | K1 | MIX | 0 | 100 | 0 | % |  | 1 |
| 547 | REVERB | K2 | SIZE | 0 | 100 | 55 | % |  | 1 |
| 548 | REVERB | K3 | DAMP | 0 | 100 | 55 | % |  | 1 |
| 549 | REVERB | K4 | PRE DELAY | 0 | 90 | 14 | ms |  | 1 |
| 550 | COMPRESSOR | K1 | ACTIVE | 0 | 1 | 0 |  | OFF, ON | 0 |
| 551 | COMPRESSOR | K2 | THRESHOLD | -48 | 0 | -14 | dB |  | 1 |
| 552 | COMPRESSOR | K3 | RATIO | 1 | 16 | 4 | :1 |  | 1 |
| 553 | COMPRESSOR | K4 | MAKEUP | 0 | 18 | 0 | dB |  | 1 |
| 554 | COMP DYNAMICS | K1 | ATTACK | 1 | 100 | 12 | ms |  | 1 |
| 555 | COMP DYNAMICS | K2 | RELEASE | 10 | 500 | 100 | ms |  | 1 |
| 556 | COMP DYNAMICS | K3 | KNEE | 0 | 18 | 6 | dB |  | 1 |
| 557 | OSC 1 KEY | K4 | TABLE | 0 | 1 | 0 |  | MORPH, SPECTRAL | 0 |
| 558 | OSC 2 KEY | K4 | TABLE | 0 | 1 | 0 |  | MORPH, SPECTRAL | 0 |
| 559 | OSC 3 KEY | K4 | TABLE | 0 | 1 | 0 |  | MORPH, SPECTRAL | 0 |
| 600 | GLOBAL | K1 | ACCEL | 0 | 1 | 0 |  | OFF, ON | 0 |
| 601 | GLOBAL | K2 | VELOCITY | -5 | 5 | 0 |  |  | 0 |
| 602 | GLOBAL | K3 | LED DIM | 0 | 100 | 40 | % |  | 0 |
| 603 | GLOBAL | K4 | TUNE | -100 | 100 | 0 | ct |  | 0 |
| 604 | GLOBAL MIDI | K1 | CHANNEL | 0 | 16 | 0 |  |  | 0 |
| 605 | GLOBAL MIDI | K2 | THRU | 0 | 1 | 0 |  | OFF, ON | 0 |
| 606 | GLOBAL MIDI | K3 | TRANSPOSE | -24 | 24 | 0 | st |  | 0 |
| 607 | CHORD | K1 | QUANTIZE | 0 | 2 | 1 |  | OFF, ROOTS, FULL | 0 |
| 608 | CHORD | K2 | KEY | 0 | 11 | 0 |  | C, C#, D, D#, E, F, F#, G, G#, A, A#, B | 0 |
| 609 | CHORD | K3 | SCALE | 0 | 26 | 0 |  | MAJOR, NAT MINOR, MAJ PENT, MIN PENT, DORIAN, MIXOLYDIAN, LYDIAN, PHRYGIAN, LOCRIAN, HARM MINOR, MEL MINOR, HARM MAJOR, PHRYG DOM, LYDIAN DOM, ALTERED, WHOLE TONE, DIM HALF, DIM WHOLE, BLUES, CHR, DOUBLE HARM, HUNG MINOR, NEAP MINOR, HIRAJOSHI, IN SEN, IWATO, YO | 0 |
| 611 | CHORD SETUP | K1 | LOCK | 0 | 1 | 1 |  | HELD, LATCHED | 0 |
| 612 | CHORD SETUP | K2 | LIGHTS | 0 | 1 | 1 |  | PLAYED, SCALE | 0 |
| 613 | ARP | K1 | ACTIVE | 0 | 1 | 0 |  | OFF, ON | 0 |
| 614 | ARP | K2 | TYPE | 0 | 6 | 0 |  | UP, DOWN, UP DOWN, DOWN UP, RANDOM, PLAYED, CHORD | 0 |
| 615 | ARP | K3 | OCTAVES | 1 | 4 | 1 |  |  | 0 |
| 616 | ARP | K4 | DIVISION | 0 | 6 | 3 |  | 1 BEAT, 1/2 BEAT, TRIPLET, 1/4 BEAT, 1/6 BEAT, 1/8 BEAT, 1/12 BEAT | 0 |
| 617 | ARP CLOCK | K1 | GATE | 5 | 99 | 55 | % |  | 0 |
| 618 | ARP CLOCK | K2 | SWING | 0 | 75 | 0 | % |  | 0 |
| 619 | ARP CLOCK | K3 | CLOCK | 0 | 1 | 0 |  | INTERNAL, MIDI | 0 |
| 620 | ARP CLOCK | K4 | LATCH | 0 | 1 | 0 |  | OFF, ON | 0 |
| 621 | ARP SETUP | K1 | HOLD | 0 | 1 | 0 |  | OFF, ON | 0 |
| 622 | ARP SETUP | K2 | STEPS | 1 | 16 | 16 |  |  | 0 |
| 623 | ARP SETUP | K3 | MIDI OUT | 0 | 1 | 0 |  | OFF, ON | 0 |
| 624 | ARP SETUP | K4 | KEY TRACK | 0 | 1 | 0 |  | OFF, ON | 0 |
| 625 | ARP 1 TO 4 | K1 | STEP 1 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 626 | ARP 1 TO 4 | K2 | STEP 2 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 627 | ARP 1 TO 4 | K3 | STEP 3 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 628 | ARP 1 TO 4 | K4 | STEP 4 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 629 | ARP 5 TO 8 | K1 | STEP 5 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 630 | ARP 5 TO 8 | K2 | STEP 6 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 631 | ARP 5 TO 8 | K3 | STEP 7 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 632 | ARP 5 TO 8 | K4 | STEP 8 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 633 | ARP 9 TO 12 | K1 | STEP 9 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 634 | ARP 9 TO 12 | K2 | STEP 10 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 635 | ARP 9 TO 12 | K3 | STEP 11 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 636 | ARP 9 TO 12 | K4 | STEP 12 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 637 | ARP 13 TO 16 | K1 | STEP 13 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 638 | ARP 13 TO 16 | K2 | STEP 14 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 639 | ARP 13 TO 16 | K3 | STEP 15 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 640 | ARP 13 TO 16 | K4 | STEP 16 | 0 | 3 | 1 |  | REST, ON, ACCENT, TIE | 0 |
| 641 | CHORD SETUP | K3 | LAYOUT | 0 | 1 | 0 |  | TOP, SIDE | 0 |
| 642 | PERFORMANCE | K1 | CEILING | 0 | 10 | 10 |  | 4, 8, 12, 16, 20, 24, 28, 32, 3, 5, 6 | 0 |
| 643 | PERFORMANCE | K2 | RATE | 0 | 1 | 0 |  | 44.1 KHZ, 22.05 KHZ | 0 |
| 644 | PERFORMANCE | K3 | OSC | 0 | 1 | 0 |  | FULL, ECONOMY | 0 |
| 645 | PERFORMANCE | K4 | GUARD | 0 | 1 | 1 |  | SAFE, UNSAFE | 0 |
| 646 | PERF OPTIONS | K1 | FX MODE | 0 | 4 | 0 |  | FULL, BLOCK LFO, LITE, LITE+MERGE, COMP MERGE | 0 |
| 647 | PERF OPTIONS | K2 | CLIP | 0 | 1 | 1 |  | REFERENCE, FAST | 0 |
| 648 | PERF OPTIONS | K3 | FX CPU2 | 0 | 1 | 1 |  | INLINE, PIPELINE | 0 |
| 649 | PERF OPTIONS | K4 | PM LOOP | 0 | 3 | 0 |  | STANDARD, INTEGER, UNROLLED, BOTH | 0 |
| 650 | REVERB TYPE | K1 | TYPE | 0 | 5 | 2 |  | HALL, PLATE, HALL, ROOM, SPRING, SPACE | 0 |
| 651 | REVERB TONE | K1 | DECAY | 0 | 100 | 55 | % |  | 1 |
| 652 | REVERB TONE | K2 | DIFF | 0 | 100 | 78 | % |  | 1 |
| 653 | REVERB TONE | K3 | MOD | 0 | 100 | 32 | % |  | 1 |
| 654 | REVERB TONE | K4 | LOW CUT | 0 | 100 | 15 | % |  | 1 |
| 656 | CHORD | K4 | STRUM | 0 | 4 | 0 |  | OFF, UP, DOWN, ALTERNATE, OUTSIDE IN | 0 |
| 657 | CHORD SETUP | K4 | STRUM SPEED | 0 | 100 | 75 | % |  | 0 |
| 658 | PITCH BEND | K1 | DOWN | -24 | 0 | -2 | st |  | 0 |
| 659 | PITCH BEND | K2 | UP | 0 | 24 | 2 | st |  | 0 |
| 660 | PITCH BEND | K3 | OCTAVE | -5 | 5 | 0 | oct |  | 0 |
| 661 | ARP PATTERN | K1 | PATTERN | 0 | 8 | 0 |  | CUSTOM, OFFBEAT, GALLOP, TRESILLO, BACKBEAT, CLAVE, STUTTER, PUSH PULL, LONG SHORT | 0 |
| 662 | PERFORMANCE | Model-dependent | ALGORITHM | 0 | 6 | 0 |  | BPM, MACRO 1, MACRO 2, MACRO 3, MACRO 4, MOD WHEEL, FAVORITES | 0 |
| 663 | GLOBAL MIDI | Model-dependent | MPE | 0 | 1 | 0 |  | OFF, LOWER | 0 |
| 664 | GLOBAL MIDI | Model-dependent | MPE BEND | 0 | 96 | 48 | st |  | 0 |
| 665 | GLOBAL | Model-dependent | OCT BEND | 0 | 7 | 3 |  | OFF, INSTANT, VERY FAST, FAST, MEDIUM, SLOW, VERY SLOW, GLIDE | 0 |
| 666 | COMP DYNAMICS | K4 | PATCH GAIN | -18 | 18 | 0 | dB |  | 0 |
| 667 | GLOBAL MIDI | Model-dependent | CHORD CH | 0 | 16 | 0 |  | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | 0 |
| 668 | VOICE LIMIT | K4 | VEL SENS | 0 | 100 | 100 | % |  | 0 |
| 669 | GLOBAL MIDI | Model-dependent | BLUETOOTH AUTO CONNECT | 0 | 1 | 0 |  | OFF, ON | 0 |

**OSC 1 RECT SINE** — P1 -, P2 -, P3 -.

**OSC 1 OCTAVE COLOR** — P1 Amount, P2 Color, P3 -.

**OSC 1 CHIP STEPS** — P1 Wave, P2 -, P3 -.

**OSC 1 SKEW TRI** — P1 Skew, P2 -, P3 -.

**OSC 1 CZ BEND** — P1 Bend, P2 Knee, P3 -.

**OSC 1 FEEDBACK SIN** — P1 Feedback, P2 Movement, P3 -.

**OSC 1 PULSE DIV** — P1 Divide, P2 -, P3 -.

**OSC 1 GRAIN SWARM** — P1 Density, P2 Spread, P3 Mix.
