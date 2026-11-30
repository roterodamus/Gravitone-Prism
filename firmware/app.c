/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "engine/params_generated.h"
#include "engine/synth.h"

enum { PANEL_SOURCE = -1, MIDI_PER_BLOCK = 32 };
static const uint32_t settings_magic = 0x30535250u;
static int32_t values[PARAM_COUNT];
#ifdef PRISM_M84_TRIAL
unsigned prism_m84_flags;
#endif
#ifdef PRISM_TRIAL
unsigned prism_trial_flags;
#endif
static uint32_t flash_jedec;
static struct prism_synth synth;
enum { HALF_VOICES = PRISM_VOICES / 2 };
_Static_assert(PRISM_VOICES <= 32u && PRISM_VOICES % 2u == 0, "voice mask and lane geometry");
static struct prism_controls controls;
static struct prism_render_params render_params;
static unsigned effective_voices, load_cap, last_complexity, headroom_blocks;
static unsigned patch_dirty, patch_serial, last_fx_cost;
static struct prism_controls note_controls;
/* 78% of 256 samples at 44.1 kHz, measured by the always-on 24 MHz timer. */
#define LOAD_FLOOR_TICKS (((APP_BLOCK * PLAT_TICKS_PER_US * 10000u / PRISM_RATE) * 78u))
static struct prism_fx_storage fx_memory PLAT_POOL;

_Static_assert(PARAM_COUNT <= APP_PARAM_MAX, "companion capacity");
_Static_assert(4u + (PARAM_COUNT + 121u) * 4u <= APP_FILE_OBJ_MAX, "settings export capacity");
static struct prism_voice worker_voices[HALF_VOICES];
static const struct prism_render_params *worker_params[HALF_VOICES];
static unsigned worker_slots[HALF_VOICES], worker_count;
enum { WORKER_DELAYS = PRISM_OSCS + 2, DELAY_RINGS = 24 };
static struct prism_delay_window worker_windows[DELAY_RINGS];
static int16_t worker_delays[DELAY_RINGS][APP_BLOCK] PLAT_POOL;
static unsigned worker_saved;
static float mix_a[2][APP_BLOCK], mix_b[2][APP_BLOCK];
static float mod_a[APP_BLOCK], mod_b[APP_BLOCK];
static uint32_t peak_ticks[PRISM_VOICES + 1];
#include "src/chord/chord.h"

static struct {
    uint32_t keys, buttons, meter_at, cpu, xruns;
    int battery, charging;
    uint8_t key_notes[NKEYS][CHORD_TONES], key_count[NKEYS], key_echo[NKEYS];
    uint8_t chord_active, chord_hold, chord_dirty, global_menu, global_at, glow;
    uint32_t root_age[NKEYS], root_order;
    uint8_t root_velocity[NKEYS], chord_root_key, chord_layout, chord_lock;
    struct chord_gesture chord_gesture;
    struct chord_voicing chord_voicing;
    uint8_t knob_seen;
    uint32_t knob_at[4];
    int8_t previous_chord[CHORD_TONES];
    uint8_t oct_fine, home_pending;
    uint32_t home_started, save_started;
    uint8_t save_pending, save_menu, save_character;
    uint8_t preset_menu, preset_bank;
    unsigned preset_cursor;
    unsigned save_target;
    char save_name[17];
    unsigned page;
    int ble_page, ble_count, ble_status, dirty, redraw;
    const char *status;
} prism_ui;

int prism_flash_supported(uint32_t jedec)
{
    /* The platform reads the chip at boot. Keep that reading for the USB report. */
    flash_jedec = jedec;
    return jedec == 0x856014u || jedec == 0xB36014u;
}

static uint16_t learned_cc[120];
static uint16_t learn_target;
static uint16_t last_learned;
static uint8_t cc_values[120];
static unsigned bend = 8192, pressure, panel_pressure;
static uint32_t clock_pulses, last_clock, clock_interval;
static unsigned clock_stopped;

static uint32_t music_ticks(void)
{
#ifdef PLAT_HOST
    return plat_ms() * 24000u;
#else
    return plat_ticks24();
#endif
}

#include "src/arp/arp.h"

