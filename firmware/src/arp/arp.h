/* SPDX-License-Identifier: GPL-3.0-only */
enum { ARP_SOURCE = -128, ARP_KEYS = 48, ARP_OUTPUT_NOTES = 32 };
static struct {
    struct { int source; uint8_t pitch, velocity, down; } keys[ARP_KEYS];
    uint8_t count, step, active, echoed, sounding, notes[ARP_OUTPUT_NOTES];
    int32_t left, gate;
    uint32_t seed, index;
    int anchor, shift;
    unsigned down;
} arp;
static uint32_t arp_peak_ticks;

static void send_note(unsigned note, unsigned velocity)
{
    uint32_t cmd = velocity ? 0x9009u : 0x8008u;
    plat_midi_send(cmd | (note << 16) | (velocity << 24), TO_USB | TO_BLE);
}

static void arp_release(void)
{
    for (unsigned k = 0; k < arp.sounding; k++) {
        prism_play(&synth, &note_controls, effective_voices, ARP_SOURCE, arp.notes[k], 0);
        if (arp.echoed)
            send_note(arp.notes[k], 0);
    }
    arp.sounding = 0;
}

static void arp_mode(void)
{
    if (arp.active == values[PARAM_ARP_ON])
        return;
    arp_release();
    if (arp.active)
        for (unsigned k = 0; k < arp.count; k++)
            if (arp.keys[k].down)
                prism_play(&synth, &note_controls, effective_voices, arp.keys[k].source,
                    arp.keys[k].pitch, arp.keys[k].velocity);
    memset(&arp, 0, sizeof arp);
    arp.seed = 0x786df13bu;
    arp.active = (uint8_t)values[PARAM_ARP_ON];
    if (arp.active) {
        /* Keep the physical or MIDI keys already held when ARP is switched on. */
        unsigned count = synth.held_count < ARP_KEYS ? synth.held_count : ARP_KEYS;
        arp.count = arp.down = count;
        for (unsigned k = 0; k < count; k++) {
            arp.keys[k].source = synth.held[k].source;
            arp.keys[k].pitch = synth.held[k].note;
            arp.keys[k].velocity = synth.held[k].velocity;
            arp.keys[k].down = 1;
        }
        arp.anchor = count ? arp.keys[0].pitch : 0;
        while (synth.held_count)
            prism_stop_source(&synth, &note_controls, effective_voices, synth.held[0].source, 0);
    }
}

static void arp_remove(unsigned k)
{
    arp.count--;
    for (; k < arp.count; k++)
        arp.keys[k] = arp.keys[k + 1];
}

static void play_note(int note, int source, unsigned velocity)
{
    arp_mode();
    if (!arp.active) {
        prism_play(&synth, &note_controls, effective_voices, source, note, velocity);
        return;
    }
    unsigned k = 0;
    if (velocity && !arp.down && arp.count) {
        if (values[PARAM_ARP_TRANSPOSE]) {
            arp.shift = note - arp.anchor;
            return;
        }
        if (!values[PARAM_ARP_HOLD])
            arp.count = 0;
    }
    while (k < arp.count && (arp.keys[k].source != source || arp.keys[k].pitch != note))
        k++;
    if (velocity) {
        if (k == ARP_KEYS)
            return;
        if (!arp.count) {
            arp.anchor = note;
            arp.shift = 0;
            arp.index = arp.step = 0;
            arp.left = 0;
        }
        if (k == arp.count) {
            arp.keys[k].down = 0;
            arp.count++;
        }
        arp.down += !arp.keys[k].down;
        arp.keys[k].source = source;
        arp.keys[k].pitch = note;
        arp.keys[k].velocity = velocity;
        arp.keys[k].down = 1;
    } else if (k < arp.count && arp.keys[k].down) {
        arp.down--;
        arp.keys[k].down = 0;
        if (!values[PARAM_ARP_LATCH] && !values[PARAM_ARP_HOLD])
            arp_remove(k);
    }
}

static void arp_stop_source(int source)
{
    for (unsigned k = 0; k < arp.count;) {
        if (arp.keys[k].source != source) {
            k++;
            continue;
        }
        arp.down -= arp.keys[k].down;
        arp_remove(k);
    }
}

static void arp_emit(unsigned note, unsigned velocity)
{
    if (note > 127 || arp.sounding >= effective_voices)
        return;
    for (unsigned k = 0; k < arp.sounding; k++)
        if (arp.notes[k] == note)
            return;
    arp.notes[arp.sounding++] = note;
    prism_play(&synth, &note_controls, effective_voices, ARP_SOURCE, (int)note, velocity);
    if (arp.echoed)
        send_note(note, velocity);
}

