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

enum { CHORD_TONES = 8, CHORD_HOLD = 10 };
enum { CHORD_NEUTRAL, CHORD_MAJOR, CHORD_MINOR, CHORD_DIM };
enum { ADD2 = 1u << 2, ADD4 = 1u << 5, ADD6 = 1u << 9, FLAT7 = 1u << 10,
       ADD7 = 1u << 11, ADD9 = 1u << 14 };
struct chord_button { uint8_t quality; uint16_t additions; };
static const struct chord_button top_buttons[] = {
    {CHORD_MAJOR, ADD6}, {CHORD_MAJOR, ADD7}, {CHORD_MAJOR, ADD9},
    {CHORD_NEUTRAL, ADD2}, {CHORD_NEUTRAL, ADD4}, {CHORD_MINOR, ADD6},
    {CHORD_MINOR, FLAT7}, {CHORD_MINOR, ADD9}, {CHORD_MAJOR, 0}, {CHORD_MINOR, 0},
};
static const struct chord_button side_buttons[] = {
    {CHORD_MAJOR, 0}, {CHORD_MINOR, 0}, {CHORD_DIM, 0},
    {CHORD_NEUTRAL, ADD2}, {CHORD_NEUTRAL, ADD4}, {CHORD_NEUTRAL, FLAT7}, {CHORD_NEUTRAL, ADD9},
};

