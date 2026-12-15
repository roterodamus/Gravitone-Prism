/* SPDX-License-Identifier: GPL-3.0-only */
/* Coordinates and palette follow docs/design/gravitone_ui_assets/layout.json. */
enum {
    PANEL_WIDTH = 240, PANEL_HEIGHT = 240,
    COLUMN_LEFT = 10, COLUMN_WIDTH = 55, COLUMN_TOP = 66, COLUMN_BOTTOM = 230,
    COLUMN_CENTER = 27,
    VALUE_TOP = 72, VALUE_BASELINE = 94, VALUE_LIMIT = 51,
    INDICATOR_TOP = 105, INDICATOR_WIDTH = 35,
    NAME_X = 43, NAME_BOTTOM = 224, NAME_LIMIT = 90,
    OPTION_X = 19, OPTION_BOTTOM = 222, OPTION_LIMIT = 84,
    BAR_LEFT = 7, BAR_BOTTOM = 217, BAR_SEGMENTS = 12, BAR_PITCH = 7,
    BAR_WIDTH = 14, BAR_HEIGHT = 5,
    CPU_TEXT_X = 29, CPU_BASELINE = 16,
    HEADER_CENTER = 120, GLOBAL_BASELINE = 17, TITLE_BASELINE = 42,
    PATCH_X = 10, PATCH_BASELINE = 58, LOCAL_X = 230, PATCH_LIMIT = 164,
    BATTERY_X = 204, BATTERY_Y = 6, BATTERY_WIDTH = 22, BATTERY_HEIGHT = 11,
    CELL_X = 206, CELL_Y = 8, CELL_PITCH = 6, CELL_WIDTH = 5, CELL_HEIGHT = 7, FOOTER_BASELINE = 240,
};

#define PANEL_BG RGB(201, 204, 184)
#define PANEL_INK RGB(26, 26, 26)
#define PANEL_LIT RGB(17, 17, 17)
#define CPU_WARNING RGB(161, 23, 23)
#define BATTERY_GHOST RGB(177, 180, 162)

static const uint16_t column_colors[] = {RGB(242, 140, 40), RGB(58, 120, 184), RGB(63, 155, 74), RGB(181, 83, 63)};
static const uint16_t column_ghosts[] = {RGB(213, 124, 37), RGB(53, 107, 162), RGB(57, 137, 67), RGB(160, 74, 57)};

struct panel_glyph { uint16_t offset; uint8_t advance; int8_t x, y; uint8_t width, height; };
struct panel_font { const struct panel_glyph *glyphs; const uint8_t *bits; };
struct panel_key { int8_t x, y; uint8_t width, height; const uint16_t *pixels; };
#include "../../build/Tiny5-Regular.h"
#include "../../build/Bitcount_SmallSquares.h"

enum panel_type { PANEL_EMPTY, PANEL_PERCENT, PANEL_ENUM, PANEL_NUMBER, PANEL_DISABLED };
struct panel_parameter {
    const char *name;
    const char *option_group, *option_name;
    char value[16], option[16];
    uint8_t type, segments, wave;
};
struct panel_envelope {
    float time[6], sustain, slope[3];
    unsigned type, loop;
};
struct parameter_page {
    const char *title;
    char patch[24], global[12], local[12], footer[48];
    int battery, popup_value;
    unsigned star, popup;
    unsigned cpu, low_blink, xrun;
    struct panel_parameter columns[4];
    struct panel_envelope envelope;
};

static struct parameter_page panel_previous;
static int parameter_page_visible;
static int panel_x, panel_y;

static const struct panel_glyph *panel_glyph(const struct panel_font *font, unsigned char ch)
{
    return &font->glyphs[(ch < 32 || ch > 126 ? '?' : ch) - 32];
}

enum panel_align { PANEL_LEFT, PANEL_CENTER, PANEL_RIGHT };

static int panel_text_width(const struct panel_font *font, const char *text)
{
    int width = 0;
    for (; *text; text++)
        width += panel_glyph(font, *text)->advance;
    return width;
}

static void panel_text_tracked(const struct panel_font *font, const char *text, int x, int baseline,
                               int limit, enum panel_align align, int rotated, uint16_t color, int tracking)
{
    int width = 0, advance = 0;
    unsigned count = 0;
    for (; text[count]; count++) {
        const struct panel_glyph *g = panel_glyph(font, text[count]);
        int extent = g->x + g->width;
        if (extent < g->advance)
            extent = g->advance;
        if (advance + extent > limit)
            break;
        width = advance + g->advance;
        advance = width + tracking;
    }
    int pen = align == PANEL_CENTER ? -(width + 1) / 2 : align == PANEL_RIGHT ? -width : 0;
    for (unsigned i = 0; i < count; i++) {
        const struct panel_glyph *g = panel_glyph(font, text[i]);
        const uint8_t *bits = font->bits + g->offset;
        for (unsigned row = 0; row < g->height; row++) {
            if (baseline == FOOTER_BASELINE && baseline + g->y + (int)row < COLUMN_BOTTOM)
                continue;
            for (unsigned col = 0; col < g->width; col++) {
                unsigned bit = row * g->width + col;
                if (bits[bit / 8] & (128u >> (bit % 8))) {
                    int u = pen + g->x + (int)col, v = g->y + (int)row;
                    cv_pset(x + (rotated ? v : u) - panel_x,
                            baseline + (rotated ? -u - 1 : v) - panel_y, color);
                }
            }
        }
        pen += g->advance + tracking;
    }
}

