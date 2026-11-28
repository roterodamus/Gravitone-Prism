/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "engine/params_generated.h"
#include "engine/synth.h"

enum { PANEL_SOURCE = -1, MIDI_PER_BLOCK = 32 };
static const uint32_t settings_magic = 0x30535250u;
static int32_t values[PARAM_COUNT];
static uint32_t flash_jedec;
static struct prism_synth synth;
enum { HALF_VOICES = PRISM_VOICES / 2 };
static struct prism_controls controls;
static struct prism_render_params render_params;
static unsigned effective_voices, load_cap, last_complexity;
static unsigned patch_dirty;
/* 78% of 256 samples at 44.1 kHz, measured by the always-on 24 MHz timer. */
#define LOAD_FLOOR_TICKS (((APP_BLOCK * PLAT_TICKS_PER_US * 10000u / PRISM_RATE) * 78u))
static int16_t comb_memory[2 * PRISM_VOICES + 2][PRISM_COMB] PLAT_POOL;
static int16_t string_memory[PRISM_VOICES][PRISM_OSCS][PRISM_STRING] PLAT_POOL;
_Static_assert(PARAM_COUNT <= APP_PARAM_MAX, "companion capacity");
_Static_assert(4u + PARAM_COUNT * 4u <= APP_FILE_OBJ_MAX, "settings export capacity");
static struct prism_voice worker_voices[HALF_VOICES];
enum { WORKER_DELAYS = PRISM_OSCS + 2 };
static struct prism_delay_window worker_windows[HALF_VOICES][WORKER_DELAYS];
static int16_t worker_delays[HALF_VOICES][WORKER_DELAYS][APP_BLOCK] PLAT_POOL;
static float mix_a[2][APP_BLOCK], mix_b[2][APP_BLOCK];
static float mod_a[APP_BLOCK], mod_b[APP_BLOCK];
static uint32_t peak_ticks[PRISM_VOICES + 1];
static struct {
    uint32_t keys, buttons, meter_at, cpu, xruns;
    int battery, charging;
    uint8_t key_notes[NKEYS];
    uint8_t oct_fine;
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

static void play_note(int note, int source, unsigned velocity)
{
    prism_play(&synth, &controls, effective_voices, source, note, velocity);
}

static void take_midi(void)
{
    uint32_t packet;
    for (unsigned i = 0; i < MIDI_PER_BLOCK && plat_midi_in(&packet, 0); i++) {
        unsigned status = (packet >> 8) & 255u;
        int note = (packet >> 16) & 127u;
        unsigned data = (packet >> 24) & 127u;
        int source = (int)plat_midi_in_from() * 16 + (int)(status & 15u);
        if ((status & 0xF0u) == 0x90u)
            play_note(note, source, data);
        else if ((status & 0xF0u) == 0x80u)
            play_note(note, source, 0);
        else if ((status & 0xF0u) == 0xB0u && (note == 120 || note == 123))
            prism_stop_source(&synth, &controls, effective_voices, source, note == 120);
    }
}

static void prepare_patch(void)
{
    if (!patch_dirty)
        return;
    patch_dirty = 0;
    static const enum prism_wave models[] = {PRISM_SINE, PRISM_TRI, PRISM_SAW, PRISM_SQUARE, PRISM_PULSE,
        PRISM_HYBRID, PRISM_FM, PRISM_PD, PRISM_FOLD, PRISM_SYNC, PRISM_WHITE, PRISM_PINK, PRISM_PINK_FAST,
        PRISM_BROWN, PRISM_KS, PRISM_SUPERSAW, PRISM_FORMANT, PRISM_WALKER, PRISM_MORPH, PRISM_FEEDBACK};
    static const uint8_t osc_params[PRISM_OSCS][12] = {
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
        .tune = values[PARAM_TUNE], .attack = values[PARAM_ATTACK], .decay = values[PARAM_DECAY],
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
    for (unsigned i = 0; i < PRISM_OSCS; i++) {
        const uint8_t *params = osc_params[i];
        c.osc[i].wave = models[values[params[0]]];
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
        .model = values[PARAM_F1_MODEL],
        .key = values[PARAM_F1_KEY],
        .env_amt = values[PARAM_F1_ENV],
        .fm_src = values[PARAM_F1_FM_SRC],
        .fm_amt = values[PARAM_F1_FM_AMT],
        .shape = values[PARAM_F1_SHAPE],
        .shift = values[PARAM_F1_SHIFT],
        .env_source = values[PARAM_F1_ENV_SRC],
    };
    c.filter[1] = (struct prism_filter_control){
        .model = values[PARAM_F2_MODEL],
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
        .model = values[PARAM_F3_MODEL],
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
    static const uint8_t fm_amount[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_1_1, PARAM_FM_2_1, PARAM_FM_3_1},
        {PARAM_FM_1_2, PARAM_FM_2_2, PARAM_FM_3_2},
        {PARAM_FM_1_3, PARAM_FM_2_3, PARAM_FM_3_3},
    };
    static const uint8_t fm_type[PRISM_OSCS][PRISM_OSCS] = {
        {PARAM_FM_TYPE_1_1, PARAM_FM_TYPE_2_1, PARAM_FM_TYPE_3_1},
        {PARAM_FM_TYPE_1_2, PARAM_FM_TYPE_2_2, PARAM_FM_TYPE_3_2},
        {PARAM_FM_TYPE_1_3, PARAM_FM_TYPE_2_3, PARAM_FM_TYPE_3_3},
    };
    static const uint8_t aux[PRISM_OSCS][3] = {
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
    int changed_models = c.route != controls.route || c.dist_type != controls.dist_type || c.f3_on != controls.f3_on;
    for (unsigned i = 0; i < 3; i++)
        changed_models |= c.filter[i].model != controls.filter[i].model;
    for (unsigned i = 0; i < PRISM_OSCS; i++)
        changed_models |= c.osc[i].wave != controls.osc[i].wave;
    controls = c;
    prism_prepare(&controls, &render_params);
    if (changed_models)
        load_cap = PRISM_VOICES;
}

static void render_worker(uint32_t frames)
{
    prism_render_lane(worker_voices, HALF_VOICES, &render_params, mix_b[0], mix_b[1],
                      render_params.global_source ? mod_b : 0, frames);
}

static void worker_delay_checkpoint(unsigned frames, int restore)
{
    for (unsigned v = 0; v < HALF_VOICES; v++) {
        for (unsigned k = 0; k < WORKER_DELAYS; k++) {
            struct prism_delay_window *window = &worker_windows[v][k];
            if (!restore)
                *window = k < PRISM_OSCS ? prism_string_window(&worker_voices[v], &render_params, k)
                    : prism_comb_window(&worker_voices[v], &render_params, k - PRISM_OSCS);
            if (!window->ring)
                continue;
            /* Each model can write at most one value per sample to its own ring. */
            unsigned head = window->head;
            unsigned first = window->length - head < frames ? window->length - head : frames;
            int16_t *saved = worker_delays[v][k];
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
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t start = plat_ticks24();
    prepare_patch();
    int single_core = !FM1B_CPU2 || !plat_cpu2_on();
    unsigned complexity = (unsigned)(render_params.complexity + render_params.global_cost);
    if (complexity < last_complexity)
        load_cap = PRISM_VOICES;
    last_complexity = complexity;
    unsigned limit = single_core ? prism_budget_limit(&render_params, 56) : render_params.limit;
    if (limit > render_params.limit)
        limit = render_params.limit;
    if (limit > load_cap)
        limit = load_cap;
    if (!limit)
        limit = 1;
    if (limit != effective_voices) {
        effective_voices = limit;
        prism_set_voice_limit(&synth, limit);
    }
    take_midi();
    unsigned active = 0, worker_active = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (synth.voice[i].stage != PRISM_IDLE || synth.voice[i].tail != 0.0f) {
            active++;
            worker_active += i >= HALF_VOICES;
        }
    }
    /* Keep the committed lane intact so a failed worker can be rerun from its original state. */
    int offloaded = 0;
    if (worker_active && worker_active < active && !single_core && FM1B_CPU2) {
        memcpy(worker_voices, synth.voice + HALF_VOICES, sizeof worker_voices);
        worker_delay_checkpoint(n, 0);
        offloaded = plat_cpu2_run(render_worker, n);
    }
    prism_render_lane(synth.voice, HALF_VOICES, &render_params, mix_a[0], mix_a[1],
                      render_params.global_source ? mod_a : 0, n);
    if (FM1B_CPU2 && offloaded && plat_cpu2_wait() == 0)
        memcpy(synth.voice + HALF_VOICES, worker_voices, sizeof worker_voices);
    else {
        if (offloaded)
            worker_delay_checkpoint(n, 1);
        prism_render_lane(synth.voice + HALF_VOICES, HALF_VOICES, &render_params, mix_b[0], mix_b[1],
                          render_params.global_source ? mod_b : 0, n);
    }
    prism_output_fx(&synth, &render_params, lr, mix_a[0], mix_a[1], mix_b[0], mix_b[1],
                    render_params.global_source ? mod_a : 0, render_params.global_source ? mod_b : 0,
                    n, master_q12, values[PARAM_LEVEL], values[PARAM_PAN]);
    uint32_t ticks = plat_ticks24() - start;
    if (ticks > peak_ticks[active])
        peak_ticks[active] = ticks;
    if (ticks > LOAD_FLOOR_TICKS && active > 1 && load_cap >= active)
        load_cap = active - 1u;
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    memset(&synth, 0, sizeof synth);
    prism_attach_strings(&synth, string_memory);
    prism_attach_combs(&synth, comb_memory);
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
    if (values[i] != value) {
        uint32_t lock = plat_lock();
        values[i] = value;
        patch_dirty = 1;
        if (i == PARAM_POLY)
            prism_set_voice_limit(&synth, (unsigned)value);
        plat_unlock(lock);
        prism_ui.dirty = prism_ui.redraw = 1;
    }
    return value;
}

struct saved_settings {
    uint32_t magic;
    struct { uint16_t id; int16_t value; } params[PARAM_COUNT];
};

static void restore_settings(void)
{
    struct saved_settings saved;
    int bytes = plat_store_load(OBJ_SETTINGS, &saved, sizeof saved);
    if (bytes < 4 || bytes > (int)sizeof saved || bytes % 4 || saved.magic != settings_magic)
        return;
    for (int entry = 0; entry < (bytes - 4) / 4; entry++) {
        for (unsigned i = 0; i < PARAM_COUNT; i++) {
            if (param_defs[i].id == saved.params[entry].id) {
                app_param_set(i, saved.params[entry].value);
                break;
            }
        }
    }
    prism_ui.dirty = 0;
}

static void save_settings(void)
{
    struct saved_settings saved = {.magic = settings_magic};
    for (unsigned i = 0; i < PARAM_COUNT; i++) {
        saved.params[i].id = param_defs[i].id;
        saved.params[i].value = (int16_t)values[i];
    }
    if (plat_store_save(OBJ_SETTINGS, &saved, sizeof saved) == 0) {
        prism_ui.dirty = 0;
        prism_ui.status = "SAVED";
    } else {
        prism_ui.status = "SAVE FAILED";
    }
    prism_ui.redraw = 1;
    app_say(prism_ui.status, "");
}

int app_file_busy(void)
{
    return 1;
}

void app_file_changed(uint32_t object)
{
    (void)object;
}

void app_init(void)
{
    memset(&prism_ui, 0, sizeof prism_ui);
    memset(&synth, 0, sizeof synth);
    prism_attach_strings(&synth, string_memory);
    prism_attach_combs(&synth, comb_memory);
    memset(peak_ticks, 0, sizeof peak_ticks);
    load_cap = PRISM_VOICES;
    last_complexity = 0;
    prism_init_models();
    if (FM1B_CPU2)
        plat_cpu2_set(1);
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        values[i] = param_defs[i].def;
    restore_settings();
    patch_dirty = 1;
    prepare_patch();
    effective_voices = render_params.limit;
}

#include "src/ui/panel.h"

void app_log(void (*line)(const char *text))
{
    static const char digits[] = "0123456789ABCDEF";
    char text[] = "PRISM FLASH 000000";
    for (unsigned i = 0; i < 6; i++)
        text[12 + i] = digits[(flash_jedec >> (20 - 4 * i)) & 15u];
    line(text);
    for (unsigned i = 0; i <= PRISM_VOICES; i += 3) {
        char profile[40];
        char *out = append_number(append_text(profile, "M3 T24 "), (int)i, 1);
        for (unsigned j = i; j < i + 3 && j <= PRISM_VOICES; j++)
            out = append_number(append_text(out, " "), (int)peak_ticks[j], 1);
        line(profile);
    }
    char core[40];
    char *out = append_number(append_text(core, "M3 CORE2 "), FM1B_CPU2 ? plat_cpu2_on() : 0, 1);
    out = append_number(append_text(out, " FAIL "), FM1B_CPU2 ? plat_cpu2_gave_up() : 0, 1);
    append_number(append_text(out, " XRUN "), (int)plat_xruns(), 1);
    line(core);
    char workload[64];
    out = append_number(append_text(workload, "M3 ROUTE "), render_params.route, 1);
    out = append_number(append_text(out, " F3 "), render_params.filter[2].model >= 0, 1);
    out = append_number(append_text(out, " DIST "), render_params.dist_type, 1);
    out = append_number(append_text(out, " COUPLED "), (int)render_params.coupled, 1);
    append_number(append_text(out, " STACK "), FM1B_CPU2 ? (int)plat_cpu2_stack() : 0, 1);
    line(workload);
    char capacity[40];
    out = append_number(append_text(capacity, "M3 LIMIT "), (int)effective_voices, 1);
    append_number(append_text(out, " LOAD CAP "), (int)load_cap, 1);
    line(capacity);
    char clock[32];
    append_number(append_text(clock, "M3 CLK KHZ "), (int)plat_cpu_khz(), 1);
    line(clock);
}
