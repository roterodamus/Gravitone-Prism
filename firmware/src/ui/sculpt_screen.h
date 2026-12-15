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

static void sculpt_announce(void)
{
    char text[32];
    if (sculpt.row == SCULPT_RANDOM)
        append_number(append_text(text, "DEPTH "), (int)sculpt.depth, 1);
    else if (sculpt.row == SCULPT_COMPARE)
        append_text(text, sculpt.preview ? "STORED B" : "EDIT A");
    else if (sculpt.row == SCULPT_MORPH)
        append_number(append_text(text, "AMOUNT "), (int)sculpt.amount, 1);
    else
        append_text(text, "PLAY TO APPLY");
    app_say(sculpt_names[sculpt.row], text);
}

static void sculpt_target_label(char out[24])
{
    unsigned bank = sculpt.target / PATCH_SLOTS;
    unsigned slot = sculpt.target % PATCH_SLOTS;
    preset_label(out, bank, slot, bank_data(bank));
    if (!out[4])
        append_text(out + 4, " INIT");
}

static void sculpt_input(int position, int edit, int target, uint32_t pressed)
{
    if (position) {
        sculpt_cancel();
        sculpt.row = (unsigned)clamp((int)sculpt.row + clamp(position, -4, 4), 0, SCULPT_COUNT - 1);
    }
    if (sculpt.row == SCULPT_RANDOM && edit)
        sculpt.depth = (unsigned)clamp((int)sculpt.depth + clamp(edit, -100, 100), 0, 100);
    int bank = (int)(sculpt.target / PATCH_SLOTS);
    int slot = (int)(sculpt.target % PATCH_SLOTS);
    bank += !!(pressed & (1u << B_OCTUP)) - !!(pressed & (1u << B_OCTDN));
    slot = (slot + target % PATCH_SLOTS + PATCH_SLOTS) % PATCH_SLOTS;
    unsigned next = (unsigned)clamp(bank, 0, NBANKS - 1) * PATCH_SLOTS + (unsigned)slot;
    int retarget = next != sculpt.target;
    sculpt.target = next;
    if (sculpt.row == SCULPT_MORPH && sculpt.preview && (retarget || edit)) {
        if (retarget)
            sculpt_read_slot((int)sculpt.target);
        sculpt.amount = (unsigned)clamp((int)sculpt.amount + clamp(edit, -100, 100), 0, 100);
        sculpt_morph(sculpt.work, sculpt.a, sculpt.b, sculpt.amount);
        sculpt_apply(sculpt.work, 1);
    }
    if (retarget) {
        char label[24] = {0};
        sculpt_target_label(label);
        app_say("MORPH TARGET", label);
    }
    if (pressed & (1u << B_PLAY)) {
        if (sculpt.row == SCULPT_COMPARE || sculpt.row == SCULPT_MORPH) {
            if (sculpt.preview) {
                if (sculpt.row == SCULPT_COMPARE)
                    sculpt_cancel();
                else {
                    sculpt.preview = 0;
                    sculpt.amount = 0;
                }
            } else {
                sculpt_snapshot();
                sculpt_read_slot(sculpt.row == SCULPT_COMPARE ? selected_slot : (int)sculpt.target);
                sculpt.preview = 1;
                if (sculpt.row == SCULPT_COMPARE)
                    sculpt_apply(sculpt.b, sculpt.dirty);
            }
        } else {
            sculpt_snapshot();
            sculpt.seed ^= music_ticks();
            if (sculpt_generate(sculpt.work, sculpt.a, sculpt.depth, sculpt.row == SCULPT_MUTATE, &sculpt.seed)) {
                if (memcmp(sculpt.work, sculpt.a, sizeof sculpt.a))
                    sculpt_apply(sculpt.work, 1);
                prism_ui.status = 0;
            } else {
                prism_ui.status = "VOICE BUDGET";
                prism_ui.redraw = 1;
                app_say("SCULPT", prism_ui.status);
                return;
            }
        }
    }
    if (position || edit || target || pressed) {
        prism_ui.redraw = 1;
        sculpt_announce();
    }
}