static void panel_text(const struct panel_font *font, const char *text, int x, int baseline,
                       int limit, enum panel_align align, int rotated, uint16_t color)
{
    panel_text_tracked(font, text, x, baseline, limit, align, rotated, color, 0);
}

static void panel_rect(int x, int y, int w, int h, uint16_t color)
{
    cv_rect(x - panel_x, y - panel_y, w, h, color);
}

static void panel_outline(int x, int y, int w, int h, uint16_t color)
{
    panel_rect(x, y, w, 1, color);
    panel_rect(x, y + h - 1, w, 1, color);
    panel_rect(x, y + 1, 1, h - 2, color);
    panel_rect(x + w - 1, y + 1, 1, h - 2, color);
}

static void draw_cpu(unsigned cpu, unsigned xrun)
{
    char text[14];
    append_text(append_number(text, (int)cpu, 1), "%");
    panel_outline(13, 7, 9, 9, PANEL_INK);
    panel_rect(15, 9, 5, 5, PANEL_INK);
    for (int pin = 0; pin < 2; pin++) {
        panel_rect(15 + 4*pin, 4, 1, 3, PANEL_INK);
        panel_rect(15 + 4*pin, 16, 1, 3, PANEL_INK);
        panel_rect(10, 9 + 4*pin, 3, 1, PANEL_INK);
        panel_rect(22, 9 + 4*pin, 3, 1, PANEL_INK);
    }
    panel_text(&tiny16, text, CPU_TEXT_X, CPU_BASELINE, 56, PANEL_LEFT, 0, xrun ? CPU_WARNING : PANEL_INK);
}

static void draw_battery(int battery, unsigned low_blink)
{
    if (!low_blink) {
        panel_outline(BATTERY_X, BATTERY_Y, BATTERY_WIDTH, BATTERY_HEIGHT, PANEL_INK);
        panel_rect(226, 9, 3, 5, PANEL_INK);
    }
    for (int cell = 0; cell < 3; cell++)
        panel_rect(CELL_X + cell * CELL_PITCH, CELL_Y, CELL_WIDTH, CELL_HEIGHT,
                   cell < battery ? PANEL_LIT : BATTERY_GHOST);
}

static void draw_global_counter(const struct parameter_page *page)
{
    panel_text(&tiny16, page->global, HEADER_CENTER, GLOBAL_BASELINE, 110, PANEL_CENTER, 0, PANEL_INK);
    if (page->star)
        panel_text(&tiny16, "*", HEADER_CENTER + panel_text_width(&tiny16, page->global) / 2 + 5,
                   GLOBAL_BASELINE, 14, PANEL_LEFT, 0, PANEL_INK);
}

static void draw_header(const struct parameter_page *page)
{
    draw_cpu(page->cpu, page->xrun);
    draw_battery(page->battery, page->low_blink);
    draw_global_counter(page);
    panel_text(&tiny24, page->title, HEADER_CENTER, TITLE_BASELINE, 220, PANEL_CENTER, 0, PANEL_INK);
    panel_text(&tiny16, page->patch, PATCH_X, PATCH_BASELINE, PATCH_LIMIT, PANEL_LEFT, 0, PANEL_INK);
    panel_text(&tiny16, page->local, LOCAL_X, PATCH_BASELINE, 54, PANEL_RIGHT, 0, PANEL_INK);
}

static int column_x(unsigned index)
{
    return COLUMN_LEFT + COLUMN_WIDTH * (int)index;
}

static void draw_column_frame(unsigned index)
{
    int x = column_x(index);
    panel_rect(x, COLUMN_TOP, COLUMN_WIDTH, COLUMN_BOTTOM - COLUMN_TOP, column_colors[index]);
}

static void draw_param_percent(unsigned index, const struct panel_parameter *p)
{
    int x = column_x(index);
    for (int i = 0; i < BAR_SEGMENTS; i++)
        panel_rect(x + BAR_LEFT, BAR_BOTTOM - i * 9, BAR_WIDTH, BAR_HEIGHT,
                   i < p->segments ? PANEL_LIT : column_ghosts[index]);
}

