/* SPDX-License-Identifier: GPL-3.0-only */
enum { SCULPT_RANDOM, SCULPT_MUTATE, SCULPT_COMPARE, SCULPT_MORPH, SCULPT_COUNT };
static const char *const sculpt_names[] = {"RANDOMIZE", "MUTATE", "COMPARE A/B", "MORPH"};
static struct {
    int32_t a[PARAM_COUNT], b[PARAM_COUNT], work[PARAM_COUNT];
    unsigned row, depth, amount, target, preview;
    int dirty;
    uint32_t seed;
} sculpt = {.depth = 50, .seed = 1};

static void sculpt_snapshot(void)
{
    uint32_t lock = plat_lock();
    memcpy(sculpt.a, values, sizeof sculpt.a);
    sculpt.dirty = prism_ui.dirty;
    plat_unlock(lock);
}

static void sculpt_read_slot(int slot)
{
    const uint8_t *header = slot >= 0 ? bank_data((unsigned)slot / PATCH_SLOTS) : 0;
    unsigned index = (unsigned)slot % PATCH_SLOTS;
    unsigned size = header ? slot_length(header, index) : 0;
    const uint8_t *data = size ? slot_data(header, index) : 0;
    patch_decode_values(sculpt.b, data && patch_valid(data, size) ? data : 0, size);
}

static void sculpt_apply(const int32_t *patch, int dirty)
{
    uint32_t lock = plat_lock();
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        if (!settings_parameter(i))
            values[i] = patch[i];
    patch_dirty = 1;
    prism_ui.chord_dirty = 1;
    prism_ui.dirty = dirty;
    prism_ui.redraw = 1;
    plat_unlock(lock);
}

static void sculpt_cancel(void)
{
    if (sculpt.preview)
        sculpt_apply(sculpt.a, sculpt.dirty);
    sculpt.preview = 0;
    sculpt.amount = 0;
}
