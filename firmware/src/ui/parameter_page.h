/* SPDX-License-Identifier: GPL-3.0-only */
/* Coordinates and palette follow docs/gravitone_ui_assets/layout.json. */
enum {
    PANEL_WIDTH = 240, PANEL_HEIGHT = 240,
    COLUMN_LEFT = 10, COLUMN_WIDTH = 55, COLUMN_TOP = 66, COLUMN_BOTTOM = 230,
    KEY_BASELINE = 102, VALUE_TOP = 109, VALUE_BASELINE = 124,
    INDICATOR_TOP = 135, INDICATOR_WIDTH = 27,
    NAME_X = 43, NAME_BOTTOM = 224, OPTION_X = 19, OPTION_BOTTOM = 222, OPTION_LIMIT = 84,
    BAR_LEFT = 7, BAR_BOTTOM = 217, BAR_SEGMENTS = 12, BAR_PITCH = 7,
    BAR_WIDTH = 14, BAR_HEIGHT = 5,
};

#define PANEL_BG RGB(201, 204, 184)
#define PANEL_INK RGB(26, 26, 26)
#define PANEL_LIT RGB(17, 17, 17)
#define CPU_WARNING RGB(161, 23, 23)
#define BATTERY_GHOST RGB(178, 180, 163)

static const uint16_t column_colors[] = {RGB(242, 140, 40), RGB(58, 120, 184), RGB(63, 155, 74), RGB(181, 83, 63)};
static const uint16_t column_ghosts[] = {RGB(212, 123, 36), RGB(52, 106, 162), RGB(56, 137, 66), RGB(159, 74, 57)};

struct panel_glyph { uint16_t offset, advance; int8_t x, y; uint8_t width, height; };
struct panel_font { const struct panel_glyph *glyphs; const uint8_t *bits; const char *keys; };
#include "../../build/LCDDot_Regular_fixed.h"
#include "../../build/Bitcount_SmallSquares.h"

enum panel_type { PANEL_EMPTY, PANEL_PERCENT, PANEL_ENUM, PANEL_NUMBER, PANEL_DISABLED };
struct panel_parameter {
    const char *name;
    char value[16], option[16];
    uint8_t type, segments;
};
struct parameter_page {
    const char *title;
    char patch[24], global[12], local[12], footer[48];
    int battery;
    unsigned cpu, low_blink, xrun;
    struct panel_parameter columns[4];
};

static struct parameter_page panel_previous;
static int parameter_page_visible;
static int panel_x, panel_y;

static const struct panel_glyph *panel_glyph(const struct panel_font *font, unsigned char ch)
{
    if (font->keys) {
        for (unsigned i = 0; font->keys[i]; i++)
            if (font->keys[i] == ch)
                return &font->glyphs[i];
        return &font->glyphs[0];
    }
    return &font->glyphs[(ch < 32 || ch > 126 ? '?' : ch) - 32];
}

enum panel_align { PANEL_LEFT, PANEL_CENTER, PANEL_RIGHT };

static void panel_text(const struct panel_font *font, const char *text, int x, int baseline,
                       int limit, enum panel_align align, int rotated, uint16_t color)
{
    int width = 0;
    unsigned count = 0;
    for (; text[count]; count++) {
        const struct panel_glyph *g = panel_glyph(font, text[count]);
        int extent = g->x + g->width;
        int advance = (g->advance + 63) / 64;
        if (extent < advance)
            extent = advance;
        if (width + extent * 64 > limit * 64)
            break;
        width += g->advance;
    }
    int pen = align == PANEL_CENTER ? -width / 2 : align == PANEL_RIGHT ? -width : 0;
    for (unsigned i = 0; i < count; i++) {
        const struct panel_glyph *g = panel_glyph(font, text[i]);
        int left = (pen + 32) >> 6;
        const uint8_t *bits = font->bits + g->offset;
        for (unsigned row = 0; row < g->height; row++) {
            for (unsigned col = 0; col < g->width; col++) {
                unsigned bit = row * g->width + col;
                if (bits[bit / 8] & (128u >> (bit % 8))) {
                    int u = left + g->x + (int)col, v = g->y + (int)row;
                    cv_pset(x + (rotated ? v : u) - panel_x,
                            baseline + (rotated ? -u - 1 : v) - panel_y, color);
                }
            }
        }
        pen += g->advance;
    }
}

static void panel_rect(int x, int y, int w, int h, uint16_t color)
{
    cv_rect(x - panel_x, y - panel_y, w, h, color);
}

static void panel_outline(int x, int y, int w, int h)
{
    panel_rect(x, y, w, 1, PANEL_INK);
    panel_rect(x, y + h - 1, w, 1, PANEL_INK);
    panel_rect(x, y + 1, 1, h - 2, PANEL_INK);
    panel_rect(x + w - 1, y + 1, 1, h - 2, PANEL_INK);
}

static void draw_cpu(const struct parameter_page *page)
{
    char text[14];
    append_text(append_number(text, (int)page->cpu, 1), "%");
    panel_outline(13, 7, 9, 9);
    panel_rect(16, 10, 4, 4, PANEL_INK);
    for (int pin = 0; pin < 2; pin++) {
        panel_rect(15 + 4*pin, 4, 1, 3, PANEL_INK);
        panel_rect(15 + 4*pin, 16, 1, 3, PANEL_INK);
        panel_rect(10, 9 + 4*pin, 3, 1, PANEL_INK);
        panel_rect(22, 9 + 4*pin, 3, 1, PANEL_INK);
    }
    panel_text(&lcd10, text, 29, 16, 56, PANEL_LEFT, 0, page->xrun ? CPU_WARNING : PANEL_INK);
}

