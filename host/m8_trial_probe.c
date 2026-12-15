/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86intrin.h>
#include "synth.h"

enum { FRAMES = 256, WARMUP = 32, BLOCKS = 2048 };

static struct prism_controls fixture(unsigned model)
{
    struct prism_controls c = {
        .sustain = 100, .cutoff = 83, .resonance = 75, .drive = 25, .limit = 6, .unison = 1,
    };
    for (unsigned k = 0; k < PRISM_OSCS; k++) {
        c.osc[k].wave = model == 0 ? PRISM_FORMANT : PRISM_SINE;
        c.osc[k].level = model == 2 && k != 0 ? 0 : 45;
        c.osc[k].p1 = 58;
        c.osc[k].p2 = 72;
    }
    switch (model) {
    case 1:
        c.filter[0].env_amt = 52;
        c.filter_adsr[0] = 25;
        c.filter_adsr[1] = 65;
        c.filter_adsr[2] = 30;
        break;
    case 2:
        c.fm_amount[0][1] = 100;
        break;
    case 3:
        c.dist_type = PRISM_HARD;
        c.dist_amount = 80;
        c.dist_mix = 80;
        break;
    }
    return c;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    unsigned model = (unsigned)atoi(argv[1]);
    if (model > 3)
        return 2;
    int spectrum = argc == 4 && !strcmp(argv[2], "spectrum");
    struct prism_controls c = fixture(model);
    if (spectrum) {
        c.osc[1].level = c.osc[2].level = 0;
        c.osc[1].coarse = 12;
        c.cutoff = 100;
        c.resonance = c.drive = 0;
    }
    prism_init_models();
    struct prism_render_params p;
    prism_prepare(&c, &p);
    struct prism_synth synth = {0};
    if (spectrum) {
        p.tune = (float)atoi(argv[3]) / 4096.0f;
        prism_play(&synth, &c, 6, 0, 69, 100);
    } else {
        for (int k = 0; k < 6; k++)
            prism_play(&synth, &c, 6, 0, 48 + 3 * k, 100);
    }
    float left[FRAMES], right[FRAMES], zero[FRAMES] = {0};
    int32_t pcm[2 * FRAMES];
    uint64_t voice = 0, output = 0;
    unsigned skip = spectrum ? 64 : WARMUP;
    unsigned blocks = spectrum ? 80 : BLOCKS;
    for (unsigned i = 0; i < blocks; i++) {
        if (!spectrum && i % 64u == 0)
            prism_play(&synth, &c, 6, 0, 48, 100);
        unsigned cpu;
        uint64_t start = __rdtscp(&cpu);
        prism_render_bus(synth.voice, PRISM_VOICES, &p, left, right, FRAMES);
        uint64_t split = __rdtscp(&cpu);
        prism_output_fx(&synth, &p, pcm, left, right, zero, zero, 0, 0, FRAMES, 4096, 25, 0);
        uint64_t end = __rdtscp(&cpu);
        if (i < skip)
            continue;
        voice += split - start;
        output += end - split;
        if (argc > 2 && fwrite(pcm, sizeof pcm, 1, stdout) != 1)
            return 1;
    }
    if (argc == 2) {
        double samples = (BLOCKS - WARMUP) * FRAMES;
        printf("%.2f %.2f %.2f\n", voice / samples, output / samples, (voice + output) / samples);
    }
    return ferror(stdout);
}