static void draw_destination_line(const char *text, int x)
{
    int width = panel_text_width(&tiny16, text);
    int gaps = -1;
    for (const char *ch = text; *ch; ch++)
        gaps++;
    int tracking = width > OPTION_LIMIT && gaps > 0
        ? -(width - OPTION_LIMIT + gaps - 1) / gaps : 0;
    panel_text_tracked(&tiny16, text, x, OPTION_BOTTOM, OPTION_LIMIT, PANEL_LEFT, 1, PANEL_INK, tracking);
}

#include "parameter_graphics.h"

static void draw_param_enum(unsigned index, const struct panel_parameter *p)
{
    if (p->wave)
        draw_wave_icon(column_x(index), p->wave);
    if (p->option_group) {
        int x = column_x(index);
        draw_destination_line(p->option_group, x + 17);
        draw_destination_line(p->option_name, x + 30);
        return;
    }
    panel_text(&tiny16, p->option, column_x(index) + OPTION_X, OPTION_BOTTOM,
               OPTION_LIMIT, PANEL_LEFT, 1, PANEL_INK);
}

static void draw_param_indicator(unsigned index, const struct panel_parameter *p)
{
    if (p->type == PANEL_ENUM)
        draw_param_enum(index, p);
    else if (p->type == PANEL_PERCENT || p->type == PANEL_NUMBER)
        draw_param_percent(index, p);
}

static void draw_param_value(unsigned index, const struct panel_parameter *p)
{
    const struct panel_font *font = panel_text_width(&tiny24, p->value) <= VALUE_LIMIT ? &tiny24 : &tiny16;
    /* Large destination indices can still need one native pixel less between glyphs. */
    int tracking = font == &tiny16 && panel_text_width(font, p->value) > VALUE_LIMIT ? -2 : 0;
    panel_text_tracked(font, p->value, column_x(index) + COLUMN_CENTER,
                       VALUE_BASELINE, VALUE_LIMIT, PANEL_CENTER, 0, PANEL_INK, tracking);
}

static void draw_param_name(unsigned index, const struct panel_parameter *p)
{
    if (p->name)
        panel_text(&tiny16, p->name, column_x(index) + NAME_X, NAME_BOTTOM,
                   NAME_LIMIT, PANEL_LEFT, 1, PANEL_INK);
}

static void draw_footer(const struct parameter_page *page)
{
    panel_text(&tiny16, page->footer, 10, FOOTER_BASELINE, 220, PANEL_LEFT, 0, PANEL_INK);
}

static void panel_region(int x, int y, int w, int h, uint16_t fill)
{
    cv_begin((unsigned)w, (unsigned)h, fill);
    panel_x = x;
    panel_y = y;
}

static void panel_flush(void)
{
    cv_blit((unsigned)panel_x, (unsigned)panel_y);
}

