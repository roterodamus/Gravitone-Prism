/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "engine/params_generated.h"
#include "engine/tone.h"

enum { PANEL_SOURCE = -1, MIDI_PER_BLOCK = 32 };
static const uint32_t settings_magic = 0x30535250u;
static int32_t values[PARAM_COUNT];
static uint32_t flash_jedec;
static struct prism_tone tone;
static struct {
    int note, source;
    unsigned velocity;
} current_note;
static struct {
    uint32_t keys, buttons, meter_at, cpu, xruns;
    int battery, charging;
    uint8_t key_notes[NKEYS];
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

void app_log(void (*line)(const char *text))
{
    static const char digits[] = "0123456789ABCDEF";
    char text[] = "PRISM FLASH 000000";
    for (unsigned i = 0; i < 6; i++)
        text[12 + i] = digits[(flash_jedec >> (20 - 4 * i)) & 15u];
    line(text);
}

static void play_note(int note, int source, unsigned velocity)
{
    if (velocity) {
        current_note.note = note;
        current_note.source = source;
        current_note.velocity = velocity;
    } else if (current_note.note == note && current_note.source == source) {
        current_note.velocity = 0;
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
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
        else if ((status & 0xF0u) == 0xB0u && (note == 120 || note == 123) && current_note.source == source)
            current_note.velocity = 0;
    }
    prism_tone_render(&tone, lr, n, master_q12, current_note.note, current_note.velocity,
                      values[PARAM_LEVEL], values[PARAM_TUNE], values[PARAM_PAN]);
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    current_note.velocity = 0;
    tone.envelope = 0.0f;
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
    memset(&tone, 0, sizeof tone);
    current_note.note = 69;
    current_note.velocity = 0;
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        values[i] = param_defs[i].def;
    restore_settings();
}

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

static void param_text(unsigned index, char *out)
{
    const plat_param_t *param = &param_defs[index];
    int value = (int)values[index];
    if (param->labels)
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
        play_note((int)note, PANEL_SOURCE, velocity);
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

void app_input_only(void)
{
    uint32_t buttons = plat_buttons();
    uint32_t pressed = buttons & ~prism_ui.buttons;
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
        open_page(0);
    for (unsigned i = 0; i < NE; i++) {
        int32_t turn = plat_enc((int)i);
        if (!turn)
            continue;
        if (prism_ui.ble_page && (i == EN_SELECT || i == EN_ALGO)) {
            btdev_choose(btdev_pick() + turn);
            prism_ui.redraw = 1;
            say_page();
        } else if (!prism_ui.ble_page && i == EN_SELECT) {
            int count = (int)PARAM_PAGE_COUNT;
            open_page((unsigned)(((int)prism_ui.page + turn % count + count) % count));
        } else if (!prism_ui.ble_page && i >= EN_K1) {
            unsigned index = param_knobs[prism_ui.page][i - EN_K1];
            char value[12];
            const plat_param_t *param = &param_defs[index];
            prism_ui.status = 0;
            int step = !param->labels && param->max - param->min > 30 && !(buttons & (1u << B_OCTUP)) ? 5 : 1;
            app_param_set(index, values[index] + step * clamp(turn, -32768, 32767));
            param_text(index, value);
            app_say(param->name, value);
        }
    }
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
    char *counter = append_number(text, (int)prism_ui.page + 1, 1);
    append_number(append_text(counter, "/"), PARAM_PAGE_COUNT, 1);
    if (!prism_ui.ble_page)
        cv_text(12, 36, &FONT_XS, text, C_GRAY);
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
            centered(x, 56, 108, &FONT_XS, param_defs[index].name, C_WHITE);
            param_text(index, text);
            centered(x, 56, 132, &FONT_XS, text, C_WHITE);
        }
        cv_text(12, 176, &FONT_XS, "SELECT PAGE    GLO BT MIDI", C_GRAY);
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
    if (!strcmp(what, "note"))
        *got = current_note.velocity ? current_note.note : -1;
    else if (!strcmp(what, "page"))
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
