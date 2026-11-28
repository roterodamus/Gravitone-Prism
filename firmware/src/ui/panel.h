/* SPDX-License-Identifier: GPL-3.0-only */
/* The fm1-base unity app renders the panel using its drawing helpers. */
static char *append_text(char *out, const char *text)
{
    while (*text)
        *out++ = *text++;
    *out = 0;
    return out;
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
    if (index == PARAM_FILTER_MODE || index == PARAM_F2_MODE || index == PARAM_F3_MODE) {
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

static void say_page(void)
{
    if (prism_ui.ble_page) {
        char title[32];
        btdev_title(title);
        app_say("BT MIDI", title);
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
    app_say(param_pages[prism_ui.page], text);
}

static void panel_keys(uint32_t keys)
{
    uint32_t changed = keys ^ prism_ui.keys;
    for (unsigned i = 0; i < NKEYS; i++) {
        uint32_t bit = 1u << i;
        if (!(changed & bit))
            continue;
        unsigned velocity = keys & bit ? 100u : 0u;
        if (velocity)
            prism_ui.key_notes[i] = (uint8_t)(53 + (int)i + 12 * values[PARAM_OCTAVE]);
        unsigned note = prism_ui.key_notes[i];
        uint32_t lock = plat_lock();
        play_note((int)note, PANEL_SOURCE - (int)i, velocity);
        plat_unlock(lock);
        uint32_t cmd = velocity ? 0x9009u : 0x8008u;
        plat_midi_send(cmd | (note << 16) | (velocity << 24), TO_USB | TO_BLE);
    }
    prism_ui.keys = keys;
}

static void open_page(unsigned page)
{
    prism_ui.ble_page = 0;
    btdev_page(0);
    prism_ui.page = page;
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    say_page();
}

struct page_section {
    uint8_t count, pages[4];
};

/* Only synth parameter pages enter this order. Global and performance menus keep their own navigation. */
static const struct page_section page_sections[] = {
    {2, {PAGE_PLAY, PAGE_MACROS}},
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
    {1, {PAGE_ROUTING}},
    {2, {PAGE_DISTORTION, PAGE_DIST_SHAPE}},
    {3, {PAGE_FILTER_3, PAGE_F3_SETUP, PAGE_F3_FM}},
    {1, {PAGE_AMP}},
    {1, {PAGE_FILTER_ENV}},
    {2, {PAGE_ENV5, PAGE_ENV5_GATE}},
    {1, {PAGE_LFO}},
};

enum { FIRST_SEL_SECTION = 1, LAST_SEL_SECTION = 9, FIRST_SEQ_SECTION = 10, LAST_SEQ_SECTION = 14,
       FIRST_ENV_SECTION = 15, LAST_ENV_SECTION = 17, SECTION_COUNT = sizeof page_sections / sizeof *page_sections };

static unsigned find_section(unsigned *position)
{
    for (unsigned i = 0; i < sizeof page_sections / sizeof *page_sections; i++) {
        const struct page_section *section = &page_sections[i];
        for (unsigned k = 0; k < section->count; k++) {
            if (section->pages[k] == prism_ui.page) {
                *position = k;
                return i;
            }
        }
    }
    *position = 0;
    return sizeof page_sections / sizeof *page_sections;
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
    if (group == SECTION_COUNT)
        return prism_ui.page;
    int count = (int)global_count();
    unsigned next = (unsigned)(((int)global_index(group, position) + turn % count + count) % count);
    for (unsigned i = 0; i < SECTION_COUNT; i++) {
        if (next < page_sections[i].count)
            return page_sections[i].pages[next];
        next -= page_sections[i].count;
    }
    return prism_ui.page;
}

static void change_param(unsigned index, int32_t turn, int step)
{
    char value[16];
    prism_ui.status = 0;
    prism_ui.redraw = 1;
    int value_at = values[index];
    if (index == PARAM_FILTER_MODE || index == PARAM_F2_MODE || index == PARAM_F3_MODE) {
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
    panel_keys(plat_keys());
    if ((pressed & (1u << B_GLO)) && FM1B_BLE_CENTRAL) {
        if (prism_ui.ble_page) {
            open_page(prism_ui.page);
        } else {
            prism_ui.ble_page = prism_ui.redraw = 1;
            prism_ui.status = 0;
            btdev_page(1);
            say_page();
        }
    }
    if (pressed & (1u << B_HOME))
        open_page(PAGE_MACROS);
    if (pressed & (1u << B_SEL))
        next_bookmark(FIRST_SEL_SECTION, LAST_SEL_SECTION);
    if (pressed & (1u << B_SEQ))
        next_bookmark(FIRST_SEQ_SECTION, LAST_SEQ_SECTION);
    if (pressed & (1u << B_ENV))
        next_bookmark(FIRST_ENV_SECTION, LAST_ENV_SECTION);
    if (pressed & (1u << B_LFO))
        open_page(PAGE_LFO);
    if (pressed & (1u << B_OCTUP))
        prism_ui.oct_fine = 0;
    for (unsigned i = 0; i < NE; i++) {
        int32_t turn = plat_enc((int)i);
        if (!turn)
            continue;
        if (prism_ui.ble_page && (i == EN_SELECT || i == EN_ALGO)) {
            btdev_choose(btdev_pick() + clamp(turn, -8, 8));
            prism_ui.redraw = 1;
            say_page();
        } else if (!prism_ui.ble_page && i == EN_SELECT) {
            unsigned page = select_page(turn);
            if (page != prism_ui.page)
                open_page(page);
        } else if (!prism_ui.ble_page && i == EN_ALGO) {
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
            int step = !param->labels && param->max - param->min > 30 && !fine ? 5 : 1;
            change_param(index, turn, step);
        }
    }
    if (pressed & (1u << B_OCTDN))
        change_param(PARAM_OCTAVE, -1, 1);
    if ((released & (1u << B_OCTUP)) && !prism_ui.oct_fine)
        change_param(PARAM_OCTAVE, 1, 1);
    if (pressed & (1u << B_SAVE)) {
        if (prism_ui.ble_page) {
            prism_ui.status = btdev_word(btdev_save());
            prism_ui.redraw = 1;
            app_say("BT MIDI", prism_ui.status);
        } else {
            save_settings();
        }
    }
    plat_leds(buttons | (prism_ui.dirty ? 1u << B_SAVE : 0u), prism_ui.keys);
}

static void centered(int x, int width, int y, const felucca_font_t *font, const char *text, uint16_t color)
{
    cv_text(x + (width - text_w(font, text)) / 2, y, font, text, color);
}

static void draw_page(void)
{
    const uint16_t accent = RGB(93, 219, 193);
    char text[32];
    cv_begin(240, 240, C_BLACK);
    cv_text(12, 10, &FONT_B, prism_ui.ble_page ? "BT MIDI" : param_pages[prism_ui.page], C_WHITE);
    if (!prism_ui.ble_page) {
        unsigned position;
        unsigned group = find_section(&position);
        unsigned count = group < sizeof page_sections / sizeof *page_sections ? page_sections[group].count : 1u;
        char *counter = append_number(text, (int)position + 1, 1);
        append_number(append_text(counter, "/"), (int)count, 1);
        cv_text(12, 36, &FONT_XS, text, C_GRAY);
        if (group < SECTION_COUNT) {
            counter = append_number(text, (int)global_index(group, position) + 1, 1);
            append_number(append_text(counter, "/"), (int)global_count(), 1);
            centered(0, 240, 10, &FONT_XS, text, accent);
        }
    }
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
    } else {
        for (unsigned i = 0; i < 4; i++) {
            int x = 4 + (int)i * 58;
            unsigned index = param_knobs[prism_ui.page][i];
            append_number(append_text(text, "K"), (int)i + 1, 1);
            cv_rect(x, 72, 56, 88, C_LINE);
            centered(x, 56, 82, &FONT_XS, text, accent);
            if (index < PARAM_COUNT) {
                centered(x, 56, 108, &FONT_XS, param_defs[index].name, C_WHITE);
                if (panel_hidden(index))
                    append_text(text, "-");
                else
                    param_text(index, text);
                centered(x, 56, 132, text_w(&FONT_XS, text) > 54 ? &FONT_T : &FONT_XS, text, C_WHITE);
            }
        }
        if (prism_ui.page >= PAGE_VOICE && prism_ui.page <= PAGE_DRIFT) {
            append_number(append_text(text, "EFFECTIVE VOICES "), (int)effective_voices, 1);
            cv_text(12, 176, &FONT_XS, text, C_GRAY);
        } else {
            cv_text(12, 176, &FONT_XS, "SEL OSC   SEQ FILTER   ENV AMP", C_GRAY);
        }
    }
    cv_text(12, 211, &FONT_XS, prism_ui.status ? prism_ui.status : APP_NAME, accent);
    cv_blit(0, 0);
}

void app_ui_init(void)
{
    prism_ui.battery = -1;
    prism_ui.redraw = 1;
}

void app_frame(void)
{
    app_input_only();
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
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "voices")) {
        *got = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            *got += synth.voice[i].stage != PRISM_IDLE && synth.voice[i].stage != PRISM_RELEASE;
    } else if (!strcmp(what, "effective"))
        *got = (int)effective_voices;
    else if (!strcmp(what, "global_page")) {
        unsigned position;
        unsigned group = find_section(&position);
        *got = prism_ui.ble_page || group == SECTION_COUNT ? 0 : (int)global_index(group, position) + 1;
    } else if (!strcmp(what, "page"))
        *got = (int)prism_ui.page + 1;
    else if (!strcmp(what, "ble_page"))
        *got = prism_ui.ble_page;
    else if (!strcmp(what, "dirty"))
        *got = prism_ui.dirty;
    else
        return 0;
    return 1;
}
#endif
