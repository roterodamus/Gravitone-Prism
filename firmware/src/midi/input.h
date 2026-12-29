/* SPDX-License-Identifier: GPL-3.0-only */
static struct { uint8_t source, input, output, down, poly_pressure; } midi_keys[PRISM_HELD];
/* The greatest source code is TO_BLE_DEV * 16 plus its MIDI channel. */
static uint8_t midi_sustain[(TO_BLE_DEV + 1u) * 16u];
static unsigned midi_key_count;
static struct { int16_t bend; uint8_t pressure; int8_t slide; } mpe_input[sizeof midi_sustain];
static unsigned mpe_mode;

/* Preserve taps between panel scans. Only the UI runs chord gestures and speech. */
enum { CHORD_QUEUE = 64 };
struct chord_event { uint8_t port, key, velocity; };
static struct {
    struct chord_event events[CHORD_QUEUE];
    unsigned read, write, channel, reset;
} chord_midi;

static void reset_remote(void)
{
    chord_midi.read = chord_midi.write = 0;
    chord_midi.reset = 1;
}

static void sync_remote(void)
{
    unsigned channel = prism_ui.chord_active && !values[PARAM_GLOBAL_MPE] ?
        values[PARAM_GLOBAL_CHORD_CH] : 0;
    if (chord_midi.channel != channel) {
        reset_remote();
        chord_midi.channel = channel;
    }
}

static int mpe_member(int source)
{
    return mpe_mode && source >= 0 && (unsigned)source < sizeof midi_sustain && (source & 15);
}

static void sync_mpe_voices(void)
{
    if (!mpe_mode)
        return;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        struct prism_voice *v = &synth.voice[i];
        if (!mpe_member(v->source) || v->stage == PRISM_IDLE || v->stage == PRISM_RELEASE)
            continue;
        for (unsigned k = 0; k < midi_key_count; k++) {
            if (midi_keys[k].down && midi_keys[k].source == v->source && midi_keys[k].output == v->note) {
                unsigned source = (unsigned)v->source;
                v->member_bend = mpe_input[source].bend;
                v->member_pressure = midi_keys[k].poly_pressure ? midi_keys[k].poly_pressure - 1u : mpe_input[source].pressure;
                v->member_slide = (uint8_t)(64 + mpe_input[source].slide);
                break;
            }
        }
        int range = values[PARAM_GLOBAL_MPE_RANGE];
        int denominator = v->member_bend < 0 ? 8192 : 8191;
        v->member_cents = (int16_t)(v->member_bend * range * 100 / denominator);
    }
}


static void release_midi(unsigned key)
{
    unsigned output = midi_keys[key].output;
    int source = midi_keys[key].source;
    midi_keys[key] = midi_keys[--midi_key_count];
    /* Changing transpose while playing can map two input keys to the same output pitch. */
    for (unsigned k = 0; k < midi_key_count; k++)
        if (midi_keys[k].output == output && midi_keys[k].source == source)
            return;
    play_note((int)output, source, 0);
}

static void set_sustain(uint8_t source, int down)
{
    midi_sustain[source] = (uint8_t)down;
    if (!down)
        for (unsigned k = midi_key_count; k-- > 0;)
            if (midi_keys[k].source == source && !midi_keys[k].down)
                release_midi(k);
}

static void midi_note(int input, uint8_t source, unsigned velocity)
{
    unsigned k = 0;
    while (k < midi_key_count && (midi_keys[k].source != source || midi_keys[k].input != input))
        k++;
    if (!velocity) {
        if (k < midi_key_count) {
            midi_keys[k].down = 0;
            if (!midi_sustain[source])
                release_midi(k);
        }
        return;
    }
    int channel = values[PARAM_GLOBAL_MIDI_CH];
    if (!mpe_mode && channel && channel != (source & 15) + 1)
        return;
    int output = input + values[PARAM_GLOBAL_TRANSPOSE];
    if (k == PRISM_HELD || output < 0 || output > 127)
        return;
    if (k < midi_key_count && output != midi_keys[k].output) {
        release_midi(k);
        k = midi_key_count;
    }
    midi_keys[k].source = source;
    midi_keys[k].input = (uint8_t)input;
    midi_keys[k].output = (uint8_t)output;
    midi_keys[k].down = 1;
    midi_keys[k].poly_pressure = 0;
    midi_key_count += k == midi_key_count;
    play_note(output, source, velocity);
    sync_mpe_voices();
}

static void receive_cc(unsigned cc, unsigned value)
{
    cc_values[cc] = (uint8_t)value;
    if (learn_target) {
        learned_cc[cc] = learn_target;
        last_learned = learn_target;
        learn_target = 0;
        prism_ui.dirty = prism_ui.redraw = 1;
    }
    unsigned index = learned_cc[cc];
    if (!index)
        return;
    index--;
    const plat_param_t *p = &param_defs[index];
    values[index] = p->min + ((p->max - p->min) * (int)value + 63) / 127;
    patch_dirty = 1;
    if (index == PARAM_OCTAVE || (index >= PARAM_GLOBAL_TRANSPOSE && index <= PARAM_CHORD_LIGHTS) || index == PARAM_CHORD_LAYOUT)
        prism_ui.chord_dirty = 1;
    prism_ui.dirty = prism_ui.redraw = 1;
}

