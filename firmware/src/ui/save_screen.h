/* SPDX-License-Identifier: GPL-3.0-only */
/* Geometry follows docs/gravitone_ui_assets/layout.json's Save Patch page. */
enum {
    SAVE_ROWS = 3, SAVE_TOP = 97, SAVE_DIVIDER_Y = 174, SAVE_SCROLL_SEGMENTS = 15,
    SAVE_NAME_Y = 70, SAVE_NAME_HEIGHT = 22, SAVE_NAME_X = 20, SAVE_NAME_BASELINE = 86,
    SAVE_NAME_LIMIT = 180, SAVE_CURSOR_Y = 74, SAVE_CURSOR_HEIGHT = 15,
    SAVE_MODAL_X = 24, SAVE_MODAL_Y = 90, SAVE_MODAL_WIDTH = 192, SAVE_MODAL_HEIGHT = 115,
};

struct save_page {
    unsigned bank, index, wrap_row, cursor, confirm, in_use;
    unsigned cpu, low_blink, xrun;
    int battery;
    const char *status;
    char name[17], rows[SAVE_ROWS][22];
};

static struct save_page save_previous;
static int save_page_visible;

static void draw_save_name(const struct save_page *page)
{
    const char *name = page->name;
    char current[] = {name[page->cursor], 0};
    int cursor_width = current[0] ? panel_text_width(&tiny16, current) : 8;
    int offset = 0;
    for (unsigned i = 0; i < page->cursor; i++)
        offset += panel_glyph(&tiny16, name[i])->advance;
    /* Scroll a glyph at a time so the complete cursor stays inside the field. */
    while (offset + cursor_width >= SAVE_NAME_LIMIT)
        offset -= panel_glyph(&tiny16, *name++)->advance;
    int cx = SAVE_NAME_X + offset;
    panel_rect(PRESET_LIST_X, SAVE_NAME_Y, PRESET_LIST_WIDTH, SAVE_NAME_HEIGHT, PANEL_BG);
    panel_text(&tiny16, name, SAVE_NAME_X, SAVE_NAME_BASELINE, SAVE_NAME_LIMIT, PANEL_LEFT, 0, PANEL_INK);
    panel_rect(cx - 1, SAVE_CURSOR_Y, cursor_width + 2, SAVE_CURSOR_HEIGHT, PANEL_LIT);
    panel_text(&tiny16, current, cx, SAVE_NAME_BASELINE, cursor_width, PANEL_LEFT, 0, PANEL_BG);
}

static void draw_save_status(const struct save_page *page)
{
    panel_text(&tiny16, page->in_use ? "IN USE" : "EMPTY", LOCAL_X, PATCH_BASELINE, 70, PANEL_RIGHT, 0, PANEL_INK);
}

static void draw_save_hints(const struct save_page *page)
{
    panel_text(&tiny16, "K1 CHAR K2 POS K3 SPC/DEL", 16, 190, 208, PANEL_LEFT, 0, PANEL_INK);
    panel_text(&tiny16, "OCT-/OCT+ BANK", 16, 205, 208, PANEL_LEFT, 0, PANEL_INK);
    panel_text(&tiny16, page->status ? page->status : "SAVE WRITE  HOME CANCEL",
               16, 220, 208, PANEL_LEFT, 0, PANEL_INK);
}

static void draw_save_contents(const struct save_page *page)
{
    draw_save_name(page);
    draw_bank_rows(page->rows, SAVE_ROWS, SAVE_TOP, page->wrap_row);
    draw_bank_scrollbar(page->bank, page->index, SAVE_SCROLL_SEGMENTS);
    draw_bank_divider(SAVE_DIVIDER_Y);
    draw_save_hints(page);
}

static void draw_save_modal(const struct save_page *page)
{
    panel_rect(SAVE_MODAL_X, SAVE_MODAL_Y, SAVE_MODAL_WIDTH, SAVE_MODAL_HEIGHT, PANEL_LIT);
    panel_outline(27, 93, 186, 109, PANEL_BG);
    panel_text(&tiny24, "OVERWRITE?", HEADER_CENTER, 118, 170, PANEL_CENTER, 0, PANEL_BG);
    panel_text(&tiny16, page->rows[1], HEADER_CENTER, 140, 180, PANEL_CENTER, 0, PANEL_BG);
    panel_text(&tiny16, "WITH", HEADER_CENTER, 155, 170, PANEL_CENTER, 0, PANEL_BG);
    panel_text(&tiny16, page->name, HEADER_CENTER, 170, 170, PANEL_CENTER, 0, PANEL_BG);
    panel_text(&tiny16, "SAVE YES  HOME NO", HEADER_CENTER, 192, 170, PANEL_CENTER, 0, PANEL_BG);
}

static void render_save_page(const struct save_page *page)
{
    const struct save_page *old = &save_previous;
    uint16_t color = column_colors[page->bank];
    if (!save_page_visible || page->bank != old->bank) {
        panel_region(0, 0, PANEL_WIDTH, PANEL_HEIGHT, PANEL_BG);
        draw_cpu(page->cpu, page->xrun);
        draw_battery(page->battery, page->low_blink);
        panel_text(&tiny24, "SAVE PATCH", HEADER_CENTER, TITLE_BASELINE, 220, PANEL_CENTER, 0, PANEL_INK);
        draw_bank_label(page->bank);
        draw_save_status(page);
        draw_bank_panel(color);
        draw_save_contents(page);
        if (page->confirm)
            draw_save_modal(page);
        panel_flush();
    } else {
        int rows_changed = page->index != old->index || memcmp(page->rows, old->rows, sizeof page->rows);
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
        if (page->in_use != old->in_use) {
            panel_region(160, 45, 80, COLUMN_TOP - 45, PANEL_BG);
            draw_save_status(page);
            panel_flush();
        }
        if (page->cursor != old->cursor || !panel_text_equal(page->name, old->name)) {
            panel_region(PRESET_LIST_X, SAVE_NAME_Y, PRESET_LIST_WIDTH, SAVE_NAME_HEIGHT, PANEL_BG);
            draw_save_name(page);
            panel_flush();
        }
        if (rows_changed) {
            panel_region(PRESET_LIST_X, SAVE_TOP - 2, PRESET_LIST_WIDTH, SAVE_DIVIDER_Y - (SAVE_TOP - 2), color);
            draw_bank_rows(page->rows, SAVE_ROWS, SAVE_TOP, page->wrap_row);
            panel_flush();
        }
        if (page->index != old->index) {
            panel_region(SCROLL_X, SCROLL_Y, SCROLL_WIDTH, (SAVE_SCROLL_SEGMENTS - 1) * BAR_PITCH + BAR_HEIGHT, color);
            draw_bank_scrollbar(page->bank, page->index, SAVE_SCROLL_SEGMENTS);
            panel_flush();
        }
        if (page->status != old->status) {
            panel_region(16, 206, 208, COLUMN_BOTTOM - 206, color);
            draw_save_hints(page);
            panel_flush();
        }
        if (page->confirm != old->confirm || (page->confirm && rows_changed)) {
            panel_region(SAVE_MODAL_X, SAVE_MODAL_Y, SAVE_MODAL_WIDTH, SAVE_MODAL_HEIGHT, color);
            if (page->confirm)
                draw_save_modal(page);
            else
                draw_save_contents(page);
            panel_flush();
        }
    }
    save_previous = *page;
    save_page_visible = 1;
}
