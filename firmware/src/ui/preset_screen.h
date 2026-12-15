/* SPDX-License-Identifier: GPL-3.0-only */
/* Geometry follows docs/design/gravitone_ui_assets/layout.json's preset menu. */
enum {
    PRESET_ROWS = 5, PRESET_CENTER_ROW = 2,
    PRESET_TOP = 69, PRESET_PITCH = 24, PRESET_TEXT_X = 20, PRESET_TEXT_Y = 16,
    PRESET_LIST_X = 14, PRESET_LIST_WIDTH = 192, PRESET_HIGHLIGHT_HEIGHT = 20,
    PRESET_DIVIDER_Y = 193, PRESET_FOOTER_X = 16, PRESET_FOOTER_Y = 217,
    SCROLL_X = 212, SCROLL_Y = 70, SCROLL_WIDTH = 14, SCROLL_SEGMENTS = 17,
    SCROLL_HEIGHT = (SCROLL_SEGMENTS - 1) * BAR_PITCH + BAR_HEIGHT,
};

struct preset_page {
    unsigned bank, index, wrap_row;
    unsigned cpu, low_blink, xrun;
    int battery;
    char rows[PRESET_ROWS][22];
};

static struct preset_page preset_previous;
static int preset_page_visible;

static void draw_bank_rows(const char rows[][22], unsigned count, int first_top, unsigned wrap_row)
{
    for (unsigned i = 0; i < count; i++) {
        int top = first_top + (int)i * PRESET_PITCH;
        int selected = i == count / 2u;
        if (selected)
            panel_rect(PRESET_LIST_X, top + 1, PRESET_LIST_WIDTH, PRESET_HIGHLIGHT_HEIGHT, PANEL_LIT);
        panel_text(&tiny16, rows[i], PRESET_TEXT_X, top + PRESET_TEXT_Y,
                   PRESET_LIST_X + PRESET_LIST_WIDTH - PRESET_TEXT_X,
                   PANEL_LEFT, 0, selected ? PANEL_BG : PANEL_INK);
    }
    if (wrap_row) {
        int y = first_top + (int)wrap_row * PRESET_PITCH - 2;
        for (int x = PRESET_LIST_X; x < PRESET_LIST_X + PRESET_LIST_WIDTH; x += 6)
            panel_rect(x, y, 4, 1, PANEL_INK);
    }
}

static void draw_bank_scrollbar(unsigned bank, unsigned index, unsigned segments)
{
    /* Five of 128 visible at a time gives the two-segment minimum thumb. */
    const unsigned thumb = 2;
    unsigned last = PATCH_SLOTS - 1u;
    unsigned top = (index * (segments - thumb) + last / 2u) / last;
    for (unsigned i = 0; i < segments; i++)
        panel_rect(SCROLL_X, SCROLL_Y + (int)i * BAR_PITCH, SCROLL_WIDTH, BAR_HEIGHT,
                   i >= top && i < top + thumb ? PANEL_LIT : column_ghosts[bank]);
}

static void draw_bank_label(unsigned bank)
{
    char label[] = "BANK A";
    label[5] += (char)bank;
    panel_text(&tiny16, label, PATCH_X, PATCH_BASELINE, 100, PANEL_LEFT, 0, PANEL_INK);
}

static void draw_bank_panel(uint16_t color)
{
    panel_rect(COLUMN_LEFT, COLUMN_TOP, COLUMN_WIDTH * NBANKS, COLUMN_BOTTOM - COLUMN_TOP, color);
}

static void draw_bank_divider(int y)
{
    panel_rect(PRESET_LIST_X, y, SCROLL_X + SCROLL_WIDTH - PRESET_LIST_X, 1, PANEL_INK);
}

static void render_preset_page(const struct preset_page *page)
{
    const struct preset_page *previous = &preset_previous;
    uint16_t color = column_colors[page->bank];
    if (!preset_page_visible || page->bank != previous->bank) {
        panel_region(0, 0, PANEL_WIDTH, PANEL_HEIGHT, PANEL_BG);
        draw_cpu(page->cpu, page->xrun);
        draw_battery(page->battery, page->low_blink);
        panel_text(&tiny24, "PRESETS", HEADER_CENTER, TITLE_BASELINE, 220, PANEL_CENTER, 0, PANEL_INK);
        draw_bank_label(page->bank);
        draw_bank_panel(color);
        draw_bank_rows(page->rows, PRESET_ROWS, PRESET_TOP, page->wrap_row);
        draw_bank_scrollbar(page->bank, page->index, SCROLL_SEGMENTS);
        draw_bank_divider(PRESET_DIVIDER_Y);
        panel_text(&tiny16, "OCT-/OCT+ BANK", PRESET_FOOTER_X, PRESET_FOOTER_Y, 200, PANEL_LEFT, 0, PANEL_INK);
        panel_flush();
    } else {
        if (page->index != previous->index || memcmp(page->rows, previous->rows, sizeof page->rows)) {
            panel_region(PRESET_LIST_X, PRESET_TOP - 2, PRESET_LIST_WIDTH, PRESET_DIVIDER_Y - (PRESET_TOP - 2), color);
            draw_bank_rows(page->rows, PRESET_ROWS, PRESET_TOP, page->wrap_row);
            panel_flush();
        }
        if (page->index != previous->index) {
            panel_region(SCROLL_X, SCROLL_Y, SCROLL_WIDTH, SCROLL_HEIGHT, color);
            draw_bank_scrollbar(page->bank, page->index, SCROLL_SEGMENTS);
            panel_flush();
        }
        if (page->cpu != previous->cpu || page->xrun != previous->xrun) {
            panel_region(27, 3, 58, 17, PANEL_BG);
            draw_cpu(page->cpu, page->xrun);
            panel_flush();
        }
        if (page->battery != previous->battery || page->low_blink != previous->low_blink) {
            panel_region(203, 5, 28, 14, PANEL_BG);
            draw_battery(page->battery, page->low_blink);
            panel_flush();
        }
    }
    preset_previous = *page;
    preset_page_visible = 1;
}
