/* SPDX-License-Identifier: GPL-3.0-only */
enum {
    SETTINGS_VISIBLE_ROWS = 5, SETTINGS_ABOUT_ROWS = 3,
    SETTINGS_TOP = 68, SETTINGS_DIVIDER = 190, SETTINGS_FOOTER_X = 15,
    SETTINGS_VALUE_X = 203, SETTINGS_VALUE_WIDTH = 94,
};

struct settings_line {
    char label[32], value[16];
};
struct settings_screen {
    struct settings_line rows[SETTINGS_VISIBLE_ROWS];
    const char *footer, *hint;
    char patch[24], destination[24];
    unsigned bank;
    int tab, connect, selected, position, count;
    unsigned cpu, xrun, low_blink;
    int battery;
};

static struct settings_screen settings_previous;
static int settings_visible;

static void settings_scroll(const struct settings_screen *page, uint16_t ghost)
{
    const unsigned segments = 17, thumb = 2;
    unsigned top = page->count > 1
        ? (unsigned)(page->position * (segments - thumb) + (page->count - 1) / 2) / (unsigned)(page->count - 1)
        : 0;
    for (unsigned i = 0; i < segments; i++)
        panel_rect(SCROLL_X, SCROLL_Y + (int)i * BAR_PITCH, SCROLL_WIDTH, BAR_HEIGHT,
                   page->count && i >= top && i < top + thumb ? PANEL_LIT : ghost);
}

static void settings_line(const struct settings_screen *page, unsigned row, uint16_t ink, uint16_t paper)
{
    const struct settings_line *line = &page->rows[row];
    int about = !page->connect && page->tab == SETTINGS_ABOUT;
    int top = SETTINGS_TOP + (int)row * (about ? 19 : PRESET_PITCH);
    int baseline = top + PRESET_TEXT_Y;
    int active = (int)row == page->selected;
    if (active)
        panel_rect(PRESET_LIST_X, top + 2, PRESET_LIST_WIDTH, PRESET_HIGHLIGHT_HEIGHT, PANEL_LIT);
    uint16_t text = active ? paper : ink;
    int label_width = line->value[0]
        ? SETTINGS_VALUE_X - PRESET_TEXT_X - panel_text_width(&tiny16, line->value) - 8
        : PRESET_LIST_X + PRESET_LIST_WIDTH - PRESET_TEXT_X;
    if (line->value[0] && panel_text_width(&tiny16, line->label) > label_width)
        panel_text_tracked(&tiny_condensed, line->label, PRESET_TEXT_X, baseline, label_width, PANEL_LEFT, 0, text, 1);
    else if (about && !line->value[0] && panel_text_width(&tiny16, line->label) > label_width)
        panel_text_tracked(&tiny16, line->label, PRESET_TEXT_X, baseline, label_width, PANEL_LEFT, 0, text, -2);
    else
        panel_text(&tiny16, line->label, PRESET_TEXT_X, baseline, label_width, PANEL_LEFT, 0, text);
    panel_text(&tiny16, line->value, SETTINGS_VALUE_X, baseline, about ? 109 : SETTINGS_VALUE_WIDTH, PANEL_RIGHT, 0, text);
}

