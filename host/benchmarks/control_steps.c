/* SPDX-License-Identifier: GPL-3.0-only */
/* Host-only control-rate experiment. Exercise the destinations after matrix routing. */
#include <stdio.h>
#include <stdlib.h>
#include <x86intrin.h>
#include "synth.h"

enum { frames = 256, blocks = 1024, warmup = 32 };
#ifndef PRISM_CONTROL_STEPS
#define PRISM_CONTROL_STEPS 1
#endif

static int target(unsigned block, unsigned mode, unsigned note)
{
    unsigned phase = (block + (mode == 2 ? note : 0)) % 32;
    unsigned rise = phase < 16 ? phase : 32 - phase;
    return mode == 2 ? (int)(rise * 127 / 16) : (int)(rise * 100 / 16);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    unsigned mode = atoi(argv[1]);
    if (mode > 2 || frames % PRISM_CONTROL_STEPS) return 2;
    struct prism_synth synth = {0};
    struct prism_controls c = {.sustain=100, .cutoff=50, .resonance=35, .limit=6, .unison=1};
    c.osc[0].wave = PRISM_SAW;
    c.osc[0].level = 60;
    prism_init_models();
    for (int i = 0; i < 6; i++)
        prism_play(&synth, &c, 6, 0, 48 + 3*i, 100);
    float l[frames], r[frames], zero[frames] = {0};
    int32_t pcm[frames*2];
    struct prism_render_params params[PRISM_VOICES];
    const struct prism_render_params *voices[PRISM_VOICES] = {0};
    unsigned cpu;
    uint64_t voice = 0, output = 0;
    for (unsigned b = 1; b <= blocks; b++) {
        uint64_t start = __rdtscp(&cpu);
        unsigned size = frames / PRISM_CONTROL_STEPS;
        for (unsigned step = 1; step <= PRISM_CONTROL_STEPS; step++) {
            for (unsigned i = 0; i < PRISM_VOICES; i++) {
                if (mode != 2 && i) break;
                if (mode == 2 && synth.voice[i].stage == PRISM_IDLE) {
                    if (!i) return 3; /* Slot zero supplies the shared output parameters. */
                    continue;
                }
                unsigned note = synth.voice[i].note;
                int a = target(b-1, mode, note), z = target(b, mode, note);
                float x = (a + (z-a) * (float)step / PRISM_CONTROL_STEPS) / (mode == 2 ? 127.0f : 100.0f);
                if (mode == 0) c.cutoff = (int)(20.5f + 70.0f*x);
                else c.osc[0].level = (int)(10.5f + 70.0f*x);
                prism_prepare(&c, &params[i]);
                voices[i] = &params[i];
            }
            unsigned offset = (step-1)*size;
            prism_render_lane_mod(synth.voice, PRISM_VOICES, params, mode == 2 ? voices : NULL,
                                  l+offset, r+offset, NULL, size);
        }
        uint64_t split = __rdtscp(&cpu);
        prism_output_fx(&synth, params, pcm, l, r, zero, zero, NULL, NULL, frames, 4096, 25, 0);
        uint64_t end = __rdtscp(&cpu);
        if (b <= warmup) continue;
        voice += split-start;
        output += end-split;
        if (fwrite(pcm, sizeof pcm, 1, stdout) != 1) return 1;
    }
    float samples = (blocks-warmup)*frames;
    fprintf(stderr, "%.2f %.2f\n", voice/samples, output/samples);
    return 0;
}
