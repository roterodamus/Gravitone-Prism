/* SPDX-License-Identifier: GPL-3.0-only */
struct setting_entry { uint16_t id; int16_t value; };
struct saved_settings {
    uint32_t magic;
    struct setting_entry params[PARAM_COUNT + SETTINGS_EXTRA_ENTRIES];
};

/* Only an explicit Device save may arm the next boot. Never read a patch
   or a live companion parameter to select the hardware clock. */
static int clock_saved, clock_choice;

int app_cpu_396(void)
{
    struct {
        uint32_t magic;
        struct setting_entry clock, lo, hi;
    } h;
    return plat_store_head(OBJ_SETTINGS, &h, sizeof h) == (int)sizeof h &&
           h.magic == settings_magic && h.clock.id == SETTINGS_CLOCK && h.clock.value == 396 &&
           h.lo.id == SETTINGS_BUILD_LO && h.hi.id == SETTINGS_BUILD_HI &&
           ((uint32_t)(uint16_t)h.lo.value | ((uint32_t)(uint16_t)h.hi.value << 16)) == FM1B_BUILD;
}

static void restore_settings(void)
{
    clock_choice = clock_saved = app_cpu_396();
    struct saved_settings saved;
    int bytes = plat_store_load(OBJ_SETTINGS, &saved, sizeof saved);
    if (bytes < 4 || bytes > (int)sizeof saved || bytes % 4 || saved.magic != settings_magic)
        return;
    int entries = (bytes - 4) / 4;
    unsigned build_words = 0;
    uint32_t build = 0;
    for (int entry = 0; entry < entries; entry++) {
        unsigned id = saved.params[entry].id;
        if (id == SETTINGS_BUILD_LO || id == SETTINGS_BUILD_HI) {
            unsigned word = id - SETTINGS_BUILD_LO;
            build_words |= 1u << word;
            build |= (uint32_t)(uint16_t)saved.params[entry].value << (word * 16u);
        }
    }
    int same_build = build_words == 3u && build == FM1B_BUILD;
    for (int entry = 0; entry < entries; entry++) {
        unsigned id = saved.params[entry].id;
        if (id >= SETTINGS_FAVORITE_BASE && id < SETTINGS_FAVORITE_BASE + FAVORITE_LIMIT) {
            restore_favorite((uint16_t)saved.params[entry].value);
            continue;
        }
        if (id == SETTINGS_SLOT_ID) {
            int slot = saved.params[entry].value;
            if (slot >= 0 && slot < NBANKS * PATCH_SLOTS)
                selected_slot = slot;
            continue;
        }
        if (id >= 0x8000u && id < 0x8000u + 120u) {
            for (unsigned i = 0; i < PARAM_COUNT; i++)
                if (param_defs[i].id == (uint16_t)saved.params[entry].value)
                    learned_cc[id - 0x8000u] = (uint16_t)(i + 1u);
            continue;
        }
        for (unsigned i = 0; i < PARAM_COUNT; i++) {
            if (param_defs[i].id == id) {
                if (same_build || i < PARAM_GLOBAL_CEILING || i > PARAM_GLOBAL_PM_PERF)
                    app_param_set(i, saved.params[entry].value);
                break;
            }
        }
    }
    prism_ui.dirty = 0;
}

static int save_settings(int write_patch)
{
    if (write_patch && patch_save_selected()) {
        prism_ui.status = "BANK SAVE FAILED";
        prism_ui.redraw = 1;
        app_say(prism_ui.status, "");
        return -1;
    }
    struct saved_settings saved = {.magic = settings_magic};
    unsigned entries = 0;
    saved.params[entries++] = (struct setting_entry){SETTINGS_CLOCK, clock_saved ? 396 : 360};
    saved.params[entries++] = (struct setting_entry){SETTINGS_BUILD_LO, (int16_t)(uint16_t)FM1B_BUILD};
    saved.params[entries++] = (struct setting_entry){SETTINGS_BUILD_HI, (int16_t)(uint16_t)(FM1B_BUILD >> 16)};
    uint32_t lock = plat_lock();
    for (unsigned i = 0; i < PARAM_COUNT; i++) {
        saved.params[entries++] = (struct setting_entry){param_defs[i].id, (int16_t)values[i]};
    }
    for (unsigned i = 0; i < 120; i++) {
        if (learned_cc[i]) {
            saved.params[entries].id = (uint16_t)(0x8000u + i);
            saved.params[entries++].value = (int16_t)param_defs[learned_cc[i] - 1u].id;
        }
    }
    if (selected_slot >= 0) {
        saved.params[entries].id = SETTINGS_SLOT_ID;
        saved.params[entries++].value = (int16_t)selected_slot;
    }
    for (unsigned i = 0; i < FAVORITE_LIMIT && favorite_ids[i]; i++) {
        saved.params[entries].id = (uint16_t)(SETTINGS_FAVORITE_BASE + i);
        saved.params[entries++].value = (int16_t)favorite_ids[i];
    }
    plat_unlock(lock);
    int status = plat_store_save(OBJ_SETTINGS, &saved, 4u + 4u * entries);
    if (status == 0) {
        prism_ui.dirty = 0;
        prism_ui.status = "SAVED";
    } else {
        prism_ui.status = selected_slot >= 0 ? "SETTINGS SAVE FAILED" : "SAVE FAILED";
    }
    prism_ui.redraw = 1;
    app_say(prism_ui.status, "");
    return status ? -2 : 0;
}