static struct { uint8_t source, input, output, down; } midi_keys[PRISM_HELD];
/* The greatest source code is TO_BLE_DEV * 16 plus its MIDI channel. */
static uint8_t midi_sustain[(TO_BLE_DEV + 1u) * 16u];
static unsigned midi_key_count;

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
    if (channel && channel != (source & 15) + 1)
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
    midi_key_count += k == midi_key_count;
    play_note(output, source, velocity);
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
        if (status < 0xf0u && channel && (int)(status & 15u) + 1 != channel &&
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
            bend = ((unsigned)data << 7) | (unsigned)note;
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

static struct prism_controls read_controls(const int32_t *values)
{
    static const enum prism_wave models[] = {PRISM_SINE, PRISM_TRI, PRISM_SAW, PRISM_SQUARE, PRISM_PULSE,
        PRISM_HYBRID, PRISM_FM, PRISM_PD, PRISM_FOLD, PRISM_SYNC, PRISM_WHITE, PRISM_PINK, PRISM_PINK_FAST,
        PRISM_BROWN, PRISM_KS, PRISM_SUPERSAW, PRISM_FORMANT, PRISM_WALKER, PRISM_MORPH, PRISM_FEEDBACK};
    static const uint16_t osc_params[PRISM_OSCS][12] = {
        {PARAM_OSC1_MODEL, PARAM_OSC1_COARSE, PARAM_OSC1_FINE, PARAM_OSC1_LEVEL, PARAM_OSC1_WIDTH,
            PARAM_OSC1_P1, PARAM_OSC1_P2, PARAM_OSC1_P3, PARAM_OSC1_DRIFT,
            PARAM_OSC1_KEYFOLLOW, PARAM_OSC1_PHASE, PARAM_OSC1_RESET},
        {PARAM_OSC2_MODEL, PARAM_OSC2_COARSE, PARAM_OSC2_FINE, PARAM_OSC2_LEVEL, PARAM_OSC2_WIDTH,
            PARAM_OSC2_P1, PARAM_OSC2_P2, PARAM_OSC2_P3, PARAM_OSC2_DRIFT,
            PARAM_OSC2_KEYFOLLOW, PARAM_OSC2_PHASE, PARAM_OSC2_RESET},
        {PARAM_OSC3_MODEL, PARAM_OSC3_COARSE, PARAM_OSC3_FINE, PARAM_OSC3_LEVEL, PARAM_OSC3_WIDTH,
            PARAM_OSC3_P1, PARAM_OSC3_P2, PARAM_OSC3_P3, PARAM_OSC3_DRIFT,
            PARAM_OSC3_KEYFOLLOW, PARAM_OSC3_PHASE, PARAM_OSC3_RESET},
    };
    struct prism_controls c = {
        .half_rate = values[PARAM_GLOBAL_RATE], .economy = values[PARAM_GLOBAL_QUALITY],
        .tune = values[PARAM_TUNE] + values[PARAM_GLOBAL_TUNE], .attack = values[PARAM_ATTACK], .decay = values[PARAM_DECAY],
        .sustain = values[PARAM_SUSTAIN], .release = values[PARAM_RELEASE],
        .cutoff = values[PARAM_CUTOFF], .resonance = values[PARAM_RESONANCE],
        .drive = values[PARAM_DRIVE], .filter_mode = values[PARAM_FILTER_MODE],
        .sub_model = values[PARAM_SUB_MODEL], .sub_octave = values[PARAM_SUB_OCTAVE],
        .sub_level = values[PARAM_SUB_LEVEL], .sub_width = values[PARAM_SUB_WIDTH],
        .noise_level = values[PARAM_NOISE_LEVEL], .noise_color = values[PARAM_NOISE_COLOR],
        .ring_pair = values[PARAM_RING_PAIR], .ring_level = values[PARAM_RING_LEVEL], .ring_mix = values[PARAM_RING_MIX],
        .unison = values[PARAM_UNISON], .detune = values[PARAM_DETUNE], .spread = values[PARAM_SPREAD], .uni_phase = values[PARAM_UNI_PHASE],
        .glide_ms = values[PARAM_GLIDE_MS], .glide_mode = values[PARAM_GLIDE_MODE],
        .glide_type = values[PARAM_GLIDE_TYPE], .glide_curve = values[PARAM_GLIDE_CURVE],
        .drift = values[PARAM_DRIFT], .drift_rate = values[PARAM_DRIFT_RATE], .age = values[PARAM_AGE],
        .voice_mode = values[PARAM_VOICE_MODE], .steal = values[PARAM_STEAL], .limit = values[PARAM_POLY],
    };
    static const uint16_t evo_variant[] = {PARAM_OSC1_EVO_TABLE, PARAM_OSC2_EVO_TABLE, PARAM_OSC3_EVO_TABLE};
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        const uint16_t *params = osc_params[i];
        c.osc[i].wave = models[values[params[0]]];
        if (c.osc[i].wave == PRISM_MORPH && values[evo_variant[i]])
            c.osc[i].wave = PRISM_SPECTRAL;
        c.osc[i].coarse = values[params[1]];
        c.osc[i].fine = values[params[2]];
        c.osc[i].level = values[params[3]];
        c.osc[i].width = values[params[4]];
        c.osc[i].p1 = values[params[5]];
        c.osc[i].p2 = values[params[6]];
        c.osc[i].p3 = values[params[7]];
        c.osc[i].drift = values[params[8]];
        c.osc[i].key_loss = 100 - values[params[9]];
        c.osc[i].phase = values[params[10]];
        c.osc[i].reset = values[params[11]];
    }
    c.filter[0] = (struct prism_filter_control){
        .model = values[PARAM_F1_MODEL], .drift = values[PARAM_F1_DRIFT],
        .key = values[PARAM_F1_KEY],
        .env_amt = values[PARAM_F1_ENV],
        .fm_src = values[PARAM_F1_FM_SRC],
        .fm_amt = values[PARAM_F1_FM_AMT],
        .shape = values[PARAM_F1_SHAPE],
        .shift = values[PARAM_F1_SHIFT],
        .env_source = values[PARAM_F1_ENV_SRC],
    };
    c.filter[1] = (struct prism_filter_control){
        .model = values[PARAM_F2_MODEL], .drift = values[PARAM_F2_DRIFT],
        .key = values[PARAM_F2_KEY],
        .env_amt = values[PARAM_F2_ENV],
        .fm_src = values[PARAM_F2_FM_SRC],
        .fm_amt = values[PARAM_F2_FM_AMT],
        .shape = values[PARAM_F2_SHAPE],
        .shift = values[PARAM_F2_SHIFT],
        .env_source = values[PARAM_F2_ENV_SRC],
        .cutoff = values[PARAM_F2_CUTOFF],
        .resonance = values[PARAM_F2_RESONANCE],
        .drive = values[PARAM_F2_DRIVE],
        .mode = values[PARAM_F2_MODE],
    };
    c.filter[2] = (struct prism_filter_control){
        .model = values[PARAM_F3_MODEL], .drift = values[PARAM_F3_DRIFT],
        .key = values[PARAM_F3_KEY],
        .env_amt = values[PARAM_F3_ENV],
        .fm_src = values[PARAM_F3_FM_SRC],
        .fm_amt = values[PARAM_F3_FM_AMT],
        .shape = values[PARAM_F3_SHAPE],
        .shift = values[PARAM_F3_SHIFT],
        .cutoff = values[PARAM_F3_CUTOFF],
        .resonance = values[PARAM_F3_RESONANCE],
        .drive = values[PARAM_F3_DRIVE],
        .mode = values[PARAM_F3_MODE],
    };
    c.route = values[PARAM_FILTER_ROUTE];
    c.filter_mix = values[PARAM_FILTER_MIX];
    c.filter_link = values[PARAM_FILTER_LINK];
    c.f3_on = values[PARAM_F3_ENABLE];
    c.env5_trigger = values[PARAM_ENV5_TRIGGER];
    c.env5_key = values[PARAM_ENV5_KEY];
    c.dist_type = values[PARAM_DIST_TYPE];
    c.dist_amount = values[PARAM_DIST_INTENSITY];
    c.dist_boost = values[PARAM_DIST_BOOST];
    c.dist_mix = values[PARAM_DIST_MIX];
    c.dist_shape = values[PARAM_DIST_SHAPE];
    c.ring_src = values[PARAM_RING_MOD_SRC];
    c.ring_mod = values[PARAM_RING_MOD_AMT];
    c.filter_adsr[0] = values[PARAM_FENV_ATTACK];
    c.filter_adsr[1] = values[PARAM_FENV_DECAY];
    c.filter_adsr[2] = values[PARAM_FENV_SUSTAIN];
    c.filter_adsr[3] = values[PARAM_FENV_RELEASE];
    c.env5_adsr[0] = values[PARAM_ENV5_ATTACK];
    c.env5_adsr[1] = values[PARAM_ENV5_DECAY];
    c.env5_adsr[2] = values[PARAM_ENV5_SUSTAIN];
    c.env5_adsr[3] = values[PARAM_ENV5_RELEASE];
    static const uint16_t fm_amount[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_1_1, PARAM_FM_2_1, PARAM_FM_3_1},
        {PARAM_FM_1_2, PARAM_FM_2_2, PARAM_FM_3_2},
        {PARAM_FM_1_3, PARAM_FM_2_3, PARAM_FM_3_3},
    };
    static const uint16_t fm_type[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_TYPE_1_1, PARAM_FM_TYPE_2_1, PARAM_FM_TYPE_3_1},
        {PARAM_FM_TYPE_1_2, PARAM_FM_TYPE_2_2, PARAM_FM_TYPE_3_2},
        {PARAM_FM_TYPE_1_3, PARAM_FM_TYPE_2_3, PARAM_FM_TYPE_3_3},
    };
    static const uint16_t aux[PRISM_OSCS][3] = {
        {PARAM_FM_AUX_SRC_1, PARAM_FM_AUX_AMT_1, PARAM_FM_AUX_TYPE_1},
        {PARAM_FM_AUX_SRC_2, PARAM_FM_AUX_AMT_2, PARAM_FM_AUX_TYPE_2},
        {PARAM_FM_AUX_SRC_3, PARAM_FM_AUX_AMT_3, PARAM_FM_AUX_TYPE_3},
    };
    static const int aux_sources[] = {PRISM_OFF, PRISM_SRC_SUB, PRISM_SRC_NOISE, PRISM_SRC_RING};
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        for (unsigned j = 0; j < PRISM_OSCS; j++) {
            c.fm_amount[i][j] = values[fm_amount[i][j]];
            c.fm_type[i][j] = values[fm_type[i][j]];
        }
        c.aux_source[i] = aux_sources[values[aux[i][0]]];
        c.aux_amount[i] = values[aux[i][1]];
        c.aux_type[i] = values[aux[i][2]];
    }
    static const uint16_t envelope[3][9] = {
        {PARAM_AMP_DELAY, PARAM_AMP_HOLD, PARAM_AMP_VEL, PARAM_AMP_KEY, PARAM_AMP_SLOPE_A, PARAM_AMP_SLOPE_D, PARAM_AMP_SLOPE_R, PARAM_AMP_LOOP, PARAM_AMP_RETRIG},
        {PARAM_FENV_DELAY, PARAM_FENV_HOLD, PARAM_FENV_VEL, PARAM_FENV_KEY, PARAM_FENV_SLOPE_A, PARAM_FENV_SLOPE_D, PARAM_FENV_SLOPE_R, PARAM_FENV_LOOP, PARAM_FENV_RETRIG},
        {PARAM_ENV5_DELAY, PARAM_ENV5_HOLD, PARAM_ENV5_VEL, PARAM_ENV5_TIME_KEY, PARAM_ENV5_SLOPE_A, PARAM_ENV5_SLOPE_D, PARAM_ENV5_SLOPE_R, PARAM_ENV5_LOOP, PARAM_ENV5_RETRIG},
    };
    for (unsigned i = 0; i < 3; i++) {
        const uint16_t *e = envelope[i];
        c.envelope[i] = (struct prism_envelope_control){values[e[0]],values[e[1]],values[e[2]],values[e[3]],
            {values[e[4]],values[e[5]],values[e[6]]},values[e[7]],values[e[8]]};
    }
    return c;
}