static void draw_battery(const struct parameter_page *page)
{
    if (!page->low_blink) {
        panel_outline(204, 6, 22, 11);
        panel_rect(226, 9, 3, 5, PANEL_INK);
    }
    for (int cell = 0; cell < 3; cell++)
        panel_rect(206 + cell * 6, 8, 5, 7, cell < page->battery ? PANEL_INK : BATTERY_GHOST);
}

static void draw_header(const struct parameter_page *page)
{
    draw_cpu(page);
    draw_battery(page);
    panel_text(&lcd12, page->global, 120, 17, 110, PANEL_CENTER, 0, PANEL_INK);
    panel_text(&lcd19, page->title, 120, 42, 220, PANEL_CENTER, 0, PANEL_INK);
    panel_text(&lcd12, page->patch, 10, 58, 162, PANEL_LEFT, 0, PANEL_INK);
    panel_text(&lcd12, page->local, 230, 58, 54, PANEL_RIGHT, 0, PANEL_INK);
}

static int column_x(unsigned index)
{
    return COLUMN_LEFT + COLUMN_WIDTH * (int)index;
}

static void draw_column_frame(unsigned index)
{
    int x = column_x(index);
    char key[] = {'K', (char)('1' + index), 0};
    panel_rect(x, COLUMN_TOP, COLUMN_WIDTH, COLUMN_BOTTOM - COLUMN_TOP, column_colors[index]);
    panel_text(&key30, key, x + COLUMN_WIDTH / 2 + 1, KEY_BASELINE, COLUMN_WIDTH, PANEL_CENTER, 0, PANEL_INK);
}

static void draw_param_percent(unsigned index, const struct panel_parameter *p)
{
    int x = column_x(index);
    for (int i = 0; i < BAR_SEGMENTS; i++)
        panel_rect(x + BAR_LEFT, BAR_BOTTOM - i * BAR_PITCH, BAR_WIDTH, BAR_HEIGHT,
                   i < p->segments ? PANEL_LIT : column_ghosts[index]);
}

static void draw_param_enum(unsigned index, const struct panel_parameter *p)
{
    panel_text(&lcd13, p->option, column_x(index) + OPTION_X, OPTION_BOTTOM,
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
    panel_text(&lcd15, p->value, column_x(index) + COLUMN_WIDTH / 2 + 1,
               VALUE_BASELINE, COLUMN_WIDTH - 2, PANEL_CENTER, 0, PANEL_INK);
}

static void draw_param_name(unsigned index, const struct panel_parameter *p)
{
    if (p->name)
        panel_text(&lcd13, p->name, column_x(index) + NAME_X, NAME_BOTTOM,
                   94, PANEL_LEFT, 1, PANEL_INK);
}

static void draw_footer(const struct parameter_page *page)
{
    panel_text(&lcd10, page->footer, 10, 238, 220, PANEL_LEFT, 0, PANEL_INK);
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

static void render_parameter_page(const struct parameter_page *page)
{
    const struct parameter_page *old = &panel_previous;
    if (!parameter_page_visible || !panel_text_equal(page->title, old->title)) {
        panel_region(0, 0, PANEL_WIDTH, PANEL_HEIGHT, PANEL_BG);
        draw_header(page);
        for (unsigned i = 0; i < 4; i++) {
            draw_column_frame(i);
            draw_param_name(i, &page->columns[i]);
            draw_param_value(i, &page->columns[i]);
            draw_param_indicator(i, &page->columns[i]);
        }
        draw_footer(page);
        panel_flush();
    } else {
        if (page->cpu != old->cpu || page->xrun != old->xrun) {
            panel_region(27, 3, 58, 17, PANEL_BG);
            draw_cpu(page);
            panel_flush();
        }
        if (page->battery != old->battery || page->low_blink != old->low_blink) {
            panel_region(203, 5, 28, 14, PANEL_BG);
            draw_battery(page);
            panel_flush();
        }
        if (!panel_text_equal(page->global, old->global)) {
            panel_region(85, 3, 96, 18, PANEL_BG);
            panel_text(&lcd12, page->global, 120, 17, 110, PANEL_CENTER, 0, PANEL_INK);
            panel_flush();
        }
        if (!panel_text_equal(page->patch, old->patch)) {
            panel_region(0, 45, 174, COLUMN_TOP - 45, PANEL_BG);
            panel_text(&lcd12, page->patch, 10, 58, 162, PANEL_LEFT, 0, PANEL_INK);
            panel_flush();
        }
        if (!panel_text_equal(page->local, old->local)) {
            panel_region(174, 45, PANEL_WIDTH - 174, COLUMN_TOP - 45, PANEL_BG);
            panel_text(&lcd12, page->local, 230, 58, 54, PANEL_RIGHT, 0, PANEL_INK);
            panel_flush();
        }
        for (unsigned i = 0; i < 4; i++) {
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
            if (p->segments != previous->segments || p->type != previous->type || !panel_text_equal(p->option, previous->option)) {
                panel_region(x, INDICATOR_TOP, INDICATOR_WIDTH, COLUMN_BOTTOM - INDICATOR_TOP, column_colors[i]);
                draw_param_indicator(i, p);
                panel_flush();
            }
        }
        if (!panel_text_equal(page->footer, old->footer)) {
            panel_region(0, COLUMN_BOTTOM, PANEL_WIDTH, PANEL_HEIGHT - COLUMN_BOTTOM, PANEL_BG);
            draw_footer(page);
            panel_flush();
        }
    }
    panel_previous = *page;
    parameter_page_visible = 1;
}