static void take_midi(void)
{
    if (mpe_mode != (unsigned)values[PARAM_GLOBAL_MPE]) {
        for (unsigned k = 0; k < sizeof midi_sustain; k++) {
            arp_stop_source((int)k);
            prism_stop_source(&synth, &controls, effective_voices, (int)k, 1);
        }
        midi_key_count = 0;
        memset(midi_sustain, 0, sizeof midi_sustain);
        memset(mpe_input, 0, sizeof mpe_input);
        midi_wheel = 8192;
        pressure = 0;
        patch_dirty = 1;
        mpe_mode = (unsigned)values[PARAM_GLOBAL_MPE];
    }
    sync_remote();
    uint32_t packet;
    for (unsigned i = 0; i < MIDI_PER_BLOCK && plat_midi_in(&packet, 0); i++) {
        unsigned status = (packet >> 8) & 255u;
        int note = (packet >> 16) & 127u;
        unsigned data = (packet >> 24) & 127u;
        unsigned from = plat_midi_in_from();
        uint8_t source = (uint8_t)(from * 16u + (status & 15u));
        unsigned kind = status & 0xf0u;
        int channel = values[PARAM_GLOBAL_MIDI_CH];
        if (values[PARAM_GLOBAL_THRU])
            plat_midi_send(packet, (TO_USB | TO_BLE) & ~from);
        if (chord_midi.channel == (status & 15u) + 1u) {
            if (kind == 0xb0u && (note == 120 || note == 123))
                reset_remote();
            if ((kind == 0x80u || kind == 0x90u) && note >= 53 && note < 53 + NKEYS) {
                unsigned velocity = kind == 0x90u ? data : 0;
                /* Finish ordinary notes started before PLAY or a channel switch. */
                if (!velocity)
                    midi_note(note, source, 0);
                if (chord_midi.write - chord_midi.read == CHORD_QUEUE)
                    reset_remote();
                chord_midi.events[chord_midi.write++ % CHORD_QUEUE] =
                    (struct chord_event){from, note - 53, velocity};
                continue;
            }
        }
        if (mpe_mode && status < 0xf0u) {
            unsigned member = source & 15u;
            if (member && kind == 0xe0u) {
                mpe_input[source].bend = (int16_t)(((int)data << 7) + note - 8192);
                sync_mpe_voices();
                continue;
            }
            if (member && kind == 0xd0u) {
                mpe_input[source].pressure = (uint8_t)note;
                for (unsigned k = 0; k < midi_key_count; k++)
                    if (midi_keys[k].source == source)
                        midi_keys[k].poly_pressure = 0;
                sync_mpe_voices();
                continue;
            }
            if (member && kind == 0xa0u) {
                for (unsigned k = 0; k < midi_key_count; k++)
                    if (midi_keys[k].source == source && midi_keys[k].input == note && midi_keys[k].down)
                        midi_keys[k].poly_pressure = (uint8_t)(data + 1u);
                sync_mpe_voices();
                continue;
            }
            if (member && kind == 0xb0u && note == 74) {
                mpe_input[source].slide = (int8_t)((int)data - 64);
                sync_mpe_voices();
                continue;
            }
            if (!member && (kind == 0x80u || kind == 0x90u))
                continue;
            if (!member && kind == 0xb0u && (note == 64 || note == 120 || note == 123)) {
                for (unsigned k = source + 1u; k <= source + 15u; k++) {
                    if (note == 64) {
                        set_sustain((uint8_t)k, data >= 64);
                    } else {
                        midi_sustain[k] = 0;
                        for (unsigned j = midi_key_count; j-- > 0;)
                            if (midi_keys[j].source == k)
                                midi_keys[j] = midi_keys[--midi_key_count];
                        arp_stop_source((int)k);
                        prism_stop_source(&synth, &controls, effective_voices, (int)k, note == 120);
                    }
                }
            }
        }
        if (!mpe_mode && status < 0xf0u && channel && (int)(status & 15u) + 1 != channel &&
                kind != 0x80u && kind != 0x90u &&
                !(kind == 0xb0u && (note == 120 || note == 123 || (note == 64 && data < 64))))
            continue;
        if (status == 0xf8u) {
#ifdef PLAT_HOST
            uint32_t now = music_ticks();
#else
            uint32_t now = plat_midi_in_t24();
#endif
            uint32_t delta = now - last_clock;
            if (last_clock && delta >= 50000u && delta <= 3000000u)
                clock_interval = delta;
            last_clock = now;
            clock_pulses++;
        } else if (status == 0xfau || status == 0xfbu || status == 0xfcu) {
            clock_stopped = status == 0xfcu;
            if (status == 0xfau)
                clock_pulses = 0;
            if (values[PARAM_ARP_CLOCK] && status != 0xfbu) {
                arp_release();
                arp.left = 0;
                if (status == 0xfau)
                    arp.index = arp.step = 0;
            }
        } else if ((status & 0xF0u) == 0xe0u) {
            midi_wheel = ((unsigned)data << 7) | (unsigned)note;
        } else if ((status & 0xF0u) == 0xd0u || (status & 0xF0u) == 0xa0u) {
            pressure = (status & 0xf0u) == 0xd0u ? (unsigned)note : data;
        } else if ((status & 0xF0u) == 0xb0u && note < 120) {
            if (note == 64)
                set_sustain(source, data >= 64);
            receive_cc((unsigned)note, data);
        } else if ((status & 0xF0u) == 0x90u)
            midi_note(note, source, data);
        else if (kind == 0x80u)
            midi_note(note, source, 0);
        else if (kind == 0xb0u && (note == 120 || note == 123)) {
            midi_sustain[source] = 0;
            for (unsigned k = midi_key_count; k-- > 0;)
                if (midi_keys[k].source == source)
                    midi_keys[k] = midi_keys[--midi_key_count];
            arp_stop_source(source);
            prism_stop_source(&synth, &controls, effective_voices, source, note == 120);
        }
    }
}