static void prepare_patch(void)
{
#ifdef PRISM_M84_TRIAL
    prism_m84_flags = values[PARAM_GLOBAL_GLOW] >= 64 ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 0u;
#endif
#ifdef PRISM_TRIAL
    unsigned flags = values[PARAM_GLOBAL_GLOW] >= 64 ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 0u;
    if ((prism_trial_flags ^ flags) & 16u)
        synth.fx.active &= ~PRISM_FX_REVERB;
    prism_trial_flags = flags;
#endif
    if (!patch_dirty)
        return;
    patch_dirty = 0;
    patch_serial++;
    struct prism_controls c = read_controls(values);
    int changed_models = c.route != controls.route || c.dist_type != controls.dist_type || c.f3_on != controls.f3_on;
    for (unsigned i = 0; i < 3; i++)
        changed_models |= c.filter[i].model != controls.filter[i].model;
    for (unsigned i = 0; i < PRISM_OSCS; i++)
        changed_models |= c.osc[i].wave != controls.osc[i].wave;
    controls = note_controls = c;
    prism_prepare(&controls, &render_params);
    if (changed_models)
        load_cap = PRISM_VOICES;
}

#include "src/fx.h"
#include "src/modulation.h"

enum { PERF_CONTROL, PERF_PREPARE, PERF_PRIMARY, PERF_WORKER, PERF_WAIT, PERF_OUTPUT, PERF_TOTAL, PERF_COUNT };
static struct prism_profile lane_stats[2];
static uint32_t perf_ticks[PERF_COUNT], last_worker_ticks;
static unsigned perf_blocks, perf_round, perf_capture, perf_voices, perf_notes;
#ifdef PLAT_HOST
static unsigned perf_test;
#endif

