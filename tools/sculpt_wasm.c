/* SPDX-License-Identifier: GPL-3.0-only */
#include <string.h>
#include "plat.h"
#include "fastmath.h"
#include "engine/params_generated.h"
#include "engine/synth.h"
#include "src/controls.h"
#include "src/fx.h"
#include "src/patch/sculpt.h"

static int32_t a[PARAM_COUNT], b[PARAM_COUNT], result[PARAM_COUNT];

int32_t *sculpt_buffer(unsigned slot)
{
    return slot == 0 ? a : slot == 1 ? b : result;
}

int sculpt_run(unsigned operation, unsigned amount, uint32_t seed)
{
    if (amount > 100)
        return 0;
    if (operation == 2) {
        sculpt_morph(result, a, b, amount);
        return 1;
    }
    return sculpt_generate(result, a, amount, operation == 1, &seed);
}

unsigned sculpt_estimate(unsigned slot, unsigned single_core)
{
    return sculpt_capacity(sculpt_buffer(slot), single_core);
}