struct chord_voicing { uint16_t buttons, additions; uint8_t quality; };
struct chord_gesture {
    uint16_t held, stroke, latched;
    uint8_t order[CHORD_HOLD], count;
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

static int chord_button_at(unsigned key)
{
    if (!values[PARAM_CHORD_LAYOUT])
        return upper_key(key) ? (int)key_ordinal(key, 1) : -1;
    /* The leftmost seven keys alternate white and black, starting on F. */
    if (key >= 7u)
        return -1;
    return (int)(key / 2u) + (key % 2u ? 0 : 3);
}

static struct chord_voicing chord_resolve(const struct chord_gesture *gesture, uint16_t mask)
{
    const struct chord_button *buttons = values[PARAM_CHORD_LAYOUT] ? side_buttons : top_buttons;
    int votes[4] = {0};
    unsigned winner = CHORD_NEUTRAL;
    for (unsigned i = 0; i < gesture->count; i++) {
        unsigned button = gesture->order[i];
        unsigned quality = buttons[button].quality;
        if ((mask & (1u << button)) && quality && ++votes[quality] >= votes[winner])
            winner = quality;
    }
    struct chord_voicing voicing = {.quality = (uint8_t)winner};
    for (unsigned i = 0; i < gesture->count; i++) {
        unsigned button = gesture->order[i];
        unsigned quality = buttons[button].quality;
        if ((mask & (1u << button)) && (!quality || quality == winner)) {
            voicing.buttons |= 1u << button;
            voicing.additions |= buttons[button].additions;
        }
    }
    return voicing;
}

static struct chord_voicing chord_gesture_update(struct chord_gesture *gesture, uint16_t held)
{
    uint16_t pressed = held & ~gesture->held;
    if (pressed && !gesture->held) {
        gesture->count = 0;
        gesture->stroke = 0;
    }
    for (unsigned k = 0; k < CHORD_HOLD; k++) {
        if (!(pressed & (1u << k)))
            continue;
        unsigned at = 0;
        while (at < gesture->count && gesture->order[at] != k)
            at++;
        if (at == gesture->count)
            gesture->count++;
        for (; at + 1u < gesture->count; at++)
            gesture->order[at] = gesture->order[at + 1u];
        gesture->order[at] = (uint8_t)k;
    }
    gesture->stroke |= held;
    if (values[PARAM_CHORD_LOCK] && gesture->held && !held) {
        uint16_t selected = chord_resolve(gesture, gesture->stroke).buttons;
        gesture->latched = selected == gesture->latched ? 0 : selected;
    }
    gesture->held = held;
    uint16_t active = values[PARAM_CHORD_LOCK] ? (held ? gesture->stroke : gesture->latched) : held;
    return chord_resolve(gesture, active);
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

static int in_scale(int offset, uint16_t mask)
{
    return (mask >> ((offset % 12 + 12) % 12)) & 1u;
}

static int chord_snap(int pitch, int tonic, uint16_t scale, int direction)
{
    if (in_scale(pitch - tonic, scale))
        return pitch;
    for (int distance = 1; distance <= 6; distance++) {
        if (in_scale(pitch - tonic + direction * distance, scale))
            return pitch + direction * distance;
        if (in_scale(pitch - tonic - direction * distance, scale))
            return pitch - direction * distance;
    }
    return pitch;
}

static int chord_root(unsigned key)
{
    int base = 12 * values[PARAM_OCTAVE] + values[PARAM_GLOBAL_TRANSPOSE];
    int quant = values[PARAM_CHORD_QUANT];
    int key_class = values[PARAM_CHORD_KEY];
    uint16_t scale = chord_scales[values[PARAM_CHORD_SCALE]];
    if (values[PARAM_CHORD_LAYOUT]) {
        int pitch = 53 + (int)key;
        return base + (quant ? chord_snap(pitch, key_class, scale, upper_key(key) ? -1 : 1) : pitch);
    }
    int degree = (int)key_ordinal(key, 0) - 4;
    if (!quant)
        return 60 + base + degree;
    return 60 + base + key_class - (key_class > 6 ? 12 : 0) + scale_degree(degree, scale);
}

static int chord_degree(int semitones)
{
    static const uint8_t degrees[12] = {1, 2, 2, 3, 3, 4, 5, 5, 5, 6, 7, 7};
    return degrees[(semitones + 12) % 12];
}

static int chord_quantize_tone(int pitch, int root, int tonic, uint16_t scale)
{
    int nearest = chord_snap(pitch, tonic, scale, -1);
    if (nearest == pitch || chord_degree(nearest - root) == chord_degree(pitch - root))
        return nearest;
    int direction = nearest < pitch ? 1 : -1;
    for (int distance = 1; distance <= 6; distance++) {
        int candidate = pitch + distance * direction;
        if (in_scale(candidate - tonic, scale))
            return chord_degree(candidate - root) == chord_degree(pitch - root) ? candidate : nearest;
    }
    return nearest;
}

static unsigned chord_notes(int root, struct chord_voicing voicing, uint8_t notes[CHORD_TONES])
{
    unsigned count = 0;
    uint16_t scale = chord_scales[values[PARAM_CHORD_SCALE]];
    int tonic = values[PARAM_CHORD_KEY] + values[PARAM_GLOBAL_TRANSPOSE];
    unsigned quant = values[PARAM_CHORD_QUANT];
    unsigned intervals = 1u;
    if (voicing.buttons) {
        intervals |= voicing.additions;
        if (voicing.quality == CHORD_DIM)
            intervals |= (1u << 3) | (1u << 6);
        else {
            intervals |= 1u << 7;
            if (voicing.quality == CHORD_MAJOR)
                intervals |= 1u << 4;
            else if (voicing.quality == CHORD_MINOR)
                intervals |= 1u << 3;
            else if (!(voicing.additions & (ADD2 | ADD4)))
                intervals |= 1u << 4;
        }
    }
    for (unsigned k = 0; k <= 14; k++) {
        if (!(intervals & (1u << k)))
            continue;
        int pitch = root + (int)k;
        if (k && (quant == 2 || (quant && voicing.quality == CHORD_NEUTRAL &&
                !(voicing.additions & (ADD2 | ADD4)))))
            pitch = chord_quantize_tone(pitch, root, tonic, scale);
        pitch = clamp(pitch, 0, 127);
        unsigned position = 0;
        while (position < count && notes[position] < pitch)
            position++;
        if (position < count && notes[position] == pitch)
            continue;
        for (unsigned i = count; i > position; i--)
            notes[i] = notes[i - 1];
        notes[position] = (uint8_t)pitch;
        count++;
    }
    return count;
}
