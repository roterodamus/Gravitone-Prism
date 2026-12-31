/* SPDX-License-Identifier: GPL-3.0-only */
/* The fm1-base unity app renders the panel using its drawing helpers. */
static char *append_text(char *out, const char *text)
{
    while (*text)
        *out++ = *text++;
    *out = 0;
    return out;
}

static void chord_label(char *text, struct chord_voicing voicing)
{
    if (!voicing.buttons) {
        append_text(text, "SINGLE");
        return;
    }
    static const char *const quality[] = {"CHORD", "MAJOR", "MINOR", "DIM"};
    uint16_t additions = voicing.additions;
    const char *name = quality[voicing.quality];
    if (!voicing.quality && (additions & (ADD2 | ADD4))) {
        if (additions & ADD2) {
            name = "SUS 2";
            additions &= ~ADD2;
        } else {
            name = "SUS 4";
            additions &= ~ADD4;
        }
    }
    char *out = append_text(text, name);
    static const struct { uint16_t flag; const char *label; } tags[] = {
        {ADD2, " +2"}, {ADD4, " +4"}, {ADD6, " +6"}, {FLAT7, " b7"}, {ADD7, " M7"}, {ADD9, " +9"},
    };
    for (unsigned k = 0; k < sizeof tags / sizeof *tags; k++)
        if (additions & tags[k].flag)
            out = append_text(out, tags[k].label);
}

static unsigned prism_text_length(const char *text)
{
    const char *end = text;
    while (*end)
        end++;
    return (unsigned)(end - text);
}