static void arp_step(int accent, int slide)
{
    unsigned order[ARP_KEYS], count = 0;
    unsigned type = values[PARAM_ARP_TYPE];
    for (unsigned k = 0; k < arp.count; k++) {
        unsigned pos = count++;
        if (type != 5) {
            while (pos && arp.keys[order[pos - 1]].pitch > arp.keys[k].pitch) {
                order[pos] = order[pos - 1];
                pos--;
            }
        }
        order[pos] = k;
    }
    unsigned length = count * (unsigned)values[PARAM_ARP_OCT];
    unsigned cycle = type == 2 || type == 3 ? 2 * length - (length > 1 ? 2 : 1) : length;
    unsigned pick = arp.index % cycle;
    arp.index++;
    if (type == 4) {
        arp.seed ^= arp.seed << 13;
        arp.seed ^= arp.seed >> 17;
        arp.seed ^= arp.seed << 5;
        pick = arp.seed % length;
    } else if (pick >= length) {
        pick = cycle - pick;
    }
    if (type == 1 || type == 3)
        pick = length - 1 - pick;
    unsigned previous = arp.notes[0], echoed = arp.echoed;
    if (!slide)
        arp.echoed = (uint8_t)values[PARAM_ARP_MIDI_OUT];
    int shift = values[PARAM_ARP_TRANSPOSE] ? arp.shift : 0;
    unsigned first = type == 6 ? 0 : pick % count;
    unsigned last = type == 6 ? count : first + 1;
    int octave = (int)(type == 6 ? pick % (unsigned)values[PARAM_ARP_OCT] : pick / count);
    for (unsigned k = first; k < last && arp.sounding < ARP_OUTPUT_NOTES; k++) {
        unsigned key = order[k];
        int pitch = arp.keys[key].pitch + 12 * octave + shift;
        unsigned velocity = (unsigned)clamp(arp.keys[key].velocity + (accent ? 24 : 0), 1, 127);
        if (slide) {
            if ((unsigned)pitch > 127u || (unsigned)pitch == previous)
                return;
            /* Replace the output slot even at a one-voice limit. Keep the old
               key held until note-on so both the synth and MIDI see legato. */
            arp.sounding = 0;
            arp.echoed = (uint8_t)values[PARAM_ARP_MIDI_OUT];
        }
        arp_emit((unsigned)pitch, velocity);
        if (slide) {
            prism_play(&synth, &note_controls, effective_voices, ARP_SOURCE, (int)previous, 0);
            if (echoed)
                send_note(previous, 0);
        }
    }
}

/* Presets are original 16-step rhythms on the same step grid as Custom. */
static const char arp_patterns[][17] = {
    "0201020102010201", /* Offbeat */
    "2011201120112011", /* Gallop */
    "2001001020010010", /* Tresillo */
    "1000200010102001", /* Backbeat */
    "2001001000101000", /* Clave */
    "2110001120110001", /* Stutter */
    "2001200020100101", /* Push Pull */
    "2330101023011000", /* Long Short */
};

static unsigned arp_length(void)
{
    return values[PARAM_ARP_PATTERN] ? 16u : (unsigned)values[PARAM_ARP_LENGTH];
}

static int arp_action(unsigned step)
{
    unsigned pattern = values[PARAM_ARP_PATTERN];
    return pattern ? arp_patterns[pattern - 1][step] - '0' : values[PARAM_ARP_STEP1 + step];
}

static void arp_render(unsigned frames)
{
    arp_mode();
    if (!arp.active)
        return;
    if (!values[PARAM_ARP_LATCH] && !values[PARAM_ARP_HOLD])
        for (unsigned k = arp.count; k-- > 0;)
            if (!arp.keys[k].down)
                arp_remove(k);
    if (!arp.count || (values[PARAM_ARP_CLOCK] &&
            (clock_stopped || !clock_interval || music_ticks() - last_clock > 24000000u))) {
        arp_release();
        arp.left = 0;
        return;
    }
    arp.left -= (int)frames;
    arp.gate -= (int)frames;
    if (arp.left > 0) {
        if (arp.gate <= 0)
            arp_release();
        return;
    }
    static const int subdivisions[] = {1, 2, 3, 4, 6, 8, 12};
    int beat = values[PARAM_ARP_CLOCK] ? (int)((clock_interval / 100u) * PRISM_RATE / 10000u)
        : 60 * (int)PRISM_RATE / values[PARAM_MOD_TEMPO];
    unsigned steps = arp_length();
    unsigned step = arp.step % steps;
    int duration = beat / subdivisions[values[PARAM_ARP_DIV]];
    int swing = duration * values[PARAM_ARP_SWING] / 200;
    duration += step & 1u ? -swing : swing;
    if (duration < (int)frames)
        duration = (int)frames;
    arp.left += duration;
    int action = arp_action(step);
    if (action != 3)
        arp_release();
    if (action == 1 || action == 2)
        arp_step(action == 2, 0);
    else if (action == 3 && !values[PARAM_ARP_PATTERN] && note_controls.voice_mode == 4 &&
             values[PARAM_ARP_TYPE] != 6 && arp.sounding == 1)
        arp_step(0, 1);
    arp.step = (step + 1u) % steps;
    arp.gate = arp_action(arp.step) == 3 ? arp.left : arp.left * values[PARAM_ARP_GATE] / 100;
}