static void profile_record(unsigned stage, uint32_t ticks)
{
    perf_ticks[stage] += ticks;
}

static struct prism_profile *profile_lane(unsigned lane)
{
    return perf_capture ? &lane_stats[lane] : 0;
}

/* Put expensive voices first. Cap the second lane at the number of rollback buffers. */
static unsigned split_lanes(unsigned active)
{
    unsigned order[PRISM_VOICES], costs[PRISM_VOICES], count = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (!(active & (1u << i)))
            continue;
        const struct prism_voice *v = &synth.voice[i];
        const struct prism_render_params *p = voice_params[i] ? voice_params[i] : &active_params;
        costs[i] = v->stage == PRISM_IDLE ? 1u : (unsigned)p->complexity;
        unsigned at = count++;
        while (at && costs[i] > costs[order[at - 1]]) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = i;
    }
    unsigned main_cost = 0, worker_cost = 0, mask = 0;
    worker_count = 0;
    unsigned remaining = active;
    unsigned shared = active;
    if (active_params.share_ladder)
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            if (voice_params[i])
                shared &= ~(1u << i);
    for (unsigned k = 0; k < count; k++) {
        unsigned slot = order[k], group = 1u << slot;
        if (!(remaining & group))
            continue;
        if (active_params.share_ladder && (shared & group))
            group = prism_shared_mask(synth.voice, PRISM_VOICES, &active_params, shared & remaining, slot);
        unsigned copies = (unsigned)__builtin_popcount(group);
        unsigned cost = costs[slot] * copies;
        if (worker_count + copies <= HALF_VOICES && worker_cost < main_cost) {
            worker_cost += cost;
            mask |= group;
            worker_count += copies;
        } else {
            main_cost += cost;
        }
        remaining &= ~group;
    }
    /* Iterate each lane in slot order so equivalent patches sum reproducibly. */
    unsigned next = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        if (mask & (1u << i)) {
            worker_slots[next] = i;
            worker_voices[next] = synth.voice[i];
            worker_params[next++] = voice_params[i];
        }
    return mask;
}

static void render_worker(uint32_t frames)
{
    uint32_t start = perf_capture ? plat_ticks24() : 0;
    prism_render_lane_measured(worker_voices, worker_count, &active_params, worker_params,
                               mix_b[0], mix_b[1], active_params.global_source ? mod_b : 0, frames, profile_lane(1), prism_voice_mask(worker_count));
    if (perf_capture)
        last_worker_ticks = plat_ticks24() - start;
}

static void worker_delay_checkpoint(unsigned frames, int restore)
{
    if (!restore) {
        worker_saved = 0;
        for (unsigned v = 0; v < worker_count; v++) {
            const struct prism_render_params *p = worker_params[v] ? worker_params[v] : &active_params;
            for (unsigned k = 0; k < WORKER_DELAYS; k++) {
                struct prism_delay_window window = k < PRISM_OSCS
                    ? prism_string_window(&worker_voices[v], p, k)
                    : prism_comb_window(&worker_voices[v], p, k - PRISM_OSCS);
                if (window.ring)
                    worker_windows[worker_saved++] = window;
            }
        }
    }
    /* The delay pool gives each live path one ring, so at most DELAY_RINGS are checkpointed. */
    for (unsigned i = 0; i < worker_saved; i++) {
        const struct prism_delay_window *window = &worker_windows[i];
        unsigned head = window->head;
        unsigned first = window->length - head < frames ? window->length - head : frames;
        int16_t *saved = worker_delays[i];
        if (restore) {
            memcpy(window->ring + head, saved, first * sizeof *saved);
            if (first < frames)
                memcpy(window->ring, saved + first, (frames - first) * sizeof *saved);
        } else {
            memcpy(saved, window->ring + head, first * sizeof *saved);
            if (first < frames)
                memcpy(saved + first, window->ring, (frames - first) * sizeof *saved);
        }
    }
}

#include "src/performance.h"


void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t start = plat_ticks24();
    perf_capture = (++perf_round & 31u) == 0u;
#ifdef PLAT_HOST
    perf_capture |= perf_test;
