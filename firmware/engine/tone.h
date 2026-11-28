/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

struct prism_tone {
    float phase, envelope, master;
};

void prism_tone_render(struct prism_tone *tone, int32_t *lr, uint32_t n,
                       uint32_t master, int note, unsigned velocity, int level, int tune, int pan);