static void render_settings(const struct settings_screen *page)
{
    const struct settings_screen *old = &settings_previous;
    int diagnostics = page->tab == SETTINGS_DIAGNOSTICS;
    int sculpt_page = page->tab == SETTINGS_SCULPT;
    unsigned palette = sculpt_page ? page->bank : page->connect ? 1 : page->tab == SETTINGS_PERFORMANCE ? 2 : page->tab == SETTINGS_ABOUT ? 3 : 0;
    uint16_t paper = diagnostics ? PANEL_INK : column_colors[palette];
    uint16_t ink = diagnostics ? PANEL_BG : PANEL_INK;
    int editable = page->connect || (page->tab <= SETTINGS_PERFORMANCE || page->tab == SETTINGS_SCULPT);
    const char *footer = sculpt_page ? page->destination : page->footer;
    unsigned rows = page->tab == SETTINGS_ABOUT ? SETTINGS_ABOUT_ROWS : SETTINGS_VISIBLE_ROWS;
    int full = !settings_visible || page->tab != old->tab || page->connect != old->connect ||
        (sculpt_page && (page->bank != old->bank || memcmp(page->patch, old->patch, sizeof page->patch) ||
                         memcmp(page->destination, old->destination, sizeof page->destination)));
    if (full) {
        panel_region(0, 0, PANEL_WIDTH, PANEL_HEIGHT, PANEL_BG);
        draw_cpu(page->cpu, page->xrun);
        draw_battery(page->battery, page->low_blink);
        if (!sculpt_page) {
            char counter[8];
            page_counter(counter, (unsigned)page->tab + 1u, SETTINGS_COUNT);
            panel_text(&tiny16, counter, HEADER_CENTER, GLOBAL_BASELINE, 70, PANEL_CENTER, 0, PANEL_INK);
        }
        panel_text(&tiny24, sculpt_page ? "SCULPT" : "SETTINGS", HEADER_CENTER, TITLE_BASELINE, 220, PANEL_CENTER, 0, PANEL_INK);
        panel_text(&tiny16, sculpt_page ? page->patch : page->connect ? "BT-MIDI CONNECT" : settings_titles[page->tab],
                   PATCH_X, PATCH_BASELINE, 220, PANEL_LEFT, 0, PANEL_INK);
        draw_bank_panel(paper);
        for (unsigned row = 0; row < rows; row++)
            settings_line(page, row, ink, PANEL_BG);
        if (editable)
            settings_scroll(page, column_ghosts[palette]);
        panel_rect(PRESET_LIST_X, SETTINGS_DIVIDER, SCROLL_X + SCROLL_WIDTH - PRESET_LIST_X, 1, ink);
        panel_text(&tiny16, footer, SETTINGS_FOOTER_X, 206, 211, PANEL_LEFT, 0, ink);
        panel_text(&tiny16, page->hint, SETTINGS_FOOTER_X, 222, 211, PANEL_LEFT, 0, ink);
        panel_flush();
    } else {
        for (unsigned row = 0; row < rows; row++) {
            if (memcmp(&page->rows[row], &old->rows[row], sizeof page->rows[row]) ||
                ((int)row == page->selected) != ((int)row == old->selected)) {
                int pitch = page->tab == SETTINGS_ABOUT ? 19 : PRESET_PITCH;
                panel_region(PRESET_LIST_X, SETTINGS_TOP + (int)row * pitch, PRESET_LIST_WIDTH, pitch, paper);
                settings_line(page, row, ink, PANEL_BG);
                panel_flush();
            }
        }
        if (editable && (page->count != old->count || page->position != old->position)) {
            panel_region(SCROLL_X, SCROLL_Y, SCROLL_WIDTH, SCROLL_HEIGHT, paper);
            settings_scroll(page, column_ghosts[palette]);
            panel_flush();
        }
        if (page->footer != old->footer || page->hint != old->hint) {
            panel_region(PRESET_LIST_X, SETTINGS_DIVIDER + 1, SCROLL_X + SCROLL_WIDTH - PRESET_LIST_X,
                         COLUMN_BOTTOM - SETTINGS_DIVIDER - 1, paper);
            panel_text(&tiny16, footer, SETTINGS_FOOTER_X, 206, 211, PANEL_LEFT, 0, ink);
            panel_text(&tiny16, page->hint, SETTINGS_FOOTER_X, 222, 211, PANEL_LEFT, 0, ink);
            panel_flush();
        }
        if (page->cpu != old->cpu || page->xrun != old->xrun) {
            panel_region(27, 3, 58, 17, PANEL_BG);
            draw_cpu(page->cpu, page->xrun);
            panel_flush();
        }
        if (page->battery != old->battery || page->low_blink != old->low_blink) {
            panel_region(203, 5, 28, 14, PANEL_BG);
            draw_battery(page->battery, page->low_blink);
            panel_flush();
        }
    }
    settings_previous = *page;
    settings_visible = 1;
}

static int settings_first_visible(int selected, int count)
{
    return clamp(selected - SETTINGS_VISIBLE_ROWS / 2, 0, clamp(count - SETTINGS_VISIBLE_ROWS, 0, count));
}

static void settings_bt_rows(struct settings_screen *page)
{
    page->footer = btdev_busy() ? "SAVE DISCONNECT" : "K1 POS  SAVE CONNECT";
    page->hint = "HOME BACK";
    if (btdev_busy()) {
        append_text(page->rows[0].label, btdev_ready() ? "CONNECTED" : "CONNECTING");
        append_text(page->rows[1].label, controller.current.name);
        if (prism_ui.ble_code >= 0)
            append_number(append_text(page->rows[2].label, "CODE "), prism_ui.ble_code, 6);
        return;
    }
    int count = controller.count;
    if (prism_ui.status)
        page->footer = prism_ui.status;
    if (!count) {
        append_text(page->rows[0].label, plat_ble_state() == BLE_READY ? "SCANNING..." : "BLUETOOTH UNAVAILABLE");
        return;
    }
    int pick = clamp(controller.pick, 0, count - 1);
    /* Keep the displayed row and the device that SAVE will connect to in sync. */
    if (pick != controller.pick)
        controller.pick = pick;
    int first = settings_first_visible(pick, count);
    page->count = count;
    page->position = pick;
    page->selected = pick - first;
    for (int i = first; i < count && i < first + SETTINGS_VISIBLE_ROWS; i++) {
        append_text(append_text(append_number(page->rows[i - first].label, i + 1, 1), " "), controller_name(i));
    }
}