#endif
    if (perf_capture && perf_blocks >= 256u) {
        memset(perf_ticks, 0, sizeof perf_ticks);
        memset(lane_stats, 0, sizeof lane_stats);
        perf_blocks = 0;
    }
    lane_stats[0].clock = lane_stats[1].clock = plat_ticks24;
    prepare_patch();
    unsigned prepared_rate = render_params.half_rate;
    int rate_change = prepared_rate != last_rate;
    if (rate_change)
        retime_voices(render_params.half_rate);
    int single_core = !FM1B_CPU2 || !plat_cpu2_on();
    unsigned complexity = (unsigned)(render_params.complexity + render_params.global_cost);
    if (complexity < last_complexity)
        load_cap = PRISM_VOICES;
    last_complexity = complexity;
    unsigned limit = single_core ? prism_budget_limit(&render_params, 56) : render_params.limit;
    if (limit > render_params.limit)
        limit = render_params.limit;
    if (values[PARAM_GLOBAL_GUARD])
        limit = (unsigned)controls.limit;
    unsigned ceiling = 4u * (1u + (unsigned)values[PARAM_GLOBAL_CEILING]);
    limit_reason = limit < (unsigned)controls.limit ? "DSP COST" : "PATCH";
    if (limit > ceiling) {
        limit = ceiling;
        limit_reason = "GLOBAL CEILING";
    }
    if (limit > load_cap)
        limit_reason = "CPU LOAD";
    if (limit > load_cap)
        limit = load_cap;
    if (!limit)
        limit = 1;
    if (limit > effective_voices)
        effective_voices = limit;

    take_midi();
    prepare_patch();
    if (values[PARAM_ARP_ON] || arp.active) {
        uint32_t arp_start = plat_ticks24();
        arp_render(n);
        uint32_t elapsed = plat_ticks24() - arp_start;
        if (elapsed > arp_peak_ticks)
            arp_peak_ticks = elapsed;
    }
    unsigned mod_limit = prepare_modulation(n, single_core);
    if (prepared_rate != active_params.half_rate)
        retime_voices(active_params.half_rate);
    unsigned effects = fx_cost(&active_fx);
    if (effects) {
        unsigned points = single_core ? 56u : 104u;
        active_params.global_cost += (int)effects;
        if (modulation_count)
            points -= voice_modulation ? (single_core ? 11u : 19u) : (single_core ? 6u : 10u);
        unsigned fx_limit = prism_budget_limit(&active_params, points);
        for (unsigned k = 0; k < PRISM_VOICES && voice_modulation; k++) {
            if (voice_params[k]) {
                unsigned limit_with_fx = prism_budget_limit(voice_params[k], points - effects);
                if (limit_with_fx < fx_limit)
                    fx_limit = limit_with_fx;
            }
        }
        if (effects < last_fx_cost)
            load_cap = PRISM_VOICES;
        if (mod_limit > fx_limit)
            mod_limit = fx_limit;
    } else if (last_fx_cost) {
        load_cap = PRISM_VOICES;
    }
    last_fx_cost = effects;
    if (!values[PARAM_GLOBAL_GUARD] && limit > mod_limit) {
        limit = mod_limit;
        limit_reason = "DSP COST";
    }
    limit = bind_delays(limit);
    if (limit != effective_voices) {
        effective_voices = limit;
        prism_trim(&synth, limit, controls.steal);
    }
    unsigned active = 0, active_mask = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (synth.voice[i].stage != PRISM_IDLE || synth.voice[i].tail != 0.0f) {
            active++;
            active_mask |= 1u << i;
        }
    }
    if (perf_capture) {
        perf_voices = perf_notes = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            const struct prism_voice *v = &synth.voice[i];
            if (v->stage == PRISM_IDLE || v->stage == PRISM_RELEASE)
                continue;
            perf_voices++;
            unsigned first = 1;
            for (unsigned j = 0; j < i; j++) {
                const struct prism_voice *prior = &synth.voice[j];
                first &= prior->stage == PRISM_IDLE || prior->stage == PRISM_RELEASE ||
                    prior->note != v->note || prior->source != v->source;
            }
            perf_notes += first;
        }
    }
    if (active) {
        /* Update the shared table before either render lane can read it. */
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            if (controls.osc[k].wave == PRISM_SPECTRAL && (active_params.enabled & (1u << k))) {
                prism_evolve_block();
                break;
            }
        }
    }
    uint32_t control_end = perf_capture ? plat_ticks24() : 0;
    /* Keep the committed lane intact so a failed worker can be rerun from its original state. */
    int offloaded = 0;
    unsigned worker_mask = 0;
    last_worker_ticks = 0;
    uint32_t launch = control_end;
    unsigned frames = n >> active_params.half_rate;
    if (active > 1 && !single_core && FM1B_CPU2) {
        worker_mask = split_lanes(active_mask);
        if (worker_mask) {
            worker_delay_checkpoint(frames, 0);
            launch = perf_capture ? plat_ticks24() : 0;
            offloaded = plat_cpu2_run(render_worker, frames);
        }
    }
    uint32_t primary_start = perf_capture ? plat_ticks24() : 0;
    prism_render_lane_measured(synth.voice, PRISM_VOICES, &active_params, voice_params,
                               mix_a[0], mix_a[1], active_params.global_source ? mod_a : 0,
                               frames, profile_lane(0), offloaded ? active_mask & ~worker_mask : active_mask);
    uint32_t primary_end = perf_capture ? plat_ticks24() : 0;
    if (FM1B_CPU2 && offloaded && plat_cpu2_wait() == 0) {
        for (unsigned w = 0; w < worker_count; w++)
            synth.voice[worker_slots[w]] = worker_voices[w];
    } else {
        if (offloaded)
            worker_delay_checkpoint(frames, 1);
        prism_render_lane_measured(synth.voice, PRISM_VOICES, &active_params, voice_params,
                                   mix_b[0], mix_b[1], active_params.global_source ? mod_b : 0,
                                   frames, profile_lane(0), offloaded ? worker_mask : 0);
    }
    uint32_t output_start = perf_capture ? plat_ticks24() : 0;
    rate_change = active_params.half_rate != last_rate;
    if (rate_change)
        memset(history, 0, sizeof history);
    if (active_params.half_rate) {
        upsample_sum(mix_a[0], mix_b[0], n, history[0]);
        upsample_sum(mix_a[1], mix_b[1], n, history[1]);
        if (active_params.global_source)
            upsample_sum(mod_a, mod_b, n, history[2]);
        else
            memset(history[2], 0, sizeof history[2]);
    }
    if (FM1B_CPU2 && !plat_cpu2_on())
        prism_output_worker_set(0, 0);
    prism_output_chain(&synth, &active_params, &active_fx, lr, mix_a[0], mix_a[1], mix_b[0], mix_b[1],
                    active_params.global_source ? mod_a : 0, active_params.global_source ? mod_b : 0,
                    n, master_q12, values[PARAM_LEVEL], values[PARAM_PAN]);
    if (rate_change) {
        unsigned fade = n < 64 ? n : 64;
        for (unsigned i = 0; i < fade; i++)
            for (unsigned ch = 0; ch < 2; ch++) {
                unsigned at = 2*i + ch;
                lr[at] = last_output[ch] + (int32_t)(((float)lr[at] - last_output[ch]) * (float)i / fade);
            }
    }
    last_output[0] = lr[2*n-2];
    last_output[1] = lr[2*n-1];
    last_rate = active_params.half_rate;
    uint32_t ticks = plat_ticks24() - start;
    unsigned *peak = synth.age != previous_age ? &attack_peak : &steady_peak;
    previous_age = synth.age;
    if (ticks > *peak)
        *peak = ticks;
    if (perf_capture) {
        profile_record(PERF_CONTROL, control_end - start);
        profile_record(PERF_PREPARE, (offloaded ? launch : primary_start) - control_end);
        profile_record(PERF_PRIMARY, primary_end - primary_start + (offloaded ? 0 : output_start - primary_end));
        profile_record(PERF_WORKER, last_worker_ticks);
        profile_record(PERF_WAIT, offloaded ? output_start - primary_end : 0);
        profile_record(PERF_OUTPUT, start + ticks - output_start);
        profile_record(PERF_TOTAL, ticks);
        perf_blocks++;
    }
    if (ticks > peak_ticks[active])
        peak_ticks[active] = ticks;
    unsigned threshold = values[PARAM_GLOBAL_GUARD] ? LOAD_FLOOR_TICKS / 78u * 90u : LOAD_FLOOR_TICKS;
    unsigned xruns = plat_xruns();
    if ((ticks > threshold || xruns != previous_xruns) && active > 1) {
        if (load_cap >= active)
            load_cap = active - 1u;
        headroom_blocks = 0;
    } else if (load_cap < PRISM_VOICES && (!active || load_cap <= active) && ticks < threshold * 2u / 3u) {
        /* Existing notes keep their slots. The next note-on can use the recovered headroom. */
        if (++headroom_blocks >= 128u) {
            load_cap++;
            headroom_blocks = 0;
        }
    } else {
        headroom_blocks = 0;
    }
    previous_xruns = xruns;
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    arp_release();
    memset(&arp, 0, sizeof arp);
    midi_key_count = 0;
    memset(midi_sustain, 0, sizeof midi_sustain);
    for (unsigned key = 0; key < NKEYS; key++)
        if (prism_ui.key_echo[key])
            for (unsigned k = 0; k < prism_ui.key_count[key]; k++)
                send_note(prism_ui.key_notes[key][k], 0);
    memset(prism_ui.key_count, 0, sizeof prism_ui.key_count);
    memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
    memset(&synth, 0, sizeof synth);
    for (unsigned k = 0; k < 2; k++)
        synth.global_filter[k].delay = global_combs[k];
    memset(history, 0, sizeof history);
    last_output[0] = last_output[1] = 0;
    attack_peak = steady_peak = last_rate = delays_in_use = 0;
    previous_age = synth.age;
    previous_xruns = plat_xruns();
    limit_reason = "PATCH";
    synth.fx.memory = &fx_memory;
    plat_unlock(lock);
}

