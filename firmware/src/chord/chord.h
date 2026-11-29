/* SPDX-License-Identifier: GPL-3.0-only */
#define SCALE(bits) ((uint16_t)(1u | (bits)))
#define S(n) (1u << (n))
static const uint16_t chord_scales[] = {
    SCALE(S(2)|S(4)|S(5)|S(7)|S(9)|S(11)), SCALE(S(2)|S(3)|S(5)|S(7)|S(8)|S(10)),
    SCALE(S(2)|S(4)|S(7)|S(9)), SCALE(S(3)|S(5)|S(7)|S(10)),
    SCALE(S(2)|S(3)|S(5)|S(7)|S(9)|S(10)), SCALE(S(2)|S(4)|S(5)|S(7)|S(9)|S(10)),
    SCALE(S(2)|S(4)|S(6)|S(7)|S(9)|S(11)), SCALE(S(1)|S(3)|S(5)|S(7)|S(8)|S(10)),
    SCALE(S(1)|S(3)|S(5)|S(6)|S(8)|S(10)), SCALE(S(2)|S(3)|S(5)|S(7)|S(8)|S(11)),
    SCALE(S(2)|S(3)|S(5)|S(7)|S(9)|S(11)), SCALE(S(2)|S(4)|S(5)|S(7)|S(8)|S(11)),
    SCALE(S(1)|S(4)|S(5)|S(7)|S(8)|S(10)), SCALE(S(2)|S(4)|S(6)|S(7)|S(9)|S(10)),
    SCALE(S(1)|S(3)|S(4)|S(6)|S(8)|S(10)), SCALE(S(2)|S(4)|S(6)|S(8)|S(10)),
    SCALE(S(1)|S(3)|S(4)|S(6)|S(7)|S(9)|S(10)), SCALE(S(2)|S(3)|S(5)|S(6)|S(8)|S(9)|S(11)),
    SCALE(S(3)|S(5)|S(6)|S(7)|S(10)), 0xfffu,
    SCALE(S(1)|S(4)|S(5)|S(7)|S(8)|S(11)), SCALE(S(2)|S(3)|S(6)|S(7)|S(8)|S(11)),
    SCALE(S(1)|S(3)|S(5)|S(7)|S(8)|S(11)), SCALE(S(2)|S(3)|S(7)|S(8)),
    SCALE(S(1)|S(5)|S(7)|S(10)), SCALE(S(1)|S(5)|S(6)|S(10)), SCALE(S(2)|S(5)|S(7)|S(9))
};
#undef SCALE
#undef S

enum { CHORD_TONES = 5, CHORD_OFF = 10 };
static const char *const chord_names[] = {
    "MAJ 6", "MAJ 7", "MAJ 9", "SUS 2", "SUS 4", "MIN 6", "MIN 7", "MIN 9", "MAJOR", "MINOR", "SINGLE"
};

static int upper_key(unsigned key)
{
    return (0x54au >> ((53u + key) % 12u)) & 1u;
}

static unsigned key_ordinal(unsigned key, int upper)
{
    unsigned ordinal = 0;
    for (unsigned k = 0; k < key; k++)
        ordinal += upper_key(k) == upper;
    return ordinal;
}

static int scale_degree(int degree, uint16_t mask)
{
    int offsets[12], count = 0;
    for (int i = 0; i < 12; i++)
        if (mask & (1u << i))
            offsets[count++] = i;
    int index = (degree % count + count) % count;
    return (degree - index) / count * 12 + offsets[index];
}

static int chord_root(unsigned key)
{
    int base = 12 * values[PARAM_OCTAVE] + values[PARAM_GLOBAL_TRANSPOSE];
    int degree = (int)key_ordinal(key, 0) - 4;
    if (!values[PARAM_CHORD_QUANT])
        return 60 + base + degree;
    int key_class = values[PARAM_CHORD_KEY];
    return 60 + base + key_class - (key_class > 6 ? 12 : 0)
        + scale_degree(degree, chord_scales[values[PARAM_CHORD_SCALE]]);
}

static int in_scale(int offset, uint16_t mask)
{
    return (mask >> ((offset % 12 + 12) % 12)) & 1u;
}

static unsigned chord_notes(int root, unsigned form, uint8_t notes[CHORD_TONES])
{
    static const int8_t intervals[][CHORD_TONES] = {
        {0,4,7,9,-1}, {0,4,7,11,-1}, {0,4,7,11,14}, {0,2,7,-1,-1},
        {0,5,7,-1,-1}, {0,3,7,9,-1}, {0,3,7,10,-1}, {0,3,7,10,14},
        {0,4,7,-1,-1}, {0,3,7,-1,-1}, {0,-1,-1,-1,-1}
    };
    unsigned count = 0;
    uint16_t mask = chord_scales[values[PARAM_CHORD_SCALE]];
    int tonic = values[PARAM_CHORD_KEY] + values[PARAM_GLOBAL_TRANSPOSE];
    for (unsigned k = 0; k < CHORD_TONES && intervals[form][k] >= 0; k++) {
        int pitch = root + intervals[form][k];
        if (values[PARAM_CHORD_QUANT] == 2 && !in_scale(pitch - tonic, mask)) {
            for (int distance = 1; distance <= 6; distance++) {
                if (in_scale(pitch - tonic - distance, mask)) {
                    pitch -= distance;
                    break;
                }
                if (in_scale(pitch - tonic + distance, mask)) {
                    pitch += distance;
                    break;
                }
            }
        }
        pitch = clamp(pitch, 0, 127);
        if (!count || notes[count - 1] != pitch)
            notes[count++] = (uint8_t)pitch;
    }
    return count;
}
