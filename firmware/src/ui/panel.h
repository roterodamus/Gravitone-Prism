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

static int panel_hidden(unsigned index)
{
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
    if (is_destination(index)) {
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

enum { GLO_PANEL, GLO_MIDI, GLO_CPU, GLO_ABOUT, GLO_PERFORMANCE, GLO_BT };
static const char *const global_names[] = {"GLOBAL", "GLOBAL MIDI", "CPU", "ABOUT", "PERFORMANCE", "BT MIDI"};

static int chord_page(void)
{
    return prism_ui.page == PAGE_CHORD || prism_ui.page == PAGE_CHORD_SETUP;
}

static void say_page(void)
{
    if (prism_ui.save_menu) {
        app_say("SAVE PATCH", "BANK SLOT POSITION CHARACTER");
        return;
    }
    if (prism_ui.preset_menu) {
        say_presets();
        return;
    }
    if (prism_ui.ble_page) {
        char title[32];
        btdev_title(title);
        app_say("BT MIDI", title);
        return;
    }
    if (prism_ui.global_menu && prism_ui.global_at == GLO_CPU) {
        char text[80];
        char *out = append_number(text, (int)prism_ui.cpu, 1);
        out = append_text(out, " PERCENT, XRUNS ");
        out = append_number(out, (int)prism_ui.xruns, 1);
        out = append_number(append_text(out, ", EFFECTIVE VOICES "), (int)effective_voices, 1);
        out = append_number(append_text(out, " OF "), values[PARAM_POLY], 1);
        append_text(append_text(out, ", "), limit_reason);
        app_say("CPU", text);
        return;
    }
    if (prism_ui.global_menu && prism_ui.global_at == GLO_ABOUT) {
        app_say(APP_NAME " " APP_VERSION, "USB INSTALLER FOR RECOVERY");
        return;
    }
    char text[80] = "";
    char *out = text;
    for (unsigned i = 0; i < 4; i++) {
        char value[16];
        unsigned index = param_knobs[prism_ui.page][i];
        if (index == PARAM_COUNT || panel_hidden(index))
            continue;
        param_text(index, value);
        const char *name = param_defs[index].name;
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
    app_say(param_pages[prism_ui.page], text);
}

static void release_key(unsigned key)
{
    int source = PANEL_SOURCE - (int)key;
    for (unsigned k = 0; k < prism_ui.key_count[key]; k++) {
        unsigned note = prism_ui.key_notes[key][k];
        play_note((int)note, source, 0);
        if (prism_ui.key_echo[key])
            send_note(note, 0);
    }
    prism_ui.key_count[key] = 0;
}

static void play_key(unsigned key, unsigned velocity)
{
    int source = PANEL_SOURCE - (int)key;
    uint8_t *notes = prism_ui.key_notes[key];
    unsigned count = 1;
    if (prism_ui.chord_active)
        count = chord_notes(chord_root(key), prism_ui.chord_voicing, notes);
    else
        notes[0] = (uint8_t)clamp(53 + (int)key + 12 * values[PARAM_OCTAVE] + values[PARAM_GLOBAL_TRANSPOSE], 0, 127);
    prism_ui.key_count[key] = (uint8_t)count;
    prism_ui.key_echo[key] = !values[PARAM_ARP_ON];
    for (unsigned k = 0; k < count; k++) {
        play_note(notes[k], source, velocity);
        if (prism_ui.key_echo[key])
            send_note(notes[k], velocity);
        if (!prism_ui.chord_active || arp.active)
            continue;
        int previous = prism_ui.previous_chord[k];
        if (previous >= 0 && values[PARAM_CHORD_GLIDE])
            for (unsigned voice = 0; voice < effective_voices; voice++) {
                struct prism_voice *v = &synth.voice[voice];
                if (v->source == source && v->note == notes[k] && v->stage != PRISM_IDLE && v->stage != PRISM_RELEASE) {
                    v->pitch_note = v->glide_start = (float)previous;
                    v->glide_elapsed = 0;
                    v->glide_total = (unsigned)values[PARAM_CHORD_GLIDE] * PRISM_RATE / 1000u;
                }
            }
        prism_ui.previous_chord[k] = (int8_t)notes[k];
    }
    if (prism_ui.chord_active)
        for (unsigned k = count; k < CHORD_TONES; k++)
            prism_ui.previous_chord[k] = -1;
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

static void chord_keys(uint32_t keys, uint32_t changed)
{
    unsigned layout = values[PARAM_CHORD_LAYOUT], lock_mode = values[PARAM_CHORD_LOCK];
    if (prism_ui.chord_layout != layout) {
        prism_ui.chord_layout = (uint8_t)layout;
        prism_ui.chord_hold = 0;
        memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
        memset(prism_ui.previous_chord, -1, sizeof prism_ui.previous_chord);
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
            prism_ui.root_velocity[k] = (uint8_t)panel_velocity(k);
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

static void panel_keys(uint32_t keys)
{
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

static void open_page(unsigned page)
{
    prism_ui.save_menu = prism_ui.preset_menu = 0;
    prism_ui.ble_page = prism_ui.global_menu = 0;
    btdev_page(0);
    prism_ui.page = page;
    prism_ui.status = 0;
    prism_ui.knob_seen = 0;
    prism_ui.redraw = 1;
    say_page();
}

static void open_global(unsigned at)
{
    prism_ui.save_menu = prism_ui.preset_menu = 0;
    prism_ui.global_menu = 1;
    prism_ui.global_at = (uint8_t)at;
    prism_ui.ble_page = at == GLO_BT;
    prism_ui.knob_seen = 0;
    prism_ui.page = at == GLO_MIDI ? PAGE_GLOBAL_MIDI : at == GLO_PERFORMANCE ? PAGE_PERFORMANCE : PAGE_GLOBAL;
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    btdev_page(prism_ui.ble_page);
    say_page();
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
    {2, {PAGE_SUB, PAGE_OSC_WIDTH}},
    {3, {PAGE_NOISE, PAGE_RING, PAGE_RING_MOD}},
    {4, {PAGE_VOICE, PAGE_VOICE_LIMIT, PAGE_GLIDE, PAGE_DRIFT}},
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
    {1, {PAGE_REVERB}},
    {2, {PAGE_COMPRESSOR, PAGE_COMP_DYNAMICS}},
    {1, {PAGE_MOD_CLOCK}},
    {3, {PAGE_ARP, PAGE_ARP_CLOCK, PAGE_ARP_SETUP}},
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

/* Each list starts with INIT and then shows the occupied slots in that bank. */
static unsigned preset_list(unsigned bank, uint8_t *slots)
{
    const uint8_t *data = bank_data(bank);
    unsigned count = 0;
    if (data)
        for (unsigned i = 0; i < PATCH_SLOTS; i++)
            if (slot_length(data, i))
                slots[count++] = (uint8_t)i;
    return count;
}

static void preset_label(char *out, unsigned bank, int slot)
{
    if (slot < 0) {
        append_text(out, "INIT");
        return;
    }
    *out++ = (char)('A' + bank);
    out = append_number(out, slot + 1, 3);
    out = append_text(out, " ");
    const uint8_t *bank_header = bank_data(bank);
    const uint8_t *patch = bank_header ? slot_data(bank_header, (unsigned)slot) : 0;
    unsigned length = bank_header ? slot_length(bank_header, (unsigned)slot) : 0;
    if (!patch || length < PATCH_HEADER || !patch[8]) {
        append_text(out, "PATCH");
        return;
    }
    for (unsigned i = 0; i < 16 && patch[8+i]; i++)
        *out++ = (char)patch[8+i];
    *out = 0;
}

static void say_presets(void)
{
    uint8_t slots[PATCH_SLOTS];
    char text[24];
    unsigned count = preset_list(prism_ui.preset_bank, slots);
    unsigned cursor = prism_ui.preset_cursor;
    preset_label(text, prism_ui.preset_bank, cursor && cursor <= count ? slots[cursor-1u] : -1);
    app_say("PRESETS", text);
}

static void preset_choose(unsigned position, const uint8_t *slots)
{
    prism_ui.preset_cursor = position;
    if (position)
        patch_select((int)(prism_ui.preset_bank * PATCH_SLOTS + slots[position-1u]));
    else
        patch_apply(-1, 0, 0);
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    say_presets();
}

static void browse_patches(int32_t turn)
{
    uint8_t slots[PATCH_SLOTS];
    if (!prism_ui.preset_menu) {
        prism_ui.preset_menu = 1;
        prism_ui.status = 0;
        prism_ui.redraw = 1;
        prism_ui.preset_cursor = 0;
        if (selected_slot >= 0)
            prism_ui.preset_bank = (uint8_t)((unsigned)selected_slot / PATCH_SLOTS);
        unsigned count = preset_list(prism_ui.preset_bank, slots);
        for (unsigned i = 0; selected_slot >= 0 && i < count; i++)
            if (slots[i] == (unsigned)selected_slot % PATCH_SLOTS)
                prism_ui.preset_cursor = i + 1;
        say_presets();
        return;
    }
    unsigned count = preset_list(prism_ui.preset_bank, slots);
    unsigned next = (unsigned)clamp((int)prism_ui.preset_cursor + clamp(turn, -128, 128), 0, (int)count);
    if (next != prism_ui.preset_cursor)
        preset_choose(next, slots);
}

static void preset_bank_change(int step)
{
    int bank = clamp((int)prism_ui.preset_bank + step, 0, NBANKS - 1);
    if (bank == prism_ui.preset_bank)
        return;
    prism_ui.preset_bank = (uint8_t)bank;
    uint8_t slots[PATCH_SLOTS];
    unsigned count = preset_list((unsigned)bank, slots);
    unsigned position = count ? 1u : 0u;
    for (unsigned i = 0; selected_slot >= 0 && i < count; i++)
        if (slots[i] == (unsigned)selected_slot % PATCH_SLOTS)
            position = i + 1u;
    preset_choose(position, slots);
}

static void enter_save(void)
{
    prism_ui.preset_menu = 0;
    prism_ui.save_menu = 1;
    prism_ui.save_target = selected_slot < 0 ? prism_ui.preset_bank * PATCH_SLOTS : (unsigned)selected_slot;
    prism_ui.save_character = 0;
    static const char fallback[] = "PATCH";
    const char *name = !memcmp(selected_name, "INIT", 5) ? fallback : selected_name;
    memset(prism_ui.save_name, ' ', 16);
    memcpy(prism_ui.save_name, name, prism_text_length(name));
    prism_ui.save_name[16] = 0;
    prism_ui.redraw = 1;
    app_say("SAVE PATCH", "BANK SLOT POSITION CHARACTER");
}

static void edit_save(unsigned knob, int32_t turn)
{
    unsigned bank = prism_ui.save_target / PATCH_SLOTS;
    unsigned slot = prism_ui.save_target % PATCH_SLOTS;
    int step = clamp(turn, -128, 128);
    if (knob == 0)
        bank = (unsigned)clamp((int)bank + step, 0, NBANKS - 1);
    else if (knob == 1)
        slot = (unsigned)clamp((int)slot + step, 0, PATCH_SLOTS - 1);
    else if (knob == 2)
        prism_ui.save_character = (uint8_t)clamp((int)prism_ui.save_character + step, 0, 15);
    else {
        char *ch = prism_ui.save_name + prism_ui.save_character;
        *ch = (char)clamp((int)*ch + step, 32, 126);
    }
    prism_ui.save_target = bank * PATCH_SLOTS + slot;
    prism_ui.redraw = 1;
}

static void save_button(uint32_t buttons, uint32_t pressed, uint32_t released)
{
    if (prism_ui.ble_page) {
        prism_ui.save_pending = 0;
        if (pressed & (1u << B_SAVE)) {
            prism_ui.status = btdev_word(btdev_save());
            prism_ui.redraw = 1;
            app_say("BT MIDI", prism_ui.status);
        }
        return;
    }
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
        int previous_slot = selected_slot;
        char previous_name[17];
        memcpy(previous_name, selected_name, sizeof previous_name);
        if (prism_ui.save_menu) {
            selected_slot = (int)prism_ui.save_target;
            memcpy(selected_name, prism_ui.save_name, 17);
            for (int i = 15; i >= 0 && selected_name[i] == ' '; i--)
                selected_name[i] = 0;
            prism_ui.save_menu = 0;
        }
        if (save_settings() == -1) {
            selected_slot = previous_slot;
            memcpy(selected_name, previous_name, sizeof selected_name);
        }
    }
}

static void change_param(unsigned index, int32_t turn, int step)
{
    char value[16];
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    int value_at = values[index];
    if (is_destination(index)) {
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
    } else {
        value_at += step * clamp(turn, -32768, 32767);
    }
    app_param_set(index, value_at);
    param_text(index, value);
    app_say(param_defs[index].name, value);
}

void app_input_only(void)
{
    uint32_t buttons = plat_buttons();
    uint32_t pressed = buttons & ~prism_ui.buttons;
    uint32_t released = prism_ui.buttons & ~buttons;
    prism_ui.buttons = buttons;
#ifdef PLAT_HOST
    panel_keys(plat_keys());
#else
    touch_poll();
    panel_keys(touch_keys());
    unsigned max_pressure = 0;
    for (unsigned k = 0; k < NKEYS; k++) {
        unsigned reading = touch_pressure(k);
        if (reading > max_pressure)
            max_pressure = reading;
    }
    panel_pressure = max_pressure;
#endif
    home_button(buttons, pressed, released);
    if (pressed & (1u << B_GLO)) {
        if (prism_ui.ble_page)
            open_global(GLO_PANEL);
        else if (prism_ui.global_menu && !prism_ui.preset_menu && !prism_ui.save_menu)
            open_page(PAGE_MACROS);
        else
            open_global(GLO_PANEL);
    }
    if (pressed & (1u << B_PLAY)) {
        if (prism_ui.chord_active && (!chord_page() || prism_ui.preset_menu || prism_ui.save_menu)) {
            open_page(PAGE_CHORD);
        } else {
            uint32_t lock = plat_lock();
            for (unsigned key = 0; key < NKEYS; key++)
                release_key(key);
            prism_ui.chord_active ^= 1;
            prism_ui.chord_hold = 0;
            memset(&prism_ui.chord_gesture, 0, sizeof prism_ui.chord_gesture);
            memset(&prism_ui.chord_voicing, 0, sizeof prism_ui.chord_voicing);
            prism_ui.chord_root_key = NKEYS;
            memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
            memset(prism_ui.previous_chord, -1, sizeof prism_ui.previous_chord);
            plat_unlock(lock);
            open_page(prism_ui.chord_active ? PAGE_CHORD : PAGE_MACROS);
        }
    }
    if (pressed & (1u << B_ARP))
        next_bookmark(FIRST_ARP_SECTION, SECTION_COUNT - 1);
    if (pressed & (1u << B_REC)) {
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
    if (pressed & (1u << B_OCTUP))
        prism_ui.oct_fine = 0;
    for (unsigned i = 0; i < NE; i++) {
        int32_t turn = plat_enc((int)i);
        if (!turn)
            continue;
        if (prism_ui.save_menu) {
            if (i >= EN_K1)
                edit_save(i - EN_K1, turn);
        } else if (!prism_ui.ble_page && i == EN_PRESET) {
            browse_patches(turn);
        } else if (prism_ui.preset_menu) {
            open_page(prism_ui.page);
        } else if (prism_ui.ble_page && (i == EN_SELECT || i == EN_ALGO)) {
            btdev_choose(btdev_pick() + clamp(turn, -8, 8));
            prism_ui.redraw = 1;
            say_page();
        } else if (!prism_ui.ble_page && i == EN_SELECT) {
            if (prism_ui.global_menu) {
                int count = FM1B_BLE_CENTRAL ? GLO_BT + 1 : GLO_BT;
                open_global((unsigned)((prism_ui.global_at + turn % count + count) % count));
            } else {
                unsigned page = chord_page() && turn % 2 ?
                    (prism_ui.page == PAGE_CHORD ? PAGE_CHORD_SETUP : PAGE_CHORD) : select_page(turn);
                if (page != prism_ui.page)
                    open_page(page);
            }
        } else if (prism_ui.global_menu && prism_ui.global_at >= GLO_CPU && prism_ui.global_at != GLO_PERFORMANCE) {
            continue;
        } else if (!prism_ui.ble_page && i == EN_ALGO) {
            if (chord_page()) {
                int layout = 2 * values[PARAM_CHORD_LAYOUT] + !values[PARAM_CHORD_LOCK];
                int next = clamp(layout + clamp(turn, -3, 3), 0, 3);
                app_param_set(PARAM_CHORD_LAYOUT, next / 2);
                app_param_set(PARAM_CHORD_LOCK, !(next % 2));
                app_say(next >= 2 ? "SIDE" : "TOP", next % 2 ? "HELD" : "LATCHED");
                continue;
            }
            unsigned position;
            unsigned group = find_section(&position);
            if (group >= FIRST_SEL_SECTION && group < FIRST_SEL_SECTION + PRISM_OSCS) {
                change_param(param_knobs[page_sections[group].pages[0]][0], turn, 1);
                continue;
            }
            unsigned model = group == FIRST_SEQ_SECTION ? PARAM_F1_MODEL
                : group == FIRST_SEQ_SECTION + 1 ? PARAM_F2_MODEL
                : group == LAST_SEQ_SECTION ? PARAM_F3_MODEL
                : group == LAST_SEQ_SECTION - 1 ? PARAM_DIST_TYPE : PARAM_COUNT;
            if (model != PARAM_COUNT) {
                change_param(model, turn, 1);
                if (prism_ui.page == page_sections[group].pages[0] && model != PARAM_DIST_TYPE)
                    open_page(page_sections[group].pages[1]);
                continue;
            }
            for (unsigned k = 0; k < 4; k++) {
                unsigned index = param_knobs[prism_ui.page][k];
                if (index < PARAM_COUNT && param_defs[index].labels) {
                    change_param(index, turn, 1);
                    break;
                }
            }
        } else if (!prism_ui.ble_page && i >= EN_K1) {
            unsigned index = param_knobs[prism_ui.page][i - EN_K1];
            if (index == PARAM_COUNT || panel_hidden(index))
                continue;
            const plat_param_t *param = &param_defs[index];
            int fine = (buttons & (1u << B_OCTUP)) != 0;
            if (fine)
                prism_ui.oct_fine = 1;
            if ((buttons & (1u << B_REC)) && !is_destination(index)) {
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
    } else if (!prism_ui.save_menu) {
        if (pressed & (1u << B_OCTDN))
            change_param(PARAM_OCTAVE, -1, 1);
        if ((released & (1u << B_OCTUP)) && !prism_ui.oct_fine)
            change_param(PARAM_OCTAVE, 1, 1);
    }
    save_button(buttons, pressed, released);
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
    if (prism_ui.page >= PAGE_ARP_1_TO_4 && prism_ui.page <= PAGE_ARP_13_TO_16) {
        unsigned length = values[PARAM_ARP_LENGTH];
        for (unsigned k = 0; k < length; k++)
            if (values[PARAM_ARP_STEP1 + k])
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

static void draw_save(void)
{
    char text[18];
    const uint16_t accent = RGB(93, 219, 193);
    cv_text(12, 74, &FONT_B, prism_ui.save_name, C_WHITE);
    cv_text(12, 111, &FONT_XS, "K1 BANK  K2 SLOT  K3 POS  K4 CHAR", accent);
    char *out = text;
    *out++ = (char)('A' + prism_ui.save_target / PATCH_SLOTS);
    *out++ = ' ';
    append_number(out, (int)(prism_ui.save_target % PATCH_SLOTS + 1u), 3);
    cv_text(12, 145, &FONT_B, text, C_WHITE);
    append_number(append_text(text, "POSITION "), prism_ui.save_character + 1, 1);
    cv_text(108, 147, &FONT_XS, text, C_GRAY);
    cv_text(12, 190, &FONT_XS, "SAVE TO WRITE   HOME TO CANCEL", accent);
}

static void draw_presets(void)
{
    const uint16_t accent = RGB(93, 219, 193);
    uint8_t slots[PATCH_SLOTS];
    unsigned count = preset_list(prism_ui.preset_bank, slots);
    unsigned cursor = prism_ui.preset_cursor > count ? count : prism_ui.preset_cursor;
    int first = clamp((int)cursor - 2, 0, count > 4 ? (int)count - 4 : 0);
    char text[24] = "BANK A";
    text[5] += (char)prism_ui.preset_bank;
    cv_text(12, 36, &FONT_XS, text, accent);
    for (unsigned row = 0; row < 5 && first + (int)row <= (int)count; row++) {
        unsigned position = (unsigned)first + row;
        int y = 66 + (int)row * 25;
        if (position == cursor)
            cv_rect(8, y - 1, 224, 23, C_LINE);
        preset_label(text, prism_ui.preset_bank, position ? slots[position-1u] : -1);
        cv_text(14, y, &FONT_S, text, position == cursor ? accent : C_WHITE);
    }
    cv_text(12, 193, &FONT_XS, "OCT- / OCT+  BANK", C_GRAY);
}

#include "parameter_page.h"

static void page_counter(char *text, unsigned position, unsigned count)
{
    char *out = append_number(text, (int)position, 1);
    append_number(append_text(out, "/"), (int)count, 1);
}

static void describe_parameter(struct panel_parameter *column, unsigned index)
{
    if (index == PARAM_COUNT)
        return;
    const plat_param_t *param = &param_defs[index];
    int value = values[index];
    column->name = param->name;
    if (panel_hidden(index)) {
        column->type = PANEL_DISABLED;
        append_text(column->value, "-");
    } else if (param->labels || is_destination(index)) {
        column->type = PANEL_ENUM;
        param_text(index, column->option);
        unsigned position = (unsigned)(value - param->min) + 1u;
        unsigned count = (unsigned)(param->max - param->min) + 1u;
        int model = filter_page_model(index);
        if (model >= 0) {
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
    struct parameter_page page = {.title = param_pages[prism_ui.page], .cpu = prism_ui.cpu,
        .battery = clamp(prism_ui.battery, 0, 3), .xrun = prism_ui.xruns != 0,
        .low_blink = prism_ui.battery == 0 && (plat_ms() / 500u) % 2u};
    unsigned position;
    unsigned group = find_section(&position);
    unsigned count = 1;
    if (prism_ui.global_menu) {
        page.title = global_names[prism_ui.global_at];
        count = FM1B_BLE_CENTRAL ? GLO_BT + 1 : GLO_BT;
        position = prism_ui.global_at;
    } else if (chord_page()) {
        count = 2;
        position = prism_ui.page == PAGE_CHORD_SETUP;
    } else if (group < SECTION_COUNT) {
        count = page_sections[group].count;
        page_counter(page.global, global_index(group, position) + 1u, global_count());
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
        char *out = append_number(page.patch + 1, (int)((unsigned)selected_slot % PATCH_SLOTS + 1u), 3);
        append_text(append_text(out, ":"), selected_name);
    }
    for (unsigned i = 0; i < 4; i++)
        describe_parameter(&page.columns[i], param_knobs[prism_ui.page][i]);

    if (prism_ui.status)
        append_text(page.footer, prism_ui.status);
    else if (prism_ui.page == PAGE_PERFORMANCE && values[PARAM_GLOBAL_GUARD])
        append_text(page.footer, "UNSAFE - DROPOUTS POSSIBLE");
    else if ((prism_ui.page >= PAGE_VOICE && prism_ui.page <= PAGE_DRIFT) || prism_ui.page == PAGE_PERFORMANCE) {
        char *out = append_number(append_text(page.footer, "VOICES "), (int)effective_voices, 1);
        out = append_number(append_text(out, "/"), values[PARAM_POLY], 1);
        append_text(append_text(out, "  "), limit_reason);
    } else if (chord_page())
        chord_label(page.footer, prism_ui.chord_voicing);
    render_parameter_page(&page);
}

static void draw_page(void)
{
    if (!prism_ui.ble_page && !prism_ui.save_menu && !prism_ui.preset_menu &&
        !(prism_ui.global_menu && (prism_ui.global_at == GLO_CPU || prism_ui.global_at == GLO_ABOUT))) {
        draw_live_parameters();
        return;
    }
    parameter_page_visible = 0;
    const uint16_t accent = RGB(93, 219, 193);
    char text[32];
    cv_begin(240, 240, C_BLACK);
    cv_text(12, 10, &FONT_B, prism_ui.ble_page ? "BT MIDI" : prism_ui.save_menu ? "SAVE PATCH" :
            prism_ui.preset_menu ? "PRESETS" : global_names[prism_ui.global_at], C_WHITE);
    if (prism_ui.battery == 4)
        append_text(text, prism_ui.charging == 2 ? "USB+" : "USB");
    else if (prism_ui.battery >= 0)
        append_text(append_number(append_text(text, "BAT "), prism_ui.battery, 1),
                    prism_ui.charging == 2 ? "/3+" : "/3");
    else
        append_text(text, "BAT --");
    cv_text(228 - text_w(&FONT_XS, text), 12, &FONT_XS, text, C_GRAY);
    append_text(append_number(text, (int)prism_ui.cpu, 1), prism_ui.xruns ? "% XRUN" : "%");
    cv_text(228 - text_w(&FONT_XS, text), 36, &FONT_XS, text, prism_ui.xruns ? RGB(255, 80, 80) : accent);

    cv_rect(12, 56, 216, 1, C_LINE);
    if (prism_ui.ble_page) {
        btdev_title(text);
        cv_text(12, 74, &FONT_B, text, accent);
        char name[21];
        if (btdev_found(btdev_pick(), name, 0))
            cv_text(12, 109, &FONT_B, name, C_WHITE);
        int passkey = plat_ble_passkey();
        if (passkey >= 0) {
            append_number(append_text(text, "CODE "), passkey, 6);
            cv_text(12, 138, &FONT_B, text, accent);
        }
        cv_text(12, 176, &FONT_XS, "SELECT DEVICE    SAVE CONNECT", C_GRAY);
    } else if (prism_ui.global_menu && !prism_ui.preset_menu && !prism_ui.save_menu && prism_ui.global_at == GLO_CPU) {
        append_text(append_number(text, (int)prism_ui.cpu, 1), "% AUDIO CPU");
        cv_text(12, 75, &FONT_B, text, accent);
        append_number(append_text(text, "XRUNS "), (int)prism_ui.xruns, 1);
        cv_text(12, 116, &FONT_S, text, C_WHITE);
        char *end = append_number(append_text(text, "VOICES "), (int)effective_voices, 1);
        append_number(append_text(end, " / "), values[PARAM_POLY], 1);
        cv_text(12, 146, &FONT_S, text, C_WHITE);
        cv_text(12, 160, &FONT_XS, limit_reason, C_GRAY);
        cv_text(12, 176, &FONT_XS, plat_cpu2_on() ? "CORE 2 ON" : "CORE 2 OFF", C_GRAY);
    } else if (prism_ui.global_menu && !prism_ui.preset_menu && !prism_ui.save_menu && prism_ui.global_at == GLO_ABOUT) {
        cv_text(12, 75, &FONT_B, APP_NAME " " APP_VERSION, accent);
        cv_text(12, 123, &FONT_XS, "USB INSTALLER FOR RECOVERY", C_WHITE);
        cv_text(12, 144, &FONT_XS, "M-BOOTLOADER: HOLD PLAY AT BOOT", C_GRAY);
    } else if (prism_ui.preset_menu) {
        draw_presets();
    } else if (prism_ui.save_menu) {
        draw_save();
    }
    if (prism_ui.status || selected_slot < 0) {
        cv_text(12, 211, &FONT_XS, prism_ui.status ? prism_ui.status : APP_NAME, accent);
    } else if (!prism_ui.save_menu && !prism_ui.ble_page) {
        char *out = text;
        *out++ = (char)('A' + (unsigned)selected_slot / PATCH_SLOTS);
        out = append_number(out, (int)((unsigned)selected_slot % PATCH_SLOTS + 1u), 3);
        append_text(append_text(out, " "), selected_name);
        cv_text(12, 211, &FONT_XS, text, accent);
    }
    cv_blit(0, 0);
}

void app_ui_init(void)
{
    parameter_page_visible = 0;
    prism_ui.page = PAGE_MACROS;
    prism_ui.battery = -1;
    prism_ui.redraw = 1;
}

void app_frame(void)
{
    app_input_only();
#ifdef PRISM_BENCH
    bench_frame();
#endif
    btdev_page(prism_ui.ble_page);
    if (prism_ui.ble_page) {
        int count = btdev_count();
        int status = plat_ble_device();
        int event = btdev_event();
        if (event != BTDEV_NONE) {
            prism_ui.status = btdev_word(event);
            app_say("BT MIDI", prism_ui.status);
            prism_ui.redraw = 1;
        }
        if (prism_ui.ble_count != count || prism_ui.ble_status != status) {
            prism_ui.ble_count = count;
            prism_ui.ble_status = status;
            prism_ui.redraw = 1;
        }
    }
    if (plat_ms() - prism_ui.meter_at >= 500u) {
        prism_ui.meter_at = plat_ms();
        prism_ui.cpu = plat_cpu_pct();
        prism_ui.xruns = plat_xruns();
        prism_ui.battery = plat_battery();
        prism_ui.charging = plat_battery_charging();
        prism_ui.redraw = 1;
    }
    if (ann_on() && ann_where())
        say_page();
    ann_tick(plat_ms());
    if (prism_ui.redraw) {
        prism_ui.redraw = 0;
        draw_page();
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
        page.title = "MACROS";
        const char *names[] = {"Macro 1", "Macro 2", "Macro 3", "Macro 4"};
        const struct panel_parameter fourth = {.value = "100%", .type = PANEL_PERCENT, .segments = 12};
        page.columns[3] = fourth;
        for (unsigned i = 0; i < 4; i++)
            page.columns[i].name = names[i];
    } else if (fixture == 2) {
        page.title = "ARP 1 TO 4";
        const char *names[] = {"Step 1", "Step 2", "Step 3", "Step 4"};
        const char *options[] = {"Rest", "On", "Accent", "Tie"};
        for (unsigned i = 0; i < 4; i++) {
            page.columns[i] = (struct panel_parameter){.name = names[i], .type = PANEL_ENUM};
            page_counter(page.columns[i].value, i + 1u, 4);
            append_text(page.columns[i].option, options[i]);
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
    if (!strncmp(what, "panel_fixture.", 14) && what[14] >= '0' && what[14] <= '4' && !what[15]) {
        draw_panel_fixture((unsigned)(what[14] - '0'));
        *got = 1;
    } else if (!strcmp(what, "profile_single")) {
        plat_cpu2_set(0);
        *got = !plat_cpu2_on();
    } else if (!strcmp(what, "profile_start")) {
        perf_test = 1;
        perf_blocks = 0;
        memset(perf_ticks, 0, sizeof perf_ticks);
        memset(lane_stats, 0, sizeof lane_stats);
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
        *got = prism_ui.ble_page || prism_ui.save_menu || prism_ui.preset_menu || group == SECTION_COUNT ? 0 : (int)global_index(group, position) + 1;
    } else if (!strcmp(what, "page"))
        *got = (int)prism_ui.page + 1;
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
    else if (!strcmp(what, "chord_notes"))
        *got = prism_ui.chord_root_key == NKEYS ? 0 : prism_ui.key_count[prism_ui.chord_root_key];
    else if (!strcmp(what, "chord_intervals")) {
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
    else if (!strcmp(what, "arp_profile")) {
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