int app_param(uint32_t i, plat_param_t *param)
{
    if (i >= PARAM_COUNT)
        return -1;
    *param = param_defs[i];
    return 0;
}

const char *app_param_group(uint32_t group)
{
    return group < sizeof param_groups / sizeof *param_groups ? param_groups[group] : 0;
}

int32_t app_param_get(uint32_t i)
{
    return i < PARAM_COUNT ? values[i] : 0;
}

int32_t app_param_set(uint32_t i, int32_t value)
{
    if (i >= PARAM_COUNT)
        return 0;
    const plat_param_t *def = &param_defs[i];
    value = clamp(value, def->min, def->max);
    if (value && is_destination(i) && target_index(value) < 0)
        value = 0;
    if (values[i] != value) {
        uint32_t lock = plat_lock();
        values[i] = value;
        patch_dirty = 1;
        if (i == PARAM_OCTAVE || (i >= PARAM_GLOBAL_TRANSPOSE && i <= PARAM_CHORD_LIGHTS) || i == PARAM_CHORD_LAYOUT)
            prism_ui.chord_dirty = 1;
        if (i == PARAM_POLY)
            prism_set_voice_limit(&synth, (unsigned)value);
        plat_unlock(lock);
        prism_ui.dirty = prism_ui.redraw = 1;
    }
    return value;
}

#include "src/patch/store.h"

struct saved_settings {
    uint32_t magic;
    struct { uint16_t id; int16_t value; } params[PARAM_COUNT + 121u];
};

static void restore_settings(void)
{
    struct saved_settings saved;
    int bytes = plat_store_load(OBJ_SETTINGS, &saved, sizeof saved);
    if (bytes < 4 || bytes > (int)sizeof saved || bytes % 4 || saved.magic != settings_magic)
        return;
    for (int entry = 0; entry < (bytes - 4) / 4; entry++) {
        unsigned id = saved.params[entry].id;
        if (id == 0x8100u) {
            int slot = saved.params[entry].value;
            if (slot >= 0 && slot < NBANKS * PATCH_SLOTS)
                selected_slot = slot;
            continue;
        }
        if (id >= 0x8000u && id < 0x8000u + 120u) {
            for (unsigned i = 0; i < PARAM_COUNT; i++)
                if (param_defs[i].id == (uint16_t)saved.params[entry].value)
                    learned_cc[id - 0x8000u] = (uint16_t)(i + 1u);
            continue;
        }
        for (unsigned i = 0; i < PARAM_COUNT; i++) {
            if (param_defs[i].id == id) {
                app_param_set(i, saved.params[entry].value);
                break;
            }
        }
    }
    prism_ui.dirty = 0;
}

