/* SPDX-License-Identifier: GPL-3.0-only */
#include "../patch/sculpt_state.h"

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