static char *append_number(char *out, int value, unsigned width)
{
    char digits[12];
    unsigned count = 0;
    unsigned magnitude = (unsigned)value;
    if (value < 0) {
        *out++ = '-';
        magnitude = 0u - magnitude;
    }
    do {
        digits[count++] = (char)('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude || count < width);
    while (count)
        *out++ = digits[--count];
    *out = 0;
    return out;
}

static int filter_page_model(unsigned index)
{
    if (index == PARAM_FILTER_MODE || index == PARAM_DRIVE)
        return values[PARAM_F1_MODEL];
    if (index == PARAM_F2_MODE || index == PARAM_F2_DRIVE)
        return values[PARAM_F2_MODEL];
    if (index == PARAM_F3_MODE || index == PARAM_F3_DRIVE)
        return values[PARAM_F3_MODEL];
    return -1;
}

static unsigned pulse_width_control(unsigned index, int *side)
{
    static const unsigned models[] = {PARAM_OSC1_MODEL, PARAM_OSC2_MODEL, PARAM_OSC3_MODEL};
    static const unsigned shapes[] = {PARAM_OSC1_P1, PARAM_OSC2_P1, PARAM_OSC3_P1};
    static const unsigned widths[] = {PARAM_OSC1_WIDTH, PARAM_OSC2_WIDTH, PARAM_OSC3_WIDTH};
    for (unsigned osc = 0; osc < PRISM_OSCS; osc++) {
        unsigned offset = index - shapes[osc];
        if (offset < 3u && values[models[osc]] == 3) {
            *side = offset == 0 ? -1 : offset == 1 ? 1 : 0;
            return widths[osc];
        }
    }
    return PARAM_COUNT;
}

static int pulse_width_amount(unsigned width, int side)
{
    return clamp(side * (values[width] - 50), 0, 45);
}

static const char *osc1_shape_name(unsigned index)
{
    unsigned shape = index - PARAM_OSC1_P1;
    return shape < 3u ? osc1_model_shape[values[PARAM_OSC1_MODEL]][shape] : 0;
}

static const char *panel_param_name(unsigned index)
{
    int side;
    if (pulse_width_control(index, &side) != PARAM_COUNT && side)
        return side < 0 ? "P1 NARROW" : "P2 WIDE";
    const char *shape = osc1_shape_name(index);
    return shape ? shape : param_defs[index].name;
}

static int panel_hidden(unsigned index)
{
    const char *shape = osc1_shape_name(index);
    if (shape && shape[0] == '-')
        return 1;
    int side;
    if (pulse_width_control(index, &side) != PARAM_COUNT && !side)
        return 1;
    if (index == PARAM_DRIVE || index == PARAM_F2_DRIVE || index == PARAM_F3_DRIVE) {
        int model = filter_page_model(index);
        return model == PRISM_BIQUAD || model == PRISM_VOWEL || model == PRISM_COMB_FILTER;
    }
    return 0;
}

static void param_text(unsigned index, char *out)
{
    const plat_param_t *param = &param_defs[index];
    int value = (int)values[index];
    int side;
    unsigned width = pulse_width_control(index, &side);
    if (width != PARAM_COUNT && side) {
        int amount = (pulse_width_amount(width, side) * 100 + 22) / 45;
        if (side > 0 && amount)
            out = append_text(out, "+");
        append_text(append_number(out, side * amount, 1), "%");
    } else if (is_destination(index)) {
        int destination = target_index(value);
        if (destination < 0) {
            append_text(out, "OFF");
        } else {
            const plat_param_t *target = &param_defs[destination];
            append_text(append_number(out, value, 1), " ");
            char *tail = out + prism_text_length(out);
            for (unsigned i = 0; target->name[i] && i < 9; i++)
                *tail++ = target->name[i];
            *tail = 0;
        }
    } else if (index == PARAM_FILTER_MODE || index == PARAM_F2_MODE || index == PARAM_F3_MODE) {
        int model = filter_page_model(index);
        int mode = prism_filter_mode(model, value);
        const char *name = param->labels[mode];
        if (model == PRISM_COMB_FILTER)
            name = mode == 2 ? "NEG" : "POS";
        else if (model == PRISM_VOWEL)
            name = "VOWELS";
        else if (mode == 0 && (model == PRISM_BIQUAD || model == PRISM_SALLEN_KEY))
            name = "LP";
        append_text(out, name);
    } else if (param->labels)
        append_text(out, param->labels[value - param->min]);
    else
        append_text(append_number(out, value, 1), param->unit);
}

void app_say(const char *title, const char *value)
{
    char line[96];
    unsigned n = 0;
    if (!ann_on())
        return;
    while (title && *title && n < sizeof line - 1)
        line[n++] = *title++;
    if (n && value && *value && n < sizeof line - 1)
        line[n++] = ' ';
    while (value && *value && n < sizeof line - 1)
        line[n++] = *value++;
    line[n] = 0;
    ann_say(line, 0, ANN_NOW);
}

static void say_presets(void);
static void say_save(void);

static void preset_label(char *out, unsigned bank, unsigned slot, const uint8_t *header);
#include "sculpt_screen.h"

enum { SETTINGS_MIDI, SETTINGS_PERFORMANCE, SETTINGS_ABOUT, SETTINGS_DIAGNOSTICS, SETTINGS_COUNT, SETTINGS_SCULPT = SETTINGS_COUNT };
static const char *const settings_titles[] = {"MIDI", "DEVICE", "ABOUT", "DIAGNOSTICS"};

static const unsigned settings_midi[] = {
    PARAM_GLOBAL_MIDI_CH, PARAM_GLOBAL_THRU, PARAM_GLOBAL_TRANSPOSE, PARAM_COUNT, PARAM_GLOBAL_BT_AUTO, PARAM_GLOBAL_VELOCITY, PARAM_GLOBAL_MPE, PARAM_GLOBAL_MPE_RANGE, PARAM_GLOBAL_CHORD_CH,
};
enum { DEVICE_CLOCK_ROW = PARAM_COUNT + 1 };
static const unsigned settings_performance[] = {
    PARAM_GLOBAL_ALGORITHM, PARAM_GLOBAL_OCT_BEND, PARAM_GLOBAL_TUNE, PARAM_GLOBAL_GLOW, PARAM_GLOBAL_ACCEL,
    PARAM_GLOBAL_CEILING, PARAM_GLOBAL_RATE, PARAM_GLOBAL_QUALITY, PARAM_GLOBAL_GUARD,
    PARAM_GLOBAL_FX_PERF, PARAM_GLOBAL_ADAA, PARAM_GLOBAL_CPU2_FX, PARAM_GLOBAL_PM_PERF, DEVICE_CLOCK_ROW,
};

static unsigned settings_rows(const unsigned **rows)
{
    if (prism_ui.global_at == SETTINGS_MIDI) {
        *rows = settings_midi;
        return sizeof settings_midi / sizeof *settings_midi;
    }
    *rows = settings_performance;
    return prism_ui.global_at == SETTINGS_PERFORMANCE
        ? sizeof settings_performance / sizeof *settings_performance : 0;
}

static void say_settings(void)
{
    char text[64];
    if (prism_ui.global_at == SETTINGS_SCULPT) {
        sculpt_announce();
        return;
    }
    if (prism_ui.ble_page) {
        if (prism_ui.ble_code >= 0)
            append_number(append_text(text, "CODE "), prism_ui.ble_code, 6);
        else if (btdev_busy())
            append_text(text, controller.current.name);
        else if (controller.count)
            append_text(text, controller_name(controller.pick));
        else
            btdev_title(text);
        app_say("BT-MIDI CONNECT", text);
        return;
    }
    const unsigned *rows;
    if (settings_rows(&rows)) {
        unsigned index = rows[prism_ui.global_row];
        if (index == DEVICE_CLOCK_ROW) {
            char *out = append_text(text, clock_choice ? "CPU CLOCK 396 MHZ EXPERIMENTAL" : "CPU CLOCK 360 MHZ");
            append_text(out, plat_cpu_396() ? ", NOW 396, SAVE AND RESTART" : ", NOW 360, SAVE AND RESTART");
        } else if (index == PARAM_COUNT)
            append_text(text, FM1B_BLE_CENTRAL ? "BLUETOOTH MIDI, K2 TO OPEN" : "BLUETOOTH MIDI UNAVAILABLE");
        else
            param_text(index, append_text(append_text(text, param_defs[index].name), " "));
    } else if (prism_ui.global_at == SETTINGS_ABOUT) {
        append_text(text, APP_NAME " " APP_VERSION ", by Roterodamus. USB recovery");
    } else {
        char *out = append_number(append_text(text, "CPU AUDIO "), (int)prism_ui.cpu, 1);
        out = append_number(append_text(out, " PERCENT, XRUNS "), (int)prism_ui.xruns, 1);
        out = append_number(append_text(out, ", VOICES "), (int)effective_voices, 1);
        append_number(append_text(out, " OF "), values[PARAM_POLY], 1);
    }
    app_say(settings_titles[prism_ui.global_at], text);
}

static int chord_page(void)
{
    return prism_ui.page == PAGE_CHORD || prism_ui.page == PAGE_CHORD_SETUP;
}

static const char *current_page_title(void)
{
    static const char *const titles[][2] = {
        {"REVERB HALL", "HALL TONE"}, {"REVERB PLATE", "PLATE TONE"},
        {"REVERB HALL", "HALL TONE"}, {"REVERB ROOM", "ROOM TONE"},
        {"REVERB SPRING", "SPRING TONE"}, {"REVERB SPACE", "SPACE TONE"}
    };
    if (prism_ui.page == PAGE_REVERB || prism_ui.page == PAGE_REVERB_TONE)
        return titles[values[PARAM_REVERB_MODEL]][prism_ui.page == PAGE_REVERB_TONE];
    return param_pages[prism_ui.page];
}

static void say_page(void)
{
    if (prism_ui.save_menu) {
        say_save();
        return;
    }
    if (prism_ui.preset_menu) {
        say_presets();
        return;
    }
    if (prism_ui.global_menu) {
        say_settings();
        return;
    }
    char text[80] = "";
    char *out = text;
    for (unsigned i = 0; i < 4; i++) {
        char value[40];
        unsigned index = param_knobs[prism_ui.page][i];
        if (index == PARAM_COUNT || panel_hidden(index))
            continue;
        int target = is_destination(index) ? target_index(values[index]) : -1;
        if (target >= 0)
            append_text(append_text(append_text(value, param_pages[param_defs[target].group]), " "),
                        param_defs[target].name);
        else
            param_text(index, value);
        const char *name = panel_param_name(index);
        if ((unsigned)(out - text) + prism_text_length(name) + prism_text_length(value) + 4 >= sizeof text)
            break;
        if (i)
            out = append_text(out, ", ");
        out = append_text(out, name);
        out = append_text(out, " ");
        out = append_text(out, value);
    }
    if (prism_ui.page == PAGE_VOICE_LIMIT) {
        out = append_text(out, ", EFFECTIVE ");
        append_number(out, (int)effective_voices, 1);
    }
    if (chord_page() && (unsigned)(out - text) + 30u < sizeof text) {
        out = append_text(out, ", ");
        chord_label(out, prism_ui.chord_voicing);
    }
    app_say(prism_ui.page == PAGE_REVERB_TYPE ? "REVERB" : current_page_title(), text);
}

static void key_note(unsigned key, unsigned slot, unsigned velocity)
{
    unsigned note = prism_ui.key_notes[key][slot];
    play_note((int)note, PANEL_SOURCE - (int)key, velocity);
    if (prism_ui.key_echo[key])
        send_note(note, velocity);
}

static void release_key(unsigned key)
{
    unsigned count = prism_ui.key_count[key];
    if (prism_ui.strum_key == key + 1u) {
        count = prism_ui.strum_started;
        prism_ui.strum_key = 0;
    }
    for (unsigned k = 0; k < count; k++)
        key_note(key, k, 0);
    prism_ui.key_count[key] = 0;
}

static void order_strum(uint8_t *notes, unsigned count, unsigned mode)
{
    enum { STRUM_UP = 1, STRUM_DOWN, STRUM_ALTERNATE, STRUM_OUTSIDE };
    if (mode == STRUM_ALTERNATE) {
        mode = prism_ui.strum_down ? STRUM_DOWN : STRUM_UP;
        prism_ui.strum_down ^= 1u;
    }
    uint8_t sorted[CHORD_TONES];
    memcpy(sorted, notes, count);
    for (unsigned i = 0; i < count; i++) {
        unsigned index = i;
        if (mode == STRUM_DOWN)
            index = count - 1u - i;
        else if (mode == STRUM_OUTSIDE)
            index = i % 2u ? count - 1u - i / 2u : i / 2u;
        notes[i] = sorted[index];
    }
}

static unsigned strum_gap(void)
{
    return 160u - 3u * (unsigned)values[PARAM_CHORD_STRUM_SPEED] / 2u;
}

static void strum_input(void)
{
    if (!prism_ui.strum_key)
        return;
    uint32_t now = plat_ms();
    if ((int32_t)(now - prism_ui.strum_at) < 0)
        return;
    uint32_t lock = plat_lock();
    unsigned key = prism_ui.strum_key - 1u;
    key_note(key, prism_ui.strum_started++, prism_ui.strum_velocity);
    if (prism_ui.strum_started == prism_ui.key_count[key])
        prism_ui.strum_key = 0;
    else
        prism_ui.strum_at = now + strum_gap();
    plat_unlock(lock);
}

static void play_key(unsigned key, unsigned velocity)
{
    uint8_t *notes = prism_ui.key_notes[key];
    unsigned count = 1;
    if (prism_ui.chord_active)
        count = chord_notes(chord_root(key), prism_ui.chord_voicing, notes);
    else
        notes[0] = (uint8_t)clamp(53 + (int)key + 12 * values[PARAM_OCTAVE] + values[PARAM_GLOBAL_TRANSPOSE], 0, 127);
    prism_ui.key_count[key] = (uint8_t)count;
    prism_ui.key_echo[key] = !values[PARAM_ARP_ON];
    unsigned mode = values[PARAM_CHORD_STRUM];
    if (prism_ui.chord_active && count > 1 && mode && prism_ui.key_echo[key]) {
        order_strum(notes, count, mode);
        key_note(key, 0, velocity);
        prism_ui.strum_key = (uint8_t)(key + 1u);
        prism_ui.strum_started = 1;
        prism_ui.strum_velocity = (uint8_t)velocity;
        prism_ui.strum_at = plat_ms() + strum_gap();
        return;
    }
    for (unsigned k = 0; k < count; k++)
        key_note(key, k, velocity);
}

static unsigned panel_velocity(unsigned key)
{
#ifndef PLAT_HOST
    unsigned sensed = touch_sensed(key) ? touch_vel(key) : touch_vel_contact(key);
    if (sensed)
        return sensed;
#else
    (void)key;
#endif
    return 100;
}

static uint8_t remote_ports[NKEYS], remote_velocity[NKEYS];
static uint32_t remote_keys;

static void chord_keys(uint32_t keys, uint32_t changed)
{
    unsigned layout = values[PARAM_CHORD_LAYOUT], lock_mode = values[PARAM_CHORD_LOCK];
    if (prism_ui.chord_layout != layout) {
        prism_ui.chord_layout = (uint8_t)layout;
        prism_ui.chord_hold = 0;
        memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
        prism_ui.strum_down = 0;
        memset(&prism_ui.chord_gesture, 0, sizeof prism_ui.chord_gesture);
        changed |= keys;
    }
    if (prism_ui.chord_lock != lock_mode) {
        prism_ui.chord_lock = (uint8_t)lock_mode;
        memset(&prism_ui.chord_gesture, 0, sizeof prism_ui.chord_gesture);
    }
    uint16_t held = 0;
    for (unsigned k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if (!(keys & bit))
            continue;
        int button = chord_button_at(k);
        if (button == CHORD_HOLD && (changed & bit)) {
            prism_ui.chord_hold ^= 1;
            prism_ui.redraw = 1;
            app_say("CHORD HOLD", prism_ui.chord_hold ? "ON" : "OFF");
        } else if (button >= 0 && button < CHORD_HOLD) {
            held |= 1u << button;
        }
    }
    struct chord_voicing form = chord_gesture_update(&prism_ui.chord_gesture, held);
    const struct chord_voicing old = prism_ui.chord_voicing;
    int tones_changed = form.quality != old.quality || form.additions != old.additions ||
                        !!form.buttons != !!old.buttons;
    if (form.buttons != old.buttons || tones_changed) {
        prism_ui.redraw = 1;
        if (chord_page()) {
            char text[32];
            chord_label(text, form);
            app_say("CHORD", text);
        }
    }
    prism_ui.chord_voicing = form;
    int previous_down = 0, new_root = 0;
    for (unsigned k = 0; k < NKEYS; k++) {
        if (chord_button_at(k) >= 0)
            continue;
        uint32_t bit = 1u << k;
        previous_down |= (keys & prism_ui.keys & bit) != 0;
        new_root |= (keys & changed & bit) != 0;
    }
    unsigned latest = NKEYS;
    for (unsigned k = 0; k < NKEYS; k++) {
        if (chord_button_at(k) >= 0)
            continue;
        uint32_t bit = 1u << k;
        if (keys & changed & bit) {
            prism_ui.root_age[k] = ++prism_ui.root_order;
            prism_ui.root_velocity[k] = remote_ports[k] ? remote_velocity[k] : (uint8_t)panel_velocity(k);
        } else if (!(keys & bit) && (!prism_ui.chord_hold || (new_root && !previous_down))) {
            prism_ui.root_age[k] = 0;
        }
        if (prism_ui.root_age[k] && (latest == NKEYS ||
                prism_ui.root_age[k] > prism_ui.root_age[latest]))
            latest = k;
    }
    uint32_t lock = plat_lock();
    /* In chord voicings the latest root wins. With no form, root keys play independently. */
    for (unsigned k = 0; k < NKEYS; k++) {
        int wanted = prism_ui.root_age[k] && (!form.buttons || k == latest);
        if (!wanted || prism_ui.chord_dirty || tones_changed || (keys & changed & (1u << k)))
            release_key(k);
    }
    for (unsigned k = 0; k < NKEYS; k++)
        if (prism_ui.root_age[k] && (!form.buttons || k == latest) && !prism_ui.key_count[k])
            play_key(k, prism_ui.root_velocity[k]);
    prism_ui.chord_root_key = (uint8_t)latest;
    prism_ui.chord_dirty = 0;
    plat_unlock(lock);
}

static void merge_remote(uint32_t local)
{
    for (unsigned i = 0; i < CHORD_QUEUE; i++) {
        uint32_t lock = plat_lock();
        sync_remote();
        if (chord_midi.reset) {
            chord_midi.reset = 0;
            memset(remote_ports, 0, sizeof remote_ports);
            remote_keys = 0;
            prism_ui.chord_hold = 0;
            prism_ui.chord_dirty = 1;
        }
        if (chord_midi.read == chord_midi.write) {
            plat_unlock(lock);
            break;
        }
        struct chord_event e = chord_midi.events[chord_midi.read++ % CHORD_QUEUE];
        plat_unlock(lock);
        unsigned k = e.key;
        if (e.velocity) {
            remote_ports[k] |= e.port;
            remote_velocity[k] = e.velocity;
        } else {
            remote_ports[k] &= ~e.port;
        }
        if (remote_ports[k])
            remote_keys |= 1u << k;
        else
            remote_keys &= ~(1u << k);
        uint32_t keys = local | remote_keys;
        if (keys != prism_ui.keys || prism_ui.chord_dirty)
            chord_keys(keys, keys ^ prism_ui.keys);
        prism_ui.keys = keys;
    }
}

static void panel_keys(uint32_t keys)
{
    if (prism_ui.chord_active) {
        merge_remote(keys);
        keys |= remote_keys;
    }
    uint32_t changed = keys ^ prism_ui.keys;
    if (prism_ui.chord_active && (changed || prism_ui.chord_dirty)) {
        chord_keys(keys, changed);
    } else if (changed) {
        for (unsigned i = 0; i < NKEYS; i++) {
            uint32_t bit = 1u << i;
            if (!(changed & bit))
                continue;
            unsigned velocity = keys & bit ? panel_velocity(i) : 0;
            uint32_t lock = plat_lock();
            if (velocity)
                play_key(i, velocity);
            else
                release_key(i);
            plat_unlock(lock);
        }
    }
    prism_ui.keys = keys;
}

static void cancel_panel_gestures(void)
{
    prism_ui.rec_tap = prism_ui.rec_wait = 0;
    if (prism_ui.algo_popup) {
        prism_ui.algo_popup = 0;
        prism_ui.redraw = 1;
    }
}

static void open_page(unsigned page)
{
    cancel_panel_gestures();
    prism_ui.save_menu = prism_ui.preset_menu = 0;
    prism_ui.ble_page = prism_ui.global_menu = 0;

    prism_ui.page = page;
    prism_ui.status = 0;
    prism_ui.knob_seen = 0;
    prism_ui.redraw = 1;
    say_page();
}

static void open_global(unsigned at)
{
    cancel_panel_gestures();
    prism_ui.save_menu = prism_ui.preset_menu = 0;
    prism_ui.global_menu = 1;
    prism_ui.global_at = (uint8_t)at;
    prism_ui.global_row = 0;
    clock_choice = clock_saved;
    prism_ui.ble_page = 0;
    prism_ui.knob_seen = 0;
    prism_ui.status = 0;
    prism_ui.redraw = 1;

    say_settings();
}

static void settings_bluetooth(int open)
{
    prism_ui.ble_page = open;
    prism_ui.ble_code = open ? plat_ble_passkey() : -1;
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    controller_frame(open);
    say_settings();
}

struct page_section {
    uint8_t count, pages[8];
};

/* Only synth parameter pages enter this order. Global and performance menus keep their own navigation. */
static const struct page_section page_sections[] = {
    {2, {PAGE_MACROS, PAGE_PLAY}},
    {3, {PAGE_OSC_1, PAGE_OSC_1_SHP, PAGE_OSC_1_KEY}},
    {3, {PAGE_OSC_2, PAGE_OSC_2_SHP, PAGE_OSC_2_KEY}},
    {3, {PAGE_OSC_3, PAGE_OSC_3_SHP, PAGE_OSC_3_KEY}},
    {1, {PAGE_SUB}},
    {3, {PAGE_NOISE, PAGE_RING, PAGE_RING_MOD}},
    {5, {PAGE_VOICE, PAGE_VOICE_LIMIT, PAGE_GLIDE, PAGE_PITCH_BEND, PAGE_DRIFT}},
    {3, {PAGE_FM_TO_OSC1, PAGE_FM1_TYPES, PAGE_FM1_AUX}},
    {3, {PAGE_FM_TO_OSC2, PAGE_FM2_TYPES, PAGE_FM2_AUX}},
    {3, {PAGE_FM_TO_OSC3, PAGE_FM3_TYPES, PAGE_FM3_AUX}},
    {3, {PAGE_FILTER_1, PAGE_F1_SETUP, PAGE_F1_FM}},
    {3, {PAGE_FILTER_2, PAGE_F2_SETUP, PAGE_F2_FM}},
    {2, {PAGE_ROUTING, PAGE_FILTER_DRIFT}},
    {2, {PAGE_DISTORTION, PAGE_DIST_SHAPE}},
    {3, {PAGE_FILTER_3, PAGE_F3_SETUP, PAGE_F3_FM}},
    {4, {PAGE_AMP, PAGE_AMP_TIME, PAGE_AMP_CURVE, PAGE_AMP_RESET}},
    {4, {PAGE_FILTER_ENV, PAGE_FENV_TIME, PAGE_FENV_CURVE, PAGE_FENV_RESET}},
    {4, {PAGE_ENV3, PAGE_ENV3_TIME, PAGE_ENV3_CURVE, PAGE_ENV3_RESET}},
    {4, {PAGE_ENV4, PAGE_ENV4_TIME, PAGE_ENV4_CURVE, PAGE_ENV4_RESET}},
    {5, {PAGE_ENV5, PAGE_ENV5_GATE, PAGE_ENV5_TIME, PAGE_ENV5_CURVE, PAGE_ENV5_RESET}},
    {4, {PAGE_LFO, PAGE_LFO1_SHAPE, PAGE_LFO1_CLOCK, PAGE_LFO1_ENV}},
    {4, {PAGE_LFO2, PAGE_LFO2_SHAPE, PAGE_LFO2_CLOCK, PAGE_LFO2_ENV}},
    {4, {PAGE_LFO3, PAGE_LFO3_SHAPE, PAGE_LFO3_CLOCK, PAGE_LFO3_ENV}},
    {3, {PAGE_LFO4, PAGE_LFO4_SHAPE, PAGE_LFO4_CLOCK}},
    {3, {PAGE_LFO5, PAGE_LFO5_SHAPE, PAGE_LFO5_CLOCK}},
    {3, {PAGE_LFO6, PAGE_LFO6_SHAPE, PAGE_LFO6_CLOCK}},
    {2, {PAGE_MOD_1, PAGE_MOD_1_CURVE}},
    {2, {PAGE_MOD_2, PAGE_MOD_2_CURVE}},
    {2, {PAGE_MOD_3, PAGE_MOD_3_CURVE}},
    {2, {PAGE_MOD_4, PAGE_MOD_4_CURVE}},
    {2, {PAGE_MOD_5, PAGE_MOD_5_CURVE}},
    {2, {PAGE_MOD_6, PAGE_MOD_6_CURVE}},
    {2, {PAGE_MOD_7, PAGE_MOD_7_CURVE}},
    {2, {PAGE_MOD_8, PAGE_MOD_8_CURVE}},
    {2, {PAGE_MOD_9, PAGE_MOD_9_CURVE}},
    {2, {PAGE_MOD_10, PAGE_MOD_10_CURVE}},
    {1, {PAGE_CHORUS}},
    {2, {PAGE_PHASER, PAGE_PHASER_SETUP}},
    {2, {PAGE_DELAY, PAGE_DELAY_CLOCK}},
    {3, {PAGE_REVERB, PAGE_REVERB_TONE, PAGE_REVERB_TYPE}},
    {2, {PAGE_COMPRESSOR, PAGE_COMP_DYNAMICS}},
    {1, {PAGE_MOD_CLOCK}},
    {4, {PAGE_ARP, PAGE_ARP_CLOCK, PAGE_ARP_SETUP, PAGE_ARP_PATTERN}},
    {4, {PAGE_ARP_1_TO_4, PAGE_ARP_5_TO_8, PAGE_ARP_9_TO_12, PAGE_ARP_13_TO_16}},
};

static const struct page_section macro_sections[] = {
    {8, {PAGE_MAC_1_MAP_1, PAGE_MAC_1_MAP_2, PAGE_MAC_1_MAP_3, PAGE_MAC_1_MAP_4, PAGE_MAC_1_MAP_5, PAGE_MAC_1_MAP_6, PAGE_MAC_1_MAP_7, PAGE_MAC_1_MAP_8}},
    {8, {PAGE_MAC_2_MAP_1, PAGE_MAC_2_MAP_2, PAGE_MAC_2_MAP_3, PAGE_MAC_2_MAP_4, PAGE_MAC_2_MAP_5, PAGE_MAC_2_MAP_6, PAGE_MAC_2_MAP_7, PAGE_MAC_2_MAP_8}},
    {8, {PAGE_MAC_3_MAP_1, PAGE_MAC_3_MAP_2, PAGE_MAC_3_MAP_3, PAGE_MAC_3_MAP_4, PAGE_MAC_3_MAP_5, PAGE_MAC_3_MAP_6, PAGE_MAC_3_MAP_7, PAGE_MAC_3_MAP_8}},
    {8, {PAGE_MAC_4_MAP_1, PAGE_MAC_4_MAP_2, PAGE_MAC_4_MAP_3, PAGE_MAC_4_MAP_4, PAGE_MAC_4_MAP_5, PAGE_MAC_4_MAP_6, PAGE_MAC_4_MAP_7, PAGE_MAC_4_MAP_8}},
};

enum { FIRST_SEL_SECTION = 1, LAST_SEL_SECTION = 9, FIRST_SEQ_SECTION = 10, LAST_SEQ_SECTION = 14,
       FIRST_ENV_SECTION = 15, LAST_ENV_SECTION = 19, FIRST_LFO_SECTION = 20, LAST_LFO_SECTION = 25,
       FIRST_MOD_SECTION = 26, LAST_MOD_SECTION = 35,
       FIRST_FX_SECTION = 36, LAST_FX_SECTION = 40,
       SECTION_COUNT = sizeof page_sections / sizeof *page_sections, FIRST_ARP_SECTION = SECTION_COUNT - 2 };

static unsigned find_page(const struct page_section *sections, unsigned count, unsigned *position)
{
    for (unsigned i = 0; i < count; i++) {
        const struct page_section *section = &sections[i];
        for (unsigned k = 0; k < section->count; k++) {
            if (section->pages[k] == prism_ui.page) {
                *position = k;
                return i;
            }
        }
    }
    *position = 0;
    return count;
}

static unsigned find_section(unsigned *position)
{
    return find_page(page_sections, SECTION_COUNT, position);
}

enum { MACRO_SECTION_COUNT = sizeof macro_sections / sizeof *macro_sections, HOME_HOLD_MS = 450 };

static int in_macro_menu(void)
{
    unsigned position;
    return find_page(macro_sections, MACRO_SECTION_COUNT, &position) < MACRO_SECTION_COUNT;
}

static void next_bookmark(unsigned first, unsigned last)
{
    unsigned position;
    unsigned group = find_section(&position);
    unsigned next = !prism_ui.ble_page && group >= first && group < last ? group + 1u : first;
    open_page(page_sections[next].pages[0]);
}

static unsigned global_count(void)
{
    unsigned count = 0;
    for (unsigned i = 0; i < SECTION_COUNT; i++)
        count += page_sections[i].count;
    return count;
}

static unsigned global_index(unsigned group, unsigned position)
{
    for (unsigned i = 0; i < group; i++)
        position += page_sections[i].count;
    return position;
}

static unsigned select_page(int32_t turn)
{
    unsigned position;
    unsigned group = find_section(&position);
    const struct page_section *sections = page_sections;
    unsigned groups = SECTION_COUNT;
    if (group == SECTION_COUNT) {
        sections = macro_sections;
        groups = MACRO_SECTION_COUNT;
        group = find_page(sections, groups, &position);
        if (group == groups)
            return prism_ui.page;
    }
    unsigned total = 0;
    for (unsigned i = 0; i < groups; i++) {
        if (i < group)
            position += sections[i].count;
        total += sections[i].count;
    }
    int count = (int)total;
    unsigned next = (unsigned)(((int)position + turn % count + count) % count);
    for (unsigned i = 0; i < groups; i++) {
        if (next < sections[i].count)
            return sections[i].pages[next];
        next -= sections[i].count;
    }
    return prism_ui.page;
}

static unsigned favorite_slot(unsigned page)
{
    unsigned slot = 0;
    for (; slot < FAVORITE_LIMIT && favorite_ids[slot]; slot++)
        for (unsigned knob = 0; knob < 4; knob++) {
            unsigned param = param_knobs[page][knob];
            if (param < PARAM_COUNT && param_defs[param].id == favorite_ids[slot])
                return slot;
        }
    return FAVORITE_LIMIT;
}

static unsigned favorite_count(void)
{
    unsigned count = 0;
    while (count < FAVORITE_LIMIT && favorite_ids[count])
        count++;
    return count;
}

static void restore_favorite(unsigned id)
{
    unsigned param = find_parameter(id), count = favorite_count();
    if (param == PARAM_COUNT || count == FAVORITE_LIMIT)
        return;
    unsigned page = param_defs[param].group;
    unsigned knob = 0;
    while (knob < 4 && param_knobs[page][knob] != param)
        knob++;
    if (knob == 4)
        return;
    for (unsigned group = 0; group < SECTION_COUNT; group++)
        for (unsigned pos = 0; pos < page_sections[group].count; pos++)
            if (page_sections[group].pages[pos] == page && favorite_slot(page) == FAVORITE_LIMIT)
                favorite_ids[count] = (uint16_t)id;
}

static void toggle_favorite(void)
{
    unsigned position;
    if (find_section(&position) == SECTION_COUNT)
        return;

    unsigned slot = favorite_slot(prism_ui.page), count = favorite_count();
    if (slot < count) {
        for (; slot + 1 < count; slot++)
            favorite_ids[slot] = favorite_ids[slot + 1];
        favorite_ids[slot] = 0;
        prism_ui.status = "FAVORITE REMOVED";
    } else if (count < FAVORITE_LIMIT) {
        for (unsigned knob = 0; knob < 4; knob++) {
            unsigned param = param_knobs[prism_ui.page][knob];
            if (param < PARAM_COUNT) {
                favorite_ids[count] = param_defs[param].id;
                break;
            }
        }
        prism_ui.status = "FAVORITE ADDED";
    } else {
        prism_ui.status = "FAVORITES FULL";
    }
    if (slot < FAVORITE_LIMIT || count < FAVORITE_LIMIT)
        prism_ui.dirty = 1;
    prism_ui.redraw = 1;
    app_say(prism_ui.status, current_page_title());
}

static void browse_favorites(int32_t turn)
{
    unsigned favorites[FAVORITE_LIMIT], count = 0, before = 0, position;
    unsigned group = find_section(&position);
    unsigned current = group == SECTION_COUNT ? global_count() : global_index(group, position);
    unsigned index = 0;
    for (unsigned i = 0; i < SECTION_COUNT; i++)
        for (unsigned k = 0; k < page_sections[i].count; k++, index++) {
            unsigned page = page_sections[i].pages[k];
            if (favorite_slot(page) < FAVORITE_LIMIT) {
                favorites[count++] = page;
                before += index < current;
            }
        }

    if (!count) {
        prism_ui.status = "NO FAVORITES";
        prism_ui.redraw = 1;
        app_say("FAVORITES", "DOUBLE PRESS REC TO ADD");
        return;
    }
    int start = (int)before;
    if (turn > 0 && favorite_slot(prism_ui.page) == FAVORITE_LIMIT)
        start--;
    int next = (start + turn % (int)count + (int)count) % (int)count;
    if (favorites[next] != prism_ui.page)
        open_page(favorites[next]);
}

static void home_button(uint32_t buttons, uint32_t pressed, uint32_t released)
{
    const uint32_t sections = (1u << B_SEL) | (1u << B_SEQ) | (1u << B_ENV) |
        (1u << B_LFO) | (1u << B_FX) | (1u << B_EDIT) | (1u << B_GLO) | (1u << B_ARP) | (1u << B_PLAY);
    uint32_t now = plat_ms();
    if (pressed & (1u << B_HOME)) {
        prism_ui.home_started = now;
        prism_ui.home_pending = 1;
    }
    if (pressed & sections)
        prism_ui.home_pending = 0;
    if (!prism_ui.home_pending)
        return;
    if (now - prism_ui.home_started >= HOME_HOLD_MS &&
        ((buttons | released) & (1u << B_HOME))) {
        prism_ui.home_pending = 0;
        open_page(!prism_ui.ble_page && in_macro_menu() ? PAGE_MACROS : macro_sections[0].pages[0]);
    } else if (released & (1u << B_HOME)) {
        prism_ui.home_pending = 0;
        unsigned position;
        unsigned group = find_page(macro_sections, MACRO_SECTION_COUNT, &position);
        if (!prism_ui.ble_page && group < MACRO_SECTION_COUNT)
            open_page(macro_sections[(group + 1u) % MACRO_SECTION_COUNT].pages[0]);
        else
            open_page(PAGE_MACROS);
    }
}

static unsigned preset_wrap(int index)
{
    const int count = PATCH_SLOTS;
    return (unsigned)((index % count + count) % count);
}

static void preset_label(char *out, unsigned bank, unsigned slot, const uint8_t *header)
{
    *out++ = (char)('A' + bank);
    out = append_number(out, (int)slot, 3);
    if (!header || slot_length(header, slot) < PATCH_HEADER)
        return;
    const uint8_t *patch = slot_data(header, slot);
    if (!patch[8])
        return;
    *out++ = ' ';
    for (unsigned i = 0; i < 16 && patch[8+i]; i++)
        *out++ = (char)patch[8+i];
    *out = 0;
}

static void say_presets(void)
{
    unsigned bank = prism_ui.preset_bank;
    char text[24];
    preset_label(text, bank, prism_ui.preset_cursor, bank_data(bank));
    app_say("PRESETS", text);
}

static void preset_choose(unsigned slot)
{
    prism_ui.preset_cursor = slot;
    patch_select((int)(prism_ui.preset_bank * PATCH_SLOTS + slot));
    prism_ui.status = 0;
    say_presets();
}

static void browse_patches(int32_t turn)
{
    if (!prism_ui.preset_menu) {
        prism_ui.preset_menu = 1;
        prism_ui.status = 0;
        prism_ui.redraw = 1;
        if (selected_slot >= 0) {
            prism_ui.preset_bank = (uint8_t)((unsigned)selected_slot / PATCH_SLOTS);
            prism_ui.preset_cursor = (unsigned)selected_slot % PATCH_SLOTS;
            say_presets();
        } else {
            preset_choose(0);
        }
        return;
    }
    unsigned next = preset_wrap((int)prism_ui.preset_cursor + turn % (int)PATCH_SLOTS);
    if (next != prism_ui.preset_cursor)
        preset_choose(next);
}

static void preset_bank_change(int step)
{
    int bank = clamp((int)prism_ui.preset_bank + step, 0, NBANKS - 1);
    if (bank != prism_ui.preset_bank) {
        prism_ui.preset_bank = (uint8_t)bank;
        preset_choose(prism_ui.preset_cursor);
    }
}

static int save_slot_in_use(void)
{
    const uint8_t *header = bank_data(prism_ui.save_target / PATCH_SLOTS);
    return header && slot_length(header, prism_ui.save_target % PATCH_SLOTS);
}

static void say_save(void)
{
    unsigned bank = prism_ui.save_target / PATCH_SLOTS;
    char target[24];
    preset_label(target, bank, prism_ui.save_target % PATCH_SLOTS, bank_data(bank));
    if (prism_ui.save_confirm) {
        char text[64];
        char *end = append_text(append_text(append_text(text, target), " WITH "), prism_ui.save_name);
        append_text(end, " SAVE YES HOME NO");
        app_say("OVERWRITE", text);
    } else {
        char text[56];
        char *end = append_text(append_text(append_text(text, target), save_slot_in_use() ? " IN USE " : " EMPTY "),
                                "NAME ");
        append_text(end, prism_ui.save_name);
        app_say("SAVE PATCH", text);
    }
}

static void enter_save(void)
{
    prism_ui.preset_menu = prism_ui.save_confirm = 0;
    prism_ui.save_menu = 1;
    prism_ui.save_target = selected_slot < 0 ? prism_ui.preset_bank * PATCH_SLOTS : (unsigned)selected_slot;
    prism_ui.save_character = 0;
    const char *name = !memcmp(selected_name, "INIT", 5) ? "PATCH" : selected_name;
    append_text(prism_ui.save_name, name);
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    say_save();
}

static void edit_save(unsigned encoder, int32_t turn)
{
    char *name = prism_ui.save_name;
    int length = (int)prism_text_length(name), cursor = prism_ui.save_character;
    int step = clamp(turn, -128, 128);
    if (encoder == EN_PRESET) {
        unsigned bank = prism_ui.save_target / PATCH_SLOTS;
        unsigned slot = prism_ui.save_target % PATCH_SLOTS;
        prism_ui.save_target = bank * PATCH_SLOTS + preset_wrap((int)slot + turn % (int)PATCH_SLOTS);
        say_save();
    } else if (encoder == EN_K1) {
        if (cursor == length) {
            if (length == 16)
                return;
            name[length] = ' ';
            name[length + 1] = 0;
        }
        /* Cycle through the same printable ASCII used in the bank format. */
        name[cursor] = (char)(32 + ((name[cursor] - 32 + turn % 95 + 95) % 95));
    } else if (encoder == EN_K2) {
        prism_ui.save_character = (uint8_t)clamp(cursor + step, 0, length);
    } else if (encoder == EN_K3) {
        if (step > 0) {
            int added = clamp(step, 0, 16 - length);
            for (int i = length; i >= cursor; i--)
                name[i + added] = name[i];
            memset(name + cursor, ' ', (unsigned)added);
            prism_ui.save_character = (uint8_t)(cursor + added);
        } else {
            int removed = clamp(-step, 0, cursor);
            for (int i = cursor; i <= length; i++)
                name[i - removed] = name[i];
            prism_ui.save_character = (uint8_t)(cursor - removed);
        }
    } else {
        return;
    }
    prism_ui.status = 0;
    prism_ui.redraw = 1;
}

static void save_submit(void)
{
    if (!prism_ui.save_confirm && save_slot_in_use()) {
        prism_ui.save_confirm = 1;
        prism_ui.redraw = 1;
        say_save();
        return;
    }
    int previous_slot = selected_slot;
    char previous_name[17];
    memcpy(previous_name, selected_name, sizeof previous_name);
    selected_slot = (int)prism_ui.save_target;
    append_text(selected_name, prism_ui.save_name);
    unsigned length = prism_text_length(selected_name);
    while (length && selected_name[length - 1] == ' ')
        selected_name[--length] = 0;
    if (!length)
        append_text(selected_name, "PATCH");

    prism_ui.save_confirm = 0;
    if (save_settings(1) == -1) {
        selected_slot = previous_slot;
        memcpy(selected_name, previous_name, sizeof selected_name);
    } else {
        prism_ui.save_menu = 0;
    }
}

static void save_button(uint32_t buttons, uint32_t pressed, uint32_t released)
{
    if (pressed & (1u << B_SAVE)) {
        prism_ui.save_started = plat_ms();
        prism_ui.save_pending = 1;
    }
    if (!prism_ui.save_pending)
        return;
    if (!prism_ui.save_menu && ((buttons | released) & (1u << B_SAVE)) &&
        plat_ms() - prism_ui.save_started >= 450u) {
        prism_ui.save_pending = 0;
        enter_save();
    } else if (released & (1u << B_SAVE)) {
        prism_ui.save_pending = 0;
        if (prism_ui.save_menu || selected_slot >= 0) {
            if (!prism_ui.save_menu)
                enter_save();
            save_submit();
        } else {
            save_settings(1);
        }
    }
}

static void save_editor_input(uint32_t buttons, uint32_t pressed, uint32_t released)
{
    if (pressed & (1u << B_OCTUP))
        prism_ui.oct_fine = 1;
    for (unsigned i = 0; i < NE; i++) {
        int32_t turn = plat_enc((int)i);
        if (turn && !prism_ui.save_confirm && !(pressed & (1u << B_HOME)))
            edit_save(i, turn);
    }
    if (pressed & (1u << B_HOME)) {
        prism_ui.save_pending = prism_ui.home_pending = 0;
        if (prism_ui.save_confirm) {
            prism_ui.save_confirm = 0;
            say_save();
        } else {
            prism_ui.save_menu = 0;
        }
        prism_ui.status = 0;
        prism_ui.redraw = 1;
        return;
    }
    if (!prism_ui.save_confirm && (pressed & ((1u << B_OCTDN) | (1u << B_OCTUP)))) {
        unsigned slot = prism_ui.save_target % PATCH_SLOTS;
        unsigned bank = prism_ui.save_target / PATCH_SLOTS;
        bank = (bank + (pressed & (1u << B_OCTUP) ? 1u : NBANKS - 1u)) % NBANKS;
        prism_ui.save_target = bank * PATCH_SLOTS + slot;
        prism_ui.status = 0;
        prism_ui.redraw = 1;
        say_save();
    }
    save_button(buttons, pressed, released);
}

static void change_param(unsigned index, int32_t turn, int step)
{
    char value[16];
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    int side;
    unsigned width = pulse_width_control(index, &side);
    if (width != PARAM_COUNT && side) {
        int amount = pulse_width_amount(width, side);
        if (amount || turn > 0)
            app_param_set(width, 50 + side * clamp(amount + step * clamp(turn, -45, 45), 0, 45));
        param_text(index, value);
        app_say(panel_param_name(index), value);
        return;
    }
    int value_at = values[index];
    if (index == PARAM_REVERB_MODEL) {
        /* Zero is a saved Classic alias, never a sixth choice on the panel. */
        value_at = clamp((value_at ? value_at : PRISM_REVERB_HALL) + clamp(turn, -5, 5),
                         PRISM_REVERB_PLATE, PRISM_REVERB_SPACE);
    } else if (is_destination(index)) {
        unsigned count = sizeof mod_targets / sizeof *mod_targets, position = 0;
        for (unsigned i = 0; i < count; i++)
            if (param_defs[mod_targets[i]].id == value_at)
                position = i + 1;
        int next = clamp((int)position + clamp(turn, -1024, 1024), 0, (int)count);
        value_at = next ? param_defs[mod_targets[next-1]].id : 0;
    } else if (index == PARAM_FILTER_MODE || index == PARAM_F2_MODE || index == PARAM_F3_MODE) {
        int model = filter_page_model(index);
        value_at = prism_filter_mode(model, value_at);
        int direction = turn > 0 ? 1 : -1;
        unsigned moves = (unsigned)(turn > 0 ? clamp(turn, 0, 9) : -clamp(turn, -9, 0));
        for (int next = value_at + direction; moves && next >= 0 && next < 9; next += direction) {
            if (prism_filter_mode(model, next) == next) {
                value_at = next;
                moves--;
            }
        }
    } else if (index == PARAM_GLOBAL_CEILING) {
        /* Enumerate by voice count while retaining stable companion values. */
        int direction = turn > 0 ? 1 : -1;
        int steps = direction * clamp(turn, -11, 11);
        while (steps--) {
            unsigned current = voice_ceiling((unsigned)value_at);
            unsigned nearest = direction > 0 ? PRISM_VOICES + 1u : 0u;
            for (unsigned i = 0; i < sizeof param_global_ceiling_labels / sizeof *param_global_ceiling_labels; i++) {
                unsigned candidate = voice_ceiling(i);
                if (candidate > 8u)
                    continue;
                if (direction > 0 ? candidate > current && candidate < nearest : candidate < current && candidate > nearest) {
                    nearest = candidate;
                    value_at = (int)i;
                }
            }
        }
    } else {
        value_at += step * clamp(turn, -32768, 32767);
    }
    app_param_set(index, value_at);
    param_text(index, value);
    int target = is_destination(index) ? target_index(values[index]) : -1;
    if (target >= 0)
        app_say(param_pages[param_defs[target].group], param_defs[target].name);
    else
        app_say(param_defs[index].name, value);
}

enum { ALGO_BPM, ALGO_MACRO_1, ALGO_MOD_WHEEL = 5, ALGO_FAVORITES,
       REC_DOUBLE_MS = 350, REC_TAP_MS = 250, ALGO_POPUP_MS = 1000 };

static void turn_algorithm(int32_t turn)
{
    unsigned mode = values[PARAM_GLOBAL_ALGORITHM];
    if (mode == ALGO_FAVORITES) {
        browse_favorites(turn);
        return;
    }

    int before, value;
    if (mode == ALGO_MOD_WHEEL) {
        uint32_t lock = plat_lock();
        before = cc_values[1];
        value = clamp(before + clamp(turn, -127, 127), 0, 127);
        cc_values[1] = (uint8_t)value;
        plat_unlock(lock);
        if (value != before) {
            char spoken[16];
            append_number(spoken, value, 1);
            app_say("MOD WHEEL", spoken);
        }
    } else {
        unsigned param = mode == ALGO_BPM ? PARAM_MOD_TEMPO : PARAM_MACRO1 + mode - ALGO_MACRO_1;
        before = values[param];
        value = app_param_set(param, before + clamp(turn, -270, 270));
        if (value != before) {
            char spoken[16];
            param_text(param, spoken);
            app_say(param_global_algorithm_labels[mode], spoken);
        }
    }
    if (value != before) {
        prism_ui.status = 0;
        if (prism_ui.page == PAGE_MACROS && mode >= ALGO_MACRO_1 && mode < ALGO_MOD_WHEEL) {
            prism_ui.algo_popup = 0;
        } else {
            prism_ui.algo_popup = (uint8_t)(mode + 1);
            prism_ui.algo_value = value;
            prism_ui.algo_at = plat_ms();
        }
        prism_ui.redraw = 1;
    }
}

static void settings_input(uint32_t pressed)
{
    int32_t select = plat_enc(EN_SELECT);
    int32_t position = plat_enc(EN_K1);
    int32_t edit = plat_enc(EN_K2);
    int32_t target = plat_enc(EN_PRESET);
    /* Settings owns the encoders so unused turns cannot spill into patch edits. */
    for (unsigned i = 0; i < NE; i++)
        if (i != EN_SELECT && i != EN_K1 && i != EN_K2 && i != EN_PRESET)
            plat_enc((int)i);

    if (pressed & ((1u << B_HOME) | (1u << B_GLO))) {
        sculpt_cancel();
        prism_ui.home_pending = prism_ui.save_pending = 0;
        if (prism_ui.ble_page)
            settings_bluetooth(0);
        else
            open_page(PAGE_MACROS);
        return;
    }
    if (prism_ui.ble_page) {
        if (position && !btdev_busy()) {
            if (controller.count)
                controller.pick = clamp(controller.pick + position, 0, controller.count - 1);
            prism_ui.status = 0;
            prism_ui.redraw = 1;
            say_settings();
        }
        if (pressed & (1u << B_SAVE)) {
            prism_ui.status = btdev_word(controller_save());
            prism_ui.redraw = 1;
            app_say("BT-MIDI CONNECT", prism_ui.status);
        }
        return;
    }
    if (prism_ui.global_at == SETTINGS_SCULPT) {
        sculpt_input(position, edit, target, pressed);
        return;
    }
    if (select)
        open_global((unsigned)((prism_ui.global_at + select % SETTINGS_COUNT + SETTINGS_COUNT) % SETTINGS_COUNT));

    const unsigned *rows;
    unsigned count = settings_rows(&rows);
    if (!count)
        return;
    if (position) {
        prism_ui.global_row = (uint8_t)clamp(prism_ui.global_row + clamp(position, -32, 32), 0, (int)count - 1);
        if (rows[prism_ui.global_row] != DEVICE_CLOCK_ROW)
            clock_choice = clock_saved;
        prism_ui.status = 0;
        prism_ui.redraw = 1;
        say_settings();
    }
    if (edit) {
        unsigned index = rows[prism_ui.global_row];
        if (index == DEVICE_CLOCK_ROW) {
            clock_choice = edit > 0;
            prism_ui.status = 0;
            prism_ui.redraw = 1;
            say_settings();
        } else if (index != PARAM_COUNT)
            change_param(index, edit, 1);
        else if (FM1B_BLE_CENTRAL && edit > 0) {
            settings_bluetooth(1);
            return;
        }
    }
    if (pressed & (1u << B_SAVE)) {
        int previous = clock_saved;
        int clock_row = rows[prism_ui.global_row] == DEVICE_CLOCK_ROW;
        if (clock_row)
            clock_saved = clock_choice;
        if (save_settings(0))
            clock_saved = previous;
        else if (clock_row && clock_saved != plat_cpu_396()) {
            prism_ui.status = "SAVED - RESTART";
            app_say(prism_ui.status, "");
        }
    }
}

static uint32_t glo_started;
static int glo_pending;

static struct {
    uint32_t pending, since, bending, blocked_keys, panic_at;
    int latched, popup;
} oct;

static int playing_key(void)
{
    if (prism_ui.keys)
        return 1;
    /* The audio interrupt owns the MIDI key list. Sustain alone does not count. */
    uint32_t lock = plat_lock();
    unsigned i = 0;
    while (i < midi_key_count && !midi_keys[i].down)
        i++;
    int held = i < midi_key_count;
    plat_unlock(lock);
    return held;
}

static void octave_input(uint32_t buttons, uint32_t *pressed, uint32_t *released, uint32_t now)
{
    const uint32_t up = 1u << B_OCTUP, both = up | (1u << B_OCTDN);
    uint32_t held = buttons & both;
    if (held == both && !oct.latched) {
        oct.pending = oct.bending = 0;
        oct.latched = oct.popup = 1;
        oct.panic_at = now;
        oct.blocked_keys |= prism_ui.keys;
        app_panic();
        prism_ui.keys = 0;
        prism_ui.redraw = 1;
        app_say("PANIC", "");
    }
    if (oct.latched) {
        *pressed &= ~both;
        *released &= ~both;
        oct.latched = held != 0;
        return;
    }
    if (oct.bending) {
        if (!playing_key() || !values[PARAM_GLOBAL_OCT_BEND] || !(held & oct.bending))
            oct_direction = 0;
        *released &= ~oct.bending;
        oct.bending &= held;
    }
    uint32_t tap = *pressed & both;
    *pressed &= ~both;
    if (tap) {
        if (tap == up)
            prism_ui.oct_fine = 0;
        if (values[PARAM_GLOBAL_OCT_BEND] && !(buttons & (1u << B_REC)) && playing_key()) {
            oct.bending = tap;
            oct_direction = tap == up ? 1 : -1;
        } else {
            oct.pending = tap;
            oct.since = now;
        }
    }
    /* Reserve the chord window before changing a bank or octave. */
    if (oct.pending && (now - oct.since >= 50u || (*released & oct.pending))) {
        *pressed |= oct.pending;
        oct.pending = 0;
    }
}

void app_input_only(void)
{
    uint32_t buttons = plat_buttons();
    uint32_t pressed = buttons & ~prism_ui.buttons;
    uint32_t released = prism_ui.buttons & ~buttons;
    prism_ui.buttons = buttons;
    const uint32_t rec = 1u << B_REC;
    uint32_t now = plat_ms();
    if ((pressed & ~rec) || prism_ui.save_menu || prism_ui.global_menu || prism_ui.preset_menu)
        cancel_panel_gestures();
#ifdef PLAT_HOST
    uint32_t keys = plat_keys();
#else
    touch_poll();
    uint32_t keys = touch_keys();
    unsigned max_pressure = 0;
    for (unsigned k = 0; k < NKEYS; k++) {
        unsigned reading = touch_pressure(k);
        if (reading > max_pressure)
            max_pressure = reading;
    }
    panel_pressure = max_pressure;
#endif
    const uint32_t pair = (1u << B_OCTDN) | (1u << B_OCTUP);
    if ((buttons & pair) == pair || oct.latched)
        oct.blocked_keys |= keys;
    oct.blocked_keys &= keys;
    if ((buttons & pair) != pair)
        panel_keys(keys & ~oct.blocked_keys);
    octave_input(buttons, &pressed, &released, now);
    if (oct.latched)
        goto indicators;
    const uint32_t glo = 1u << B_GLO;
    if (pressed & glo) {
        glo_started = now;
        glo_pending = 1;
    }
    if (glo_pending) {
        if (now - glo_started >= 450u) {
            glo_pending = 0;
            sculpt_cancel();
            open_global(SETTINGS_SCULPT);
        } else if (released & glo) {
            glo_pending = 0;
            if (prism_ui.global_menu)
                settings_input(glo);
            else
                open_global(SETTINGS_MIDI);
        }
        goto indicators;
    }
    if (prism_ui.save_menu) {
        save_editor_input(buttons, pressed, released);
        goto indicators;
    }
    if (prism_ui.global_menu) {
        settings_input(pressed);
        goto indicators;
    }
    home_button(buttons, pressed, released);
    if (pressed & (1u << B_PLAY)) {
        if (prism_ui.chord_active && (!chord_page() || prism_ui.preset_menu || prism_ui.save_menu)) {
            open_page(PAGE_CHORD);
        } else {
            uint32_t lock = plat_lock();
            for (unsigned key = 0; key < NKEYS; key++)
                release_key(key);
            prism_ui.chord_active ^= 1;
            prism_ui.keys = remote_keys = 0;
            memset(remote_ports, 0, sizeof remote_ports);
            sync_remote();
            prism_ui.chord_hold = 0;
            memset(&prism_ui.chord_gesture, 0, sizeof prism_ui.chord_gesture);
            memset(&prism_ui.chord_voicing, 0, sizeof prism_ui.chord_voicing);
            prism_ui.chord_root_key = NKEYS;
            memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
            prism_ui.strum_down = 0;
            plat_unlock(lock);
            open_page(prism_ui.chord_active ? PAGE_CHORD : PAGE_MACROS);
        }
    }
    if (pressed & (1u << B_ARP))
        next_bookmark(FIRST_ARP_SECTION, SECTION_COUNT - 1);
    if (pressed & rec) {
        prism_ui.rec_tap = !prism_ui.preset_menu && !(buttons & ~rec);
        prism_ui.rec_down_at = now;
        uint32_t lock = plat_lock();
        learn_target = last_learned = 0;
        plat_unlock(lock);
    }
    if (last_learned) {
        uint32_t lock = plat_lock();
        last_learned = 0;
        plat_unlock(lock);
        prism_ui.status = "CC LEARNED";
        app_say("MIDI LEARN", "CC LEARNED");
    }
    if (pressed & (1u << B_SEL))
        next_bookmark(FIRST_SEL_SECTION, LAST_SEL_SECTION);
    if (pressed & (1u << B_SEQ))
        next_bookmark(FIRST_SEQ_SECTION, LAST_SEQ_SECTION);
    if (pressed & (1u << B_ENV))
        next_bookmark(FIRST_ENV_SECTION, LAST_ENV_SECTION);
    if (pressed & (1u << B_LFO))
        next_bookmark(FIRST_LFO_SECTION, LAST_LFO_SECTION);
    if (pressed & (1u << B_FX))
        next_bookmark(FIRST_FX_SECTION, LAST_FX_SECTION);
    if (pressed & (1u << B_EDIT))
        next_bookmark(FIRST_MOD_SECTION, LAST_MOD_SECTION);
    for (unsigned i = 0; i < NE; i++) {
        int32_t turn = plat_enc((int)i);
        if (!turn)
            continue;
        prism_ui.rec_tap = prism_ui.rec_wait = 0;
        if (i == EN_PRESET) {
            browse_patches(turn);
        } else if (prism_ui.preset_menu) {
            open_page(prism_ui.page);
        } else if (i == EN_SELECT) {
            unsigned page = chord_page() ? prism_ui.page : select_page(turn);
            if (chord_page() && turn % 2)
                page = prism_ui.page == PAGE_CHORD ? PAGE_CHORD_SETUP : PAGE_CHORD;
            if (page != prism_ui.page)
                open_page(page);
        } else if (i == EN_ALGO) {
            turn_algorithm(turn);
        } else if (i >= EN_K1) {
            unsigned index = param_knobs[prism_ui.page][i - EN_K1];
            if (index == PARAM_COUNT || panel_hidden(index))
                continue;
            const plat_param_t *param = &param_defs[index];
            int fine = (buttons & (1u << B_OCTUP)) && !oct.bending;
            if (fine)
                prism_ui.oct_fine = 1;
            if ((buttons & (1u << B_REC)) && !is_destination(index)) {
                int side;
                unsigned width = pulse_width_control(index, &side);
                if (width != PARAM_COUNT)
                    index = width;
                uint32_t lock = plat_lock();
                if (fine) {
                    for (unsigned cc = 0; cc < 120; cc++) {
                        if (learned_cc[cc] == index + 1u) {
                            learned_cc[cc] = 0;
                            prism_ui.dirty = 1;
                        }
                    }
                    learn_target = 0;
                } else {
                    learn_target = (uint16_t)(index + 1u);
                }
                plat_unlock(lock);
                prism_ui.status = fine ? "CC CLEARED" : "MOVE MIDI CC";
                prism_ui.redraw = 1;
                app_say("MIDI LEARN", prism_ui.status);
                continue;
            }
            unsigned knob = i - EN_K1;
            uint32_t now = plat_ms(), elapsed = now - prism_ui.knob_at[knob];
            unsigned seen = prism_ui.knob_seen & (1u << knob);
            prism_ui.knob_at[knob] = now;
            prism_ui.knob_seen |= 1u << knob;
            int step = 1;
            if (values[PARAM_GLOBAL_ACCEL] && !fine && seen && !param->labels && !is_destination(index))
                step = elapsed <= 35u ? 4 : elapsed <= 90u ? 2 : 1;
            change_param(index, turn, step);
        }
    }
    if (prism_ui.preset_menu) {
        if (pressed & (1u << B_OCTDN))
            preset_bank_change(-1);
        if (pressed & (1u << B_OCTUP)) {
            prism_ui.oct_fine = 1;
            preset_bank_change(1);
        }
    } else {
        if (pressed & (1u << B_OCTDN))
            change_param(PARAM_OCTAVE, -1, 1);
        if ((released & (1u << B_OCTUP)) && !prism_ui.oct_fine)
            change_param(PARAM_OCTAVE, 1, 1);
    }
    if (released & rec) {
        if (prism_ui.rec_tap && now - prism_ui.rec_down_at <= REC_TAP_MS) {
            if (prism_ui.rec_wait && now - prism_ui.rec_up_at <= REC_DOUBLE_MS) {
                toggle_favorite();
                prism_ui.rec_wait = 0;
            } else {
                prism_ui.rec_wait = 1;
                prism_ui.rec_up_at = now;
            }
        } else {
            prism_ui.rec_wait = 0;
        }
        prism_ui.rec_tap = 0;
    }
    save_button(buttons, pressed, released);
indicators:;
    strum_input();
    unsigned glow = values[PARAM_GLOBAL_GLOW];
    if (glow != prism_ui.glow) {
        prism_ui.glow = (uint8_t)glow;
        plat_dim_ns(glow ? 500u + glow * 35u : 0);
    }
#ifndef PLAT_HOST
    touch_curve(values[PARAM_GLOBAL_VELOCITY]);
#endif
    uint32_t lit = buttons | (prism_ui.dirty ? 1u << B_SAVE : 0u), bright = prism_ui.keys;
    uint32_t dim = 0, medium = 0;
    if (values[PARAM_ARP_ON])
        lit |= 1u << B_ARP;
    if (prism_ui.chord_active)
        lit |= LED_PLAY_GREEN;
    if (prism_ui.page == PAGE_ARP_PATTERN ||
        (prism_ui.page >= PAGE_ARP_1_TO_4 && prism_ui.page <= PAGE_ARP_13_TO_16)) {
        unsigned length = arp_length();
        for (unsigned k = 0; k < length; k++)
            if (arp_action(k))
                dim |= 1u << k;
        if (arp.active && arp.count)
            bright |= 1u << ((arp.step + length - 1u) % length);
    } else if (prism_ui.chord_active) {
        unsigned root = prism_ui.chord_root_key;
        int root_note = root < NKEYS ? chord_root(root) : -1;
        for (unsigned k = 0; k < NKEYS; k++) {
            uint32_t bit = 1u << k;
            int button = chord_button_at(k);
            if (button >= 0) {
                bright &= ~bit;
                if (button == CHORD_HOLD ? prism_ui.chord_hold : (prism_ui.chord_voicing.buttons & (1u << button)))
                    bright |= bit;
                else
                    dim |= bit;
            } else {
                int pitch = chord_root(k);
                if (values[PARAM_CHORD_LIGHTS] && values[PARAM_CHORD_QUANT] &&
                    (pitch - values[PARAM_CHORD_KEY] - values[PARAM_GLOBAL_TRANSPOSE]) % 12 == 0)
                    dim |= bit;
                if (root_note >= 0 && (pitch - root_note) % 12 == 0)
                    medium |= bit;
            }
        }
    }
    int octave = values[PARAM_OCTAVE];
    uint32_t oct_button = 1u << (octave < 0 ? B_OCTDN : B_OCTUP);
    if (octave < -1 || octave > 1)
        lit |= oct_button;
    plat_lights(lit, bright, ~lit, dim & ~(bright | medium), glow != 0);
    plat_lights_mid(octave && !(oct_button & lit) ? oct_button : 0, medium & ~bright);
}

#include "parameter_page.h"
#include "preset_screen.h"
#include "save_screen.h"

static unsigned bank_rows(char rows[][22], unsigned count, unsigned bank, unsigned index)
{
    unsigned wrap_row = 0;
    const uint8_t *header = bank_data(bank);
    for (unsigned row = 0; row < count; row++) {
        unsigned slot = preset_wrap((int)index + (int)row - (int)(count / 2u));
        preset_label(rows[row], bank, slot, header);
        if (!slot)
            wrap_row = row;
    }
    return wrap_row;
}

static void draw_save(void)
{
    struct save_page page = {
        .bank = prism_ui.save_target / PATCH_SLOTS, .index = prism_ui.save_target % PATCH_SLOTS,
        .cpu = prism_ui.cpu, .battery = clamp(prism_ui.battery, 0, 3), .xrun = prism_ui.xrun_warning,
        .low_blink = prism_ui.battery == 0 && (plat_ms() / 500u) % 2u,
        .confirm = prism_ui.save_confirm, .cursor = prism_ui.save_character,
        .in_use = save_slot_in_use(), .status = prism_ui.status,
    };
    append_text(page.name, prism_ui.save_name);
    page.wrap_row = bank_rows(page.rows, SAVE_ROWS, page.bank, page.index);
    render_save_page(&page);
}

static void draw_presets(void)
{
    struct preset_page page = {
        .bank = prism_ui.preset_bank, .index = prism_ui.preset_cursor, .cpu = prism_ui.cpu,
        .battery = clamp(prism_ui.battery, 0, 3), .xrun = prism_ui.xrun_warning,
        .low_blink = prism_ui.battery == 0 && (plat_ms() / 500u) % 2u,
    };
    page.wrap_row = bank_rows(page.rows, PRESET_ROWS, page.bank, page.index);
    render_preset_page(&page);
}

static void page_counter(char *text, unsigned position, unsigned count)
{
    char *out = append_number(text, (int)position, 1);
    append_number(append_text(out, "/"), (int)count, 1);
}

#include "settings_screen.h"

static unsigned parameter_wave_icon(unsigned index, int value)
{
    switch (index) {
    case PARAM_OSC1_MODEL: case PARAM_OSC2_MODEL: case PARAM_OSC3_MODEL:
        return (unsigned)value + 1u;
    case PARAM_SUB_MODEL: return value ? 4u : 1u;
    case PARAM_SHAPE: case PARAM_LFO2_SHAPE: case PARAM_LFO3_SHAPE:
    case PARAM_LFO4_SHAPE: case PARAM_LFO5_SHAPE: case PARAM_LFO6_SHAPE: {
        static const uint8_t icons[] = {1, 2, 17, 3, 18, 19, 20, 21};
        return icons[value];
    }
    default: return 0;
    }
}

static void describe_envelope(struct panel_envelope *graph, unsigned page)
{
    static const uint16_t amp[] = {PARAM_ATTACK, PARAM_DECAY, PARAM_SUSTAIN, PARAM_RELEASE,
        PARAM_AMP_DELAY, PARAM_AMP_HOLD, 0, 0, PARAM_AMP_SLOPE_A, PARAM_AMP_SLOPE_D, PARAM_AMP_SLOPE_R, PARAM_AMP_LOOP};
    static const uint16_t env5[] = {PARAM_ENV5_ATTACK, PARAM_ENV5_DECAY, PARAM_ENV5_SUSTAIN, PARAM_ENV5_RELEASE,
        PARAM_ENV5_DELAY, PARAM_ENV5_HOLD, 0, 0, PARAM_ENV5_SLOPE_A, PARAM_ENV5_SLOPE_D, PARAM_ENV5_SLOPE_R, PARAM_ENV5_LOOP};
    const uint16_t *controls;
    switch (page) {
    case PAGE_AMP: case PAGE_AMP_TIME: case PAGE_AMP_CURVE: case PAGE_AMP_RESET:
        controls = amp; break;
    case PAGE_FILTER_ENV: case PAGE_FENV_TIME: case PAGE_FENV_CURVE: case PAGE_FENV_RESET:
        controls = aux_envelope[0]; break;
    case PAGE_ENV3: case PAGE_ENV3_TIME: case PAGE_ENV3_CURVE: case PAGE_ENV3_RESET:
        controls = aux_envelope[1]; break;
    case PAGE_ENV4: case PAGE_ENV4_TIME: case PAGE_ENV4_CURVE: case PAGE_ENV4_RESET:
        controls = aux_envelope[2]; break;
    case PAGE_ENV5: case PAGE_ENV5_TIME: case PAGE_ENV5_CURVE: case PAGE_ENV5_RESET: case PAGE_ENV5_GATE:
        controls = env5; break;
    case PAGE_LFO1_ENV: case PAGE_LFO2_ENV: case PAGE_LFO3_ENV: {
        const uint16_t *p = lfo_env[page == PAGE_LFO1_ENV ? 0u : page == PAGE_LFO2_ENV ? 1u : 2u];
        graph->type = 2;
        graph->sustain = 1.0f - 0.01f * (float)values[p[2]];
        graph->time[1] = 0.001f + 0.02f * (float)values[p[0]];
        graph->time[2] = 0.001f + 0.03f * (float)values[p[1]];
        graph->time[4] = (graph->time[1] + graph->time[2]) * 0.25f;
        return;
    }
    default: return;
    }

    int adsr[] = {values[controls[0]], values[controls[1]], values[controls[2]], values[controls[3]]};
    struct prism_envelope_control extra = {
        .delay = values[controls[4]], .hold = values[controls[5]],
        .slope = {values[controls[8]], values[controls[9]], values[controls[10]]},
        .loop = values[controls[11]],
    };
    struct prism_adsr rates = prism_contour_rates(adsr, &extra);
    graph->type = 1;
    graph->sustain = rates.sustain;
    graph->loop = rates.loop;
    graph->time[0] = rates.delay;
    graph->time[1] = 1.0f / rates.attack;
    graph->time[2] = rates.hold;
    graph->time[3] = 1.0f / rates.decay;
    graph->time[5] = 1.0f / rates.release;
    graph->time[4] = rates.loop ? 0.0f :
        (graph->time[1] + graph->time[3] + graph->time[5]) * 0.25f;
    memcpy(graph->slope, rates.slope, sizeof graph->slope);
}

static void shorten_envelope_control(struct panel_parameter *column, unsigned index)
{
    switch (index) {
    case PARAM_ATTACK: case PARAM_FENV_ATTACK: case PARAM_ENV3_ATTACK:
    case PARAM_ENV4_ATTACK: case PARAM_ENV5_ATTACK:
    case PARAM_LFO1_ATTACK: case PARAM_LFO2_ATTACK: case PARAM_LFO3_ATTACK:
        column->name = "ATK"; break;
    case PARAM_DECAY: case PARAM_FENV_DECAY: case PARAM_ENV3_DECAY:
    case PARAM_ENV4_DECAY: case PARAM_ENV5_DECAY:
    case PARAM_LFO1_DECAY: case PARAM_LFO2_DECAY: case PARAM_LFO3_DECAY:
        column->name = "DEC"; break;
    case PARAM_SUSTAIN: case PARAM_FENV_SUSTAIN: case PARAM_ENV3_SUSTAIN:
    case PARAM_ENV4_SUSTAIN: case PARAM_ENV5_SUSTAIN:
        column->name = "SUS"; break;
    case PARAM_AMP_RETRIG: case PARAM_FENV_RETRIG: case PARAM_ENV3_RETRIG:
    case PARAM_ENV4_RETRIG: case PARAM_ENV5_RETRIG:
        column->name = "RETRIG"; break;
    case PARAM_ENV5_KEY:
        column->name = "PRIO"; break;
    case PARAM_ENV5_TRIGGER: {
        static const char *const labels[] = {"EVERY", "FIRST", "LEGATO"};
        append_text(column->option, labels[values[index]]);
        break;
    }
    default: break;
    }
}

static void describe_parameter(struct panel_parameter *column, unsigned index)
{
    if (index == PARAM_COUNT)
        return;
    const plat_param_t *param = &param_defs[index];
    int value = values[index];
    column->name = panel_param_name(index);
    column->wave = (uint8_t)parameter_wave_icon(index, value);
    int side;
    unsigned width = pulse_width_control(index, &side);
    if (panel_hidden(index)) {
        column->type = PANEL_DISABLED;
        append_text(column->value, "-");
    } else if (width != PARAM_COUNT && side) {
        column->type = PANEL_PERCENT;
        column->segments = (uint8_t)((pulse_width_amount(width, side) * BAR_SEGMENTS + 22) / 45);
        param_text(index, column->value);
    } else if (param->labels || is_destination(index)) {
        column->type = PANEL_ENUM;
        int selected = is_destination(index) ? target_index(value) : -1;
        if (selected >= 0) {
            const plat_param_t *target = &param_defs[selected];
            column->option_group = param_pages[target->group];
            column->option_name = target->name;
        } else {
            param_text(index, column->option);
        }
        unsigned position = (unsigned)(value - param->min) + 1u;
        unsigned count = (unsigned)(param->max - param->min) + 1u;
        int model = filter_page_model(index);
        if (index == PARAM_REVERB_MODEL) {
            position = value ? (unsigned)value : PRISM_REVERB_HALL;
            count = (unsigned)param->max;
        } else if (model >= 0) {
            count = 1;
            for (int i = 1; i <= param->max; i++)
                count += prism_filter_mode(model, i) == i;
            unsigned mode = (unsigned)prism_filter_mode(model, value);
            position = 1;
            for (unsigned i = 1; i <= mode; i++)
                position += prism_filter_mode(model, (int)i) == (int)i;
        } else if (is_destination(index)) {
            count = sizeof mod_targets / sizeof *mod_targets + 1u;
            int target = target_index(value);
            position = 1;
            if (target >= 0)
                for (unsigned i = 0; i + 1 < count; i++)
                    if (mod_targets[i] == (unsigned)target) {
                        position = i + 2;
                        break;
                    }
        }
        page_counter(column->value, position, count);
    } else {
        column->type = panel_text_equal(param->unit, "%") ? PANEL_PERCENT : PANEL_NUMBER;
        param_text(index, column->value);
        int range = param->max - param->min;
        column->segments = range ? (uint8_t)(((value - param->min) * BAR_SEGMENTS + range / 2) / range) : 0;
    }
}

static void draw_live_parameters(void)
{
    struct parameter_page page = {.title = current_page_title(), .cpu = prism_ui.cpu,
        .battery = clamp(prism_ui.battery, 0, 3), .xrun = prism_ui.xrun_warning,
        .low_blink = prism_ui.battery == 0 && (plat_ms() / 500u) % 2u};
    unsigned position;
    unsigned group = find_section(&position);
    unsigned count = 1;
    if (chord_page()) {
        count = 2;
        position = prism_ui.page == PAGE_CHORD_SETUP;
    } else if (group < SECTION_COUNT) {
        count = page_sections[group].count;
        page_counter(page.global, global_index(group, position) + 1u, global_count());
        page.star = favorite_slot(prism_ui.page) < FAVORITE_LIMIT;
    } else {
        unsigned section = find_page(macro_sections, MACRO_SECTION_COUNT, &position);
        if (section < MACRO_SECTION_COUNT)
            count = macro_sections[section].count;
    }
    page_counter(page.local, position + 1u, count);
    if (selected_slot < 0)
        append_text(page.patch, "INIT");
    else {
        page.patch[0] = (char)('A' + (unsigned)selected_slot / PATCH_SLOTS);
        char *out = append_number(page.patch + 1, (int)((unsigned)selected_slot % PATCH_SLOTS), 3);
        append_text(append_text(out, ":"), selected_name);
    }
    describe_envelope(&page.envelope, prism_ui.page);
    for (unsigned i = 0; i < 4; i++) {
        unsigned index = param_knobs[prism_ui.page][i];
        describe_parameter(&page.columns[i], index);
        if (page.envelope.type)
            shorten_envelope_control(&page.columns[i], index);
    }

    if (prism_ui.status)
        append_text(page.footer, prism_ui.status);
    else if (prism_ui.page >= PAGE_VOICE && prism_ui.page <= PAGE_DRIFT) {
        char *out = append_number(append_text(page.footer, "VOICES "), (int)effective_voices, 1);
        out = append_number(append_text(out, "/"), values[PARAM_POLY], 1);
        append_text(append_text(out, "  "), limit_reason);
    } else if (chord_page())
        chord_label(page.footer, prism_ui.chord_voicing);
    page.popup = prism_ui.algo_popup;
    page.popup_value = prism_ui.algo_value;
    render_parameter_page(&page);
}

static void draw_page(void)
{
    if (prism_ui.save_menu) {
        parameter_page_visible = preset_page_visible = 0;
        draw_save();
        return;
    }
    save_page_visible = 0;
    if (prism_ui.preset_menu) {
        parameter_page_visible = 0;
        draw_presets();
        return;
    }
    preset_page_visible = 0;
    if (prism_ui.global_menu) {
        parameter_page_visible = 0;
        draw_settings();
    } else {
        settings_visible = 0;
        draw_live_parameters();
    }
}

void app_ui_init(void)
{
    memset(&oct, 0, sizeof oct);
    oct_direction = 0;
    glo_pending = 0;
    parameter_page_visible = preset_page_visible = save_page_visible = settings_visible = 0;
    prism_ui.page = PAGE_MACROS;
    prism_ui.battery = -1;
    prism_ui.redraw = 1;
}

static void update_xrun_warning(uint32_t now, uint32_t count)
{
    if (count != prism_ui.xruns) {
        if (count > prism_ui.xruns) {
            prism_ui.xrun_at = now;
            prism_ui.xrun_warning = 1;
        }
        prism_ui.xruns = count;
        prism_ui.redraw = 1;
    }
    if (prism_ui.xrun_warning && now - prism_ui.xrun_at >= 3000u) {
        prism_ui.xrun_warning = 0;
        prism_ui.redraw = 1;
    }
}

#ifdef PLAT_HOST
static unsigned test_xruns;
#endif

void app_frame(void)
{
    app_input_only();
    unsigned xruns = plat_xruns();
#ifdef PLAT_HOST
    xruns += test_xruns;
#endif
    update_xrun_warning(plat_ms(), xruns);
    if (prism_ui.algo_popup && plat_ms() - prism_ui.algo_at >= ALGO_POPUP_MS) {
        prism_ui.algo_popup = 0;
        prism_ui.redraw = 1;
    }
#ifdef PRISM_BENCH
    bench_frame();
#endif
    controller_frame(prism_ui.ble_page);
    int event;
    while ((event = btdev_event()) != BTDEV_NONE) {
        if (prism_ui.ble_page) {
            prism_ui.status = btdev_word(event);
            app_say("BT-MIDI CONNECT", prism_ui.status);
            prism_ui.redraw = 1;
        }
    }
    if (prism_ui.ble_page) {
        int count = controller.count;
        int status = plat_ble_device();
        int code = plat_ble_passkey();
        if (prism_ui.ble_count != count || prism_ui.ble_status != status || prism_ui.ble_code != code) {
            prism_ui.ble_count = count;
            prism_ui.ble_status = status;
            prism_ui.redraw = 1;
            if (prism_ui.ble_code != code) {
                prism_ui.ble_code = code;
                if (code >= 0)
                    say_settings();
            }
        }
    }
    if (plat_ms() - prism_ui.meter_at >= 500u) {
        prism_ui.meter_at = plat_ms();
        prism_ui.cpu = plat_cpu_pct();
        prism_ui.battery = plat_battery();
        prism_ui.redraw = 1;
    }
    if (ann_on() && ann_where())
        say_page();
    ann_tick(plat_ms());
    if (oct.popup && plat_ms() - oct.panic_at >= 650u) {
        oct.popup = 0;
        prism_ui.redraw = 1;
    }
    if (prism_ui.redraw) {
        prism_ui.redraw = 0;
        draw_page();
        if (oct.popup) {
            panel_region(24, 82, 192, 76, 0);
            draw_panel_modal(24, 82, 192, 76, 0, RGB(255,255,255));
            panel_text(&tiny24, "PANIC", 120, 126, 170, PANEL_CENTER, 0, RGB(255,255,255));
            panel_flush();
            parameter_page_visible = preset_page_visible = save_page_visible = settings_visible = 0;
        }
    }
}

#ifdef PLAT_HOST
static void print_performance(const char *line)
{
    puts(line);
}

static void draw_panel_fixture(unsigned fixture)
{
    struct parameter_page page = {
        .title = "COMP DYNAMICS", .patch = "B042:StrottingBass", .global = "112/120", .local = "2/2",
        .battery = 2, .cpu = 34, .columns = {
            {.name = "Attack", .value = "20%", .type = PANEL_PERCENT, .segments = 2},
            {.name = "Release", .value = "87%", .type = PANEL_PERCENT, .segments = 10},
            {.name = "Knee", .value = "66%", .type = PANEL_PERCENT, .segments = 8},
            {.name = "Model", .value = "2/6", .option = "Example 2", .type = PANEL_ENUM},
        }
    };
    if (fixture == 1) {
        page.title = "OSC 1";
        append_text(page.local, "1/3");
        const struct panel_parameter params[] = {
            {.name = "Level", .value = "100%", .type = PANEL_PERCENT, .segments = 12},
            {.name = "Detune", .value = "50%", .type = PANEL_PERCENT, .segments = 6},
            {.name = "Feedback", .value = "0%", .type = PANEL_PERCENT},
            {.name = "Mix", .value = "73%", .type = PANEL_PERCENT, .segments = 9},
        };
        memcpy(page.columns, params, sizeof params);
    } else if (fixture == 2 || fixture >= 5) {
        page.title = "OSC 1 MODELS";
        append_text(page.local, "2/3");
        page.battery = 3;
        const struct panel_parameter params[] = {
            {.name = "Wave", .value = "10/12", .option = "Sine", .type = PANEL_ENUM},
            {.name = "Ratio", .value = "3/5", .option = "x2", .type = PANEL_ENUM},
            {.name = "Mode", .value = "2/4", .option = "Linear", .type = PANEL_ENUM},
            {.name = "Model", .value = "6/6", .option = "Example 6", .type = PANEL_ENUM},
        };
        memcpy(page.columns, params, sizeof params);
        if (fixture >= 5) {
            append_text(page.columns[0].value, "9/12");
            append_text(page.columns[0].option, "Triangle");
            append_text(page.global, "113/120");
            append_text(page.patch, "INIT");
            append_text(page.local, "3/3");
            page.cpu = 9;
            page.battery = 0;
            page.low_blink = page.xrun = 1;
            if (fixture == 6)
                parameter_page_visible = 0;
        }
    } else if (fixture == 3 || fixture == 4) {
        append_text(page.columns[0].value, "28%");
        page.columns[0].segments = 3;
        if (fixture == 4)
            parameter_page_visible = 0;
    }
    render_parameter_page(&page);
}

int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "pitch_wheel")) {
        *got = (int)bend;
    } else if (!strcmp(what, "oct_bend")) {
        *got = (int)(oct_position * 1000.0f);
    } else if (!strcmp(what, "oct_moving")) {
        *got = oct_position != 0 && oct_position < 1 && oct_position > -1;
    } else if (!strcmp(what, "octave")) {
        *got = values[PARAM_OCTAVE];
    } else if (!strcmp(what, "inject_xrun")) {
        ++test_xruns;
        update_xrun_warning(plat_ms(), plat_xruns() + test_xruns);
        *got = 1;
    } else if (!strcmp(what, "xrun_warning")) {
        *got = prism_ui.xrun_warning;
    } else if (!strcmp(what, "xrun_count")) {
        *got = (int)prism_ui.xruns;
    } else if (!strncmp(what, "panel_fixture.", 14) && what[14] >= '0' && what[14] <= '6' && !what[15]) {
        draw_panel_fixture((unsigned)(what[14] - '0'));
        *got = 1;
    } else if (!strcmp(what, "preset_fixture") || !strcmp(what, "preset_fixture_full")) {
        prism_ui.cpu = 24;
        prism_ui.battery = 3;
        prism_ui.xruns = 0;
        if (!strcmp(what, "preset_fixture_full"))
            preset_page_visible = 0;
        draw_page();
        *got = prism_ui.preset_menu;
    } else if (!strcmp(what, "save_fixture") || !strcmp(what, "save_fixture_full")) {
        prism_ui.cpu = 24;
        prism_ui.battery = 3;
        prism_ui.xruns = 0;
        if (!strcmp(what, "save_fixture_full"))
            save_page_visible = 0;
        draw_page();
        *got = prism_ui.save_menu;
    } else if (!strcmp(what, "save_confirm")) {
        *got = prism_ui.save_menu && prism_ui.save_confirm;
    } else if (!strcmp(what, "save_target")) {
        *got = prism_ui.save_menu ? (int)prism_ui.save_target : -1;
    } else if (!strcmp(what, "deadline_misses")) {
        *got = (int)test_deadline_misses;
    } else if (!strcmp(what, "late_at_seven") || !strcmp(what, "late_at_eight")) {
        test_late_copies = !strcmp(what, "late_at_seven") ? 7u : 8u;
        *got = 1;
    } else if (!strcmp(what, "worker_fail_once")) {
        fail_worker_once = 1;
        *got = 1;
    } else if (!strcmp(what, "worker_replays")) {
        *got = (int)worker_replays;
    } else if (!strncmp(what, "overlap_fail_", 13) && what[13] >= '1' &&
               what[13] <= '0' + APP_BLOCK / 64) {
        overlap_fail_chunk = (unsigned)(what[13] - '0');
        *got = 1;
    } else if (!strcmp(what, "overlap_replays")) {
        *got = (int)overlap_replays;
#if PRISM_PERF_PHASER_SPLIT
    } else if (!strcmp(what, "output_fail_once")) {
        fail_output_once = 1;
        *got = 1;
    } else if (!strcmp(what, "output_replays")) {
        *got = (int)output_replays;
#endif
    } else if (!strcmp(what, "profile_single")) {
        plat_cpu2_set(0);
        *got = !plat_cpu2_on();
    } else if (!strcmp(what, "profile_start")) {
        perf_test = 1;
        profile_reset();
        *got = 1;
    } else if (!strcmp(what, "profile_end")) {
        perf_report(print_performance);
        *got = perf_blocks != 0;
        perf_test = 0;
    } else if (!strcmp(what, "voices")) {
        *got = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            *got += synth.voice[i].stage != PRISM_IDLE && synth.voice[i].stage != PRISM_RELEASE;
    } else if (!strcmp(what, "effective"))
        *got = (int)effective_voices;
    else if (!strcmp(what, "preset_bank"))
        *got = prism_ui.preset_menu ? prism_ui.preset_bank : -1;
    else if (!strcmp(what, "patch_slot"))
        *got = selected_slot;
    else if (!strcmp(what, "fx_mask"))
        *got = (int)active_fx.mask;
    else if (!strcmp(what, "delay_ms"))
        *got = (int)(active_fx.delay_time / 11.025f + 0.5f);
    else if (!strcmp(what, "mod_routes"))
        *got = (int)modulation_count;
    else if (!strcmp(what, "mod_cutoff"))
        *got = (int)(active_params.filter[0].position * 100.0f + 0.5f);
    else if (!strcmp(what, "learned"))
        *got = learned_cc[74] ? param_defs[learned_cc[74] - 1u].id : 0;
    else if (!strcmp(what, "global_page")) {
        unsigned position;
        unsigned group = find_section(&position);
        *got = prism_ui.global_menu || prism_ui.save_menu || prism_ui.preset_menu || group == SECTION_COUNT ? 0 : (int)global_index(group, position) + 1;
    } else if (!strcmp(what, "page"))
        *got = (int)prism_ui.page + 1;
    else if (!strcmp(what, "algo_popup"))
        *got = prism_ui.algo_popup;
    else if (!strcmp(what, "favorite_count"))
        *got = (int)favorite_count();
    else if (!strcmp(what, "clock_request"))
        *got = app_cpu_396();
    else if (!strcmp(what, "settings_row"))
        *got = prism_ui.global_menu ? prism_ui.global_row : -1;
    else if (!strcmp(what, "global_menu"))
        *got = prism_ui.global_menu ? prism_ui.global_at + 1 : 0;
    else if (!strcmp(what, "chord_mode"))
        *got = prism_ui.chord_active;
    else if (!strcmp(what, "chord_hold"))
        *got = prism_ui.chord_hold;
    else if (!strcmp(what, "chord_root"))
        *got = prism_ui.chord_root_key == NKEYS ? -1 : chord_root(prism_ui.chord_root_key);
    else if (!strcmp(what, "chord_buttons"))
        *got = prism_ui.chord_voicing.buttons;
    else if (!strcmp(what, "chord_velocity"))
        *got = prism_ui.chord_root_key == NKEYS ? 0 : prism_ui.root_velocity[prism_ui.chord_root_key];
    else if (!strcmp(what, "chord_notes"))
        *got = prism_ui.chord_root_key == NKEYS ? 0 : prism_ui.key_count[prism_ui.chord_root_key];
    else if (!strcmp(what, "strum_started") || !strcmp(what, "strum_pitch")) {
        unsigned key = prism_ui.chord_root_key;
        unsigned count = key >= NKEYS ? 0 : prism_ui.strum_key == key + 1u ?
            prism_ui.strum_started : prism_ui.key_count[key];
        *got = !strcmp(what, "strum_started") ? (int)count :
            count ? prism_ui.key_notes[key][count - 1u] : -1;
    } else if (!strcmp(what, "chord_intervals")) {
        *got = 0;
        unsigned key = prism_ui.chord_root_key;
        if (key < NKEYS)
            for (unsigned k = 0; k < prism_ui.key_count[key]; k++) {
                int interval = prism_ui.key_notes[key][k] - chord_root(key);
                if (interval >= 0 && interval < 24)
                    *got |= 1 << interval;
            }
    } else if (!strcmp(what, "arp_step"))
        *got = arp.step;
    else if (!strcmp(what, "arp_notes"))
        *got = arp.sounding;
    else if (!strcmp(what, "arp_gliding")) {
        *got = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            const struct prism_voice *v = &synth.voice[i];
            if (v->source == ARP_SOURCE && v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE &&
                v->glide_elapsed < v->glide_total)
                *got = 1;
        }
    } else if (!strcmp(what, "arp_profile")) {
        printf("M7 arp scheduler peak: %u ticks at 24 MHz (%u input notes)\n",
            (unsigned)arp_peak_ticks, (unsigned)arp.count);
        *got = arp_peak_ticks > 0;
    } else if (!strcmp(what, "arp_pitch"))
        *got = arp.sounding ? arp.notes[0] : -1;
    else if (!strcmp(what, "ble_page"))
        *got = prism_ui.ble_page;
    else if (!strcmp(what, "dirty"))
        *got = prism_ui.dirty;
    else
        return 0;
    return 1;
}
#endif