static int save_settings(void)
{
    if (patch_save_selected()) {
        prism_ui.status = "BANK SAVE FAILED";
        prism_ui.redraw = 1;
        app_say(prism_ui.status, "");
        return -1;
    }
    struct saved_settings saved = {.magic = settings_magic};
    uint32_t lock = plat_lock();
    for (unsigned i = 0; i < PARAM_COUNT; i++) {
        saved.params[i].id = param_defs[i].id;
        saved.params[i].value = (int16_t)values[i];
    }
    unsigned entries = PARAM_COUNT;
    for (unsigned i = 0; i < 120; i++) {
        if (learned_cc[i]) {
            saved.params[entries].id = (uint16_t)(0x8000u + i);
            saved.params[entries++].value = (int16_t)param_defs[learned_cc[i] - 1u].id;
        }
    }
    if (selected_slot >= 0) {
        saved.params[entries].id = 0x8100u;
        saved.params[entries++].value = (int16_t)selected_slot;
    }
    plat_unlock(lock);
    int status = plat_store_save(OBJ_SETTINGS, &saved, 4u + 4u * entries);
    if (status == 0) {
        prism_ui.dirty = 0;
        prism_ui.status = "SAVED";
    } else {
        prism_ui.status = selected_slot >= 0 ? "SETTINGS SAVE FAILED" : "SAVE FAILED";
    }
    prism_ui.redraw = 1;
    app_say(prism_ui.status, "");
    return status ? -2 : 0;
}

int app_file_busy(void)
{
    return app_notes_held();
}

static int output_worker_dispatch(void (*job)(uint32_t), uint32_t frames)
{
    return FM1B_CPU2 && plat_cpu2_on() && plat_cpu2_run(job, frames);
}

void app_init(void)
{
    memset(&prism_ui, 0, sizeof prism_ui);
    memset(&synth, 0, sizeof synth);
    for (unsigned k = 0; k < 2; k++)
        synth.global_filter[k].delay = global_combs[k];
    memset(history, 0, sizeof history);
    last_output[0] = last_output[1] = 0;
    attack_peak = steady_peak = last_rate = delays_in_use = 0;
    previous_age = synth.age;
    previous_xruns = plat_xruns();
    limit_reason = "PATCH";
    synth.fx.memory = &fx_memory;
    memset(peak_ticks, 0, sizeof peak_ticks);
    memset(perf_ticks, 0, sizeof perf_ticks);
    memset(lane_stats, 0, sizeof lane_stats);
    perf_blocks = perf_round = perf_capture = 0;
    load_cap = PRISM_VOICES;
    last_complexity = last_fx_cost = headroom_blocks = 0;
    prism_init_models();
    if (FM1B_CPU2 && plat_cpu2_set(1) == 0)
        prism_output_worker_set(output_worker_dispatch, plat_cpu2_wait);
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        values[i] = param_defs[i].def;
    memset(learned_cc, 0, sizeof learned_cc);
    memset(cc_values, 0, sizeof cc_values);
    learn_target = last_learned = 0;
    bend = 8192;
    panel_pressure = 0;
    memset(&arp, 0, sizeof arp);
    arp_peak_ticks = clock_stopped = midi_key_count = 0;
    memset(midi_sustain, 0, sizeof midi_sustain);
    prism_ui.chord_root_key = NKEYS;
    memset(prism_ui.previous_chord, -1, sizeof prism_ui.previous_chord);
    pressure = clock_pulses = last_clock = clock_interval = 0;
    reset_modulation();
#ifndef PLAT_HOST
    touch_on(1);
#endif
    selected_slot = -1;
    upload.active = 0;
    patch_title(0);
    values[PARAM_POLY] = 8; /* New INIT. Sparse PRP1 files retain the historical default of four. */
    restore_settings();
    /* The load guard is a session choice, including after an upgrade. */
    values[PARAM_GLOBAL_GUARD] = param_defs[PARAM_GLOBAL_GUARD].def;
    if (selected_slot >= 0) {
        unsigned slot = (unsigned)selected_slot % PATCH_SLOTS;
        const uint8_t *bank = bank_data((unsigned)selected_slot / PATCH_SLOTS);
        unsigned n = bank ? slot_length(bank, slot) : 0;
        const uint8_t *patch = n ? slot_data(bank, slot) : 0;
        patch_title(patch && patch_valid(patch, n) ? patch : 0);
    }
    patch_dirty = 1;
    prepare_patch();
    effective_voices = render_params.limit;
}

static void perf_report(void (*line)(const char *));
#ifdef PRISM_BENCH
static void bench_frame(void);
#endif
#include "src/ui/panel.h"
#include "src/ui/splash.h"
#ifdef PRISM_BENCH
#include "src/bench/report.h"
#endif

/* Each transport line stays under the 43-character text payload. */
static void profile_pair(void (*line)(const char *text), char *out, char *text,
                         const struct prism_tick_count *measurement)
{
    out = append_number(append_text(out, " "), (int)measurement->ticks, 1);
    append_number(append_text(out, " "), (int)measurement->count, 1);
    line(text);
}