static void draw_settings(void)
{
    struct settings_screen page = {
        .tab = prism_ui.global_at, .connect = prism_ui.ble_page, .selected = -1,
        .cpu = prism_ui.cpu, .xrun = prism_ui.xrun_warning, .battery = clamp(prism_ui.battery, 0, 3),
        .low_blink = prism_ui.battery == 0 && (plat_ms() / 500u) % 2u,
        .footer = "SEL PAGE  HOME EXIT", .hint = "",
    };
    const unsigned *params;
    int count = (int)settings_rows(&params);
    if (page.connect) {
        settings_bt_rows(&page);
    } else if (count) {
        int first = settings_first_visible(prism_ui.global_row, count);
        page.count = count;
        page.position = prism_ui.global_row;
        page.selected = prism_ui.global_row - first;
        page.footer = "SEL PAGE  K1 POS  K2 EDIT";
        page.hint = prism_ui.status ? prism_ui.status : "SAVE WRITE  HOME EXIT";
        for (int i = first; i < count && i < first + SETTINGS_VISIBLE_ROWS; i++) {
            struct settings_line *line = &page.rows[i - first];
            unsigned index = params[i];
            if (index == DEVICE_CLOCK_ROW) {
                append_text(line->label, "CPU CLOCK");
                append_text(line->value, clock_choice ? "396 MHZ" : "360 MHZ");
                if (i == page.position) {
                    page.footer = plat_cpu_396() ? "NOW 396 MHZ" : "NOW 360 MHZ";
                    page.hint = prism_ui.status ? prism_ui.status :
                        clock_choice ? "OC RISK! SAVE + REBOOT" : "SAVE + REBOOT";
                }
            } else if (index == PARAM_COUNT) {
                append_text(line->label, "BLUETOOTH MIDI");
                append_text(line->value, FM1B_BLE_CENTRAL ? "-->" : "N/A");
            } else {
                append_text(line->label, param_defs[index].name);
                param_text(index, line->value);
            }
        }
    } else if (page.tab == SETTINGS_SCULPT) {
        page.bank = sculpt.target / PATCH_SLOTS;
        sculpt_target_label(page.destination);
        if (selected_slot < 0) {
            append_text(page.patch, "INIT");
        } else {
            unsigned index = (unsigned)selected_slot;
            char *label = page.patch;
            *label++ = (char)('A' + index / PATCH_SLOTS);
            label = append_number(label, (int)(index % PATCH_SLOTS), 3);
            append_text(append_text(label, " "), selected_name);
        }
        page.count = SCULPT_COUNT;
        page.position = page.selected = (int)sculpt.row;
        for (unsigned k = 0; k < SCULPT_COUNT; k++)
            append_text(page.rows[k].label, sculpt_names[k]);
        append_text(append_number(page.rows[SCULPT_RANDOM].value, (int)sculpt.depth, 1), "%");
        append_text(page.rows[SCULPT_COMPARE].value, sculpt.preview && sculpt.row == SCULPT_COMPARE ? "B" : "A");
        if (sculpt.preview && sculpt.row == SCULPT_MORPH)
            append_text(append_number(page.rows[SCULPT_MORPH].value, (int)sculpt.amount, 1), "%");
        else {
            char *value = page.rows[SCULPT_MORPH].value;
            *value++ = (char)('A' + sculpt.target / PATCH_SLOTS);
            append_number(value, (int)(sculpt.target % PATCH_SLOTS), 3);
        }
        page.hint = prism_ui.status ? prism_ui.status : "PLAY APPLY  HOME EXIT";
    } else if (page.tab == SETTINGS_ABOUT) {
        static const char *const labels[] = {APP_NAME, "VERSION", "MADE BY"};
        for (unsigned i = 0; i < SETTINGS_ABOUT_ROWS; i++)
            append_text(page.rows[i].label, labels[i]);
        append_text(page.rows[1].value, APP_VERSION);
        append_text(page.rows[2].value, "Roterodamus");
        page.hint = "RECOVERY: USB INSTALLER";
    } else {
        static const char *const labels[] = {"XRUNS", "CPU AUDIO", "CORE 2", "VOICES"};
        for (unsigned i = 0; i < sizeof labels / sizeof *labels; i++)
            append_text(page.rows[i].label, labels[i]);
        append_number(page.rows[0].value, (int)prism_ui.xruns, 1);
        append_text(append_number(page.rows[1].value, (int)prism_ui.cpu, 1), "%");
        append_text(page.rows[2].value, plat_cpu2_on() ? "ON" : "OFF");
        append_number(append_text(append_number(page.rows[3].value, (int)effective_voices, 1), "/"), values[PARAM_POLY], 1);
        if (selected_slot < 0) {
            append_text(page.rows[4].label, "INIT");
        } else {
            page.rows[4].label[0] = (char)('A' + (unsigned)selected_slot / PATCH_SLOTS);
            char *out = append_number(page.rows[4].label + 1, selected_slot % PATCH_SLOTS, 3);
            append_text(append_text(out, " "), selected_name);
        }
        if (effective_voices < (unsigned)values[PARAM_POLY])
            page.hint = limit_reason;
    }
    render_settings(&page);
}