static int panel_text_equal(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void draw_panel_modal(int x, int y, int width, int height, uint16_t paper, uint16_t ink)
{
    panel_rect(x, y, width, height, paper);
    panel_outline(x + 3, y + 3, width - 6, height - 6, ink);
}

static void draw_algorithm_popup(const struct parameter_page *page)
{
    enum { X = 24, Y = 82, WIDTH = 192, HEIGHT = 76,
           BAR_X = HEADER_CENTER - ((BAR_SEGMENTS - 1) * BAR_PITCH + BAR_HEIGHT) / 2 };
    unsigned mode = page->popup - 1u;
    int value = page->popup_value;
    int macro = mode >= ALGO_MACRO_1 && mode < ALGO_MOD_WHEEL;
    unsigned palette = macro ? mode - ALGO_MACRO_1 : 0u;
    uint16_t paper = macro ? column_colors[palette] : RGB(0, 0, 0);
    uint16_t ink = macro ? PANEL_INK : RGB(255, 255, 255);
    char text[16];
    panel_region(X, Y, WIDTH, HEIGHT, paper);
    draw_panel_modal(X, Y, WIDTH, HEIGHT, paper, ink);
    panel_text(&tiny24, param_global_algorithm_labels[mode], HEADER_CENTER,
               Y + (mode == ALGO_BPM ? 32 : 28), 170, PANEL_CENTER, 0, ink);
    char *end = append_number(text, value, 1);
    append_text(end, mode == ALGO_BPM ? " BPM" : mode == ALGO_MOD_WHEEL ? "/127" : "%");
    panel_text(&tiny16, text, HEADER_CENTER, Y + (mode == ALGO_BPM ? 56 : 49),
               170, PANEL_CENTER, 0, ink);
    if (mode != ALGO_BPM) {
        int max = macro ? 100 : 127;
        int filled = (BAR_SEGMENTS * value + max / 2) / max;
        uint16_t lit = macro ? PANEL_LIT : ink;
        uint16_t ghost = macro ? column_ghosts[palette] : RGB(65, 65, 65);
        for (int i = 0; i < BAR_SEGMENTS; i++)
            panel_rect(BAR_X + i * BAR_PITCH, Y + 56, BAR_HEIGHT, BAR_WIDTH, i < filled ? lit : ghost);
    }
    panel_flush();
}

static void draw_envelope_control(unsigned index, const struct panel_parameter *p)
{
    if (!p->name)
        return;
    int center = column_x(index) + COLUMN_CENTER;
    int choice = p->type == PANEL_ENUM;
    panel_text_tracked(&tiny16, p->name, center, choice ? 188 : 196, 51, PANEL_CENTER, 0, PANEL_INK,
                       panel_text_width(&tiny16, p->name) > 51 ? -2 : 0);
    panel_text(&tiny16, p->value, center, choice ? 204 : 220, 51, PANEL_CENTER, 0, PANEL_INK);
    if (choice)
        panel_text_tracked(&tiny16, p->option, center, 220, 51, PANEL_CENTER, 0, PANEL_INK,
                           panel_text_width(&tiny16, p->option) > 51 ? -2 : 0);
}

static void render_parameter_page(const struct parameter_page *page)
{
    const struct parameter_page *old = &panel_previous;
    int envelope_changed = page->envelope.type &&
        (memcmp(&page->envelope, &old->envelope, sizeof page->envelope) ||
         memcmp(page->columns, old->columns, sizeof page->columns));
    if (!parameter_page_visible || envelope_changed || (old->popup && !page->popup) || !panel_text_equal(page->title, old->title)) {
        panel_region(0, 0, PANEL_WIDTH, PANEL_HEIGHT, PANEL_BG);
        draw_header(page);
        for (unsigned i = 0; i < 4; i++) {
            draw_column_frame(i);
            if (page->envelope.type) {
                draw_envelope_control(i, &page->columns[i]);
            } else {
                draw_param_name(i, &page->columns[i]);
                draw_param_value(i, &page->columns[i]);
                draw_param_indicator(i, &page->columns[i]);
            }
        }
        if (page->envelope.type)
            draw_envelope(&page->envelope);
        draw_footer(page);
        panel_flush();
    } else {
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
        if (page->star != old->star || !panel_text_equal(page->global, old->global)) {
            panel_region(85, 3, 96, 18, PANEL_BG);
            draw_global_counter(page);
            panel_flush();
        }
        if (!panel_text_equal(page->patch, old->patch)) {
            panel_region(0, 45, 174, COLUMN_TOP - 45, PANEL_BG);
            panel_text(&tiny16, page->patch, PATCH_X, PATCH_BASELINE, PATCH_LIMIT, PANEL_LEFT, 0, PANEL_INK);
            panel_flush();
        }
        if (!panel_text_equal(page->local, old->local)) {
            panel_region(174, 45, PANEL_WIDTH - 174, COLUMN_TOP - 45, PANEL_BG);
            panel_text(&tiny16, page->local, LOCAL_X, PATCH_BASELINE, 54, PANEL_RIGHT, 0, PANEL_INK);
            panel_flush();
        }
        for (unsigned i = 0; !page->envelope.type && i < 4; i++) {
            const struct panel_parameter *p = &page->columns[i], *previous = &old->columns[i];
            int x = column_x(i);
            if (p->name != previous->name) {
                panel_region(x, VALUE_TOP, COLUMN_WIDTH, COLUMN_BOTTOM - VALUE_TOP, column_colors[i]);
                draw_param_name(i, p);
                draw_param_value(i, p);
                draw_param_indicator(i, p);
                panel_flush();
                continue;
            }
            if (!panel_text_equal(p->value, previous->value)) {
                panel_region(x, VALUE_TOP, COLUMN_WIDTH, INDICATOR_TOP - VALUE_TOP, column_colors[i]);
                draw_param_value(i, p);
                panel_flush();
            }
            if (p->option_group != previous->option_group || p->option_name != previous->option_name ||
                p->wave != previous->wave || p->segments != previous->segments || p->type != previous->type || !panel_text_equal(p->option, previous->option)) {
                panel_region(x, INDICATOR_TOP, p->wave || previous->wave ? COLUMN_WIDTH : INDICATOR_WIDTH,
                             COLUMN_BOTTOM - INDICATOR_TOP, column_colors[i]);
                draw_param_indicator(i, p);
                draw_param_name(i, p);
                panel_flush();
            }
        }
        if (!panel_text_equal(page->footer, old->footer)) {
            panel_region(0, COLUMN_BOTTOM, PANEL_WIDTH, PANEL_HEIGHT - COLUMN_BOTTOM, PANEL_BG);
            draw_footer(page);
            panel_flush();
        }
    }
    if (page->popup)
        draw_algorithm_popup(page);
    panel_previous = *page;
    parameter_page_visible = 1;
}