static void perf_report(void (*line)(const char *))
{
    char text[88];
    char *out;
#ifdef PLAT_HOST
    out = append_number(append_text(text, "M8 PERF BLOCKS "), (int)perf_blocks, 1);
    for (unsigned i = 0; i < PERF_COUNT; i++)
        out = append_number(append_text(out, " "), (int)(perf_ticks[i] / (perf_blocks ? perf_blocks : 1u)), 1);
    line(text);
#endif
    const char *labels[] = {"CONTROL", "SETUP", "PRIMARY", "WORKER", "JOIN", "OUTPUT", "TOTAL"};
    for (unsigned i = 0; i < PERF_COUNT; i++) {
        out = append_text(append_text(text, "M81 "), labels[i]);
        append_number(append_text(out, " "), (int)(perf_ticks[i] / (perf_blocks ? perf_blocks : 1u)), 1);
        line(text);
    }
    append_number(append_text(text, "M81 BLOCKS "), (int)perf_blocks, 1);
    line(text);
    append_number(append_text(text, "M81 ATTACK PEAK "), (int)attack_peak, 1);
    line(text);
    append_number(append_text(text, "M81 STEADY PEAK "), (int)steady_peak, 1);
    line(text);
    for (unsigned lane = 0; lane < 2; lane++) {
#ifndef PLAT_HOST
        const char *stages[] = {" OSC ", " FILTER ", " AMP "};
        for (unsigned k = 0; k < PRISM_STAGE_COUNT; k++) {
            out = append_number(append_text(text, "M81 LANE "), (int)lane, 1);
            append_number(append_text(out, stages[k]), (int)lane_stats[lane].ticks[k], 1);
            line(text);
        }
        out = append_number(append_text(text, "M81 LANE "), (int)lane, 1);
        append_number(append_text(out, " FRAMES "), (int)lane_stats[lane].samples, 1);
#else
        out = append_number(append_text(text, "M8 PERF LANE "), (int)lane, 1);
        out = append_number(append_text(out, " "), (int)lane_stats[lane].samples, 1);
        for (unsigned k = 0; k < PRISM_STAGE_COUNT; k++)
            out = append_number(append_text(out, " "), (int)lane_stats[lane].ticks[k], 1);
#endif
        line(text);
        out = append_number(append_text(text, "M8 PERF FAST "), (int)lane, 1);
        out = append_number(append_text(out, " "), (int)lane_stats[lane].fast_samples, 1);
        append_number(append_text(out, " "), (int)lane_stats[lane].fast_ticks, 1);
        line(text);
        out = append_number(append_text(text, "M85 U "), (int)lane, 1);
        profile_pair(line, out, text, &lane_stats[lane].uncoupled);
        for (unsigned type = 0; type < 2; type++) {
            for (unsigned k = 0; k < PRISM_OSCS; k++) {
                for (unsigned src = 0; src < PRISM_SOURCES - 1u; src++) {
                    const struct prism_tick_count *cell = &lane_stats[lane].coupled[type][k][src];
                    if (!cell->count)
                        continue;
                    out = append_number(append_text(text, type ? "M85 X " : "M85 C "), (int)lane, 1);
                    out = append_number(append_text(out, " "), (int)k + 1, 1);
                    out = append_number(append_text(out, " "), (int)src + 1, 1);
                    profile_pair(line, out, text, cell);
                }
            }
        }
        for (unsigned k = 0; k < 2; k++) {
            out = append_number(append_text(text, "M85 F "), (int)lane, 1);
            out = append_number(append_text(out, " "), (int)k + 1, 1);
            profile_pair(line, out, text, &lane_stats[lane].filter_fm[k]);
        }
    }
}

void app_log(void (*line)(const char *text))
{
#ifdef PRISM_BENCH
    bench_report(line);
#endif
    static const char digits[] = "0123456789ABCDEF";
    char text[] = "GRAVITONE FLASH 000000";
    for (unsigned i = 0; i < 6; i++)
        text[sizeof text - 7u + i] = digits[(flash_jedec >> (20 - 4 * i)) & 15u];
    line(text);
    for (unsigned i = 0; i <= PRISM_VOICES; i += 3) {
        char profile[40];
        char *out = append_number(append_text(profile, "M5 T24 "), (int)i, 1);
        for (unsigned j = i; j < i + 3 && j <= PRISM_VOICES; j++)
            out = append_number(append_text(out, " "), (int)peak_ticks[j], 1);
        line(profile);
    }
    char core[40];
    char *out = append_number(append_text(core, "M5 CORE2 "), FM1B_CPU2 ? plat_cpu2_on() : 0, 1);
    out = append_number(append_text(out, " FAIL "), FM1B_CPU2 ? plat_cpu2_gave_up() : 0, 1);
    append_number(append_text(out, " XRUN "), (int)plat_xruns(), 1);
    line(core);
    char workload[64];
    out = append_number(append_text(workload, "M5 ROUTE "), render_params.route, 1);
    out = append_number(append_text(out, " F3 "), render_params.filter[2].model >= 0, 1);
    out = append_number(append_text(out, " DIST "), render_params.dist_type, 1);
    out = append_number(append_text(out, " COUPLED "), (int)render_params.coupled, 1);
    append_number(append_text(out, " STACK "), FM1B_CPU2 ? (int)plat_cpu2_stack() : 0, 1);
    line(workload);
    char fx_line[40];
    out = append_number(append_text(fx_line, "M5 FX MASK "), (int)active_fx.mask, 1);
    append_number(append_text(out, " COST "), (int)last_fx_cost, 1);
    line(fx_line);
    char capacity[40];
    out = append_number(append_text(capacity, "M5 LIMIT "), (int)effective_voices, 1);
    append_number(append_text(out, " LOAD CAP "), (int)load_cap, 1);
    line(capacity);
    char clock[32];
    append_number(append_text(clock, "M5 CLK KHZ "), (int)plat_cpu_khz(), 1);
    line(clock);
    char arp_line[64];
    out = append_number(append_text(arp_line, "M7 ARP PEAK T24 "), (int)arp_peak_ticks, 1);
    append_number(append_text(out, " KEYS "), arp.count, 1);
    line(arp_line);
    out = append_number(append_text(capacity, "M85 NOTES "), (int)perf_notes, 1);
    append_number(append_text(out, " COPIES "), (int)perf_voices, 1);
    line(capacity);
    out = append_number(append_text(capacity, "M87 KERNEL "), (int)(lane_stats[0].kernel_blocks + lane_stats[1].kernel_blocks), 1);
    append_number(append_text(out, " GENERAL "), (int)(lane_stats[0].general_blocks + lane_stats[1].general_blocks), 1);
    line(capacity);
    if (selected_slot >= 0) {
        out = append_text(capacity, "M87 SLOT ");
        *out++ = (char)('A' + (unsigned)selected_slot / PATCH_SLOTS);
        append_number(out, (int)((unsigned)selected_slot % PATCH_SLOTS + 1u), 3);
        line(capacity);
    }
    perf_report(line);
}
