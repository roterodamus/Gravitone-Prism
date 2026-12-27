/* SPDX-License-Identifier: GPL-3.0-only */
#include "synth.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { BLOCK = FX_BLOCK_FRAMES };
static const float chord_hz[] = {130.8128f, 164.8138f, 195.9977f, 246.9417f};

static float source(unsigned fixture, unsigned frame, unsigned *random)
{
    float sec = (float)frame / PRISM_RATE;
    if (fixture == 0u)
        return frame == 0 ? 0.9f : 0.0f;
    if (fixture == 4u)
        return 0.55f * expf(-17.0f * sec) * (sinf(1382.30f * sec) + 0.4f * sinf(4146.90f * sec));
    if (fixture == 2u) {
        *random = *random * 1664525u + 1013904223u;
        float noise = (float)(*random >> 8) * (1.0f / 8388608.0f) - 1.0f;
        return 0.64f * expf(-30.0f * sec) * sinf(6.2831853f * (58.0f * sec +
            3.2f * (1.0f - expf(-40.0f * sec)))) + 0.3f * expf(-52.0f * sec) * noise;
    }
    float gate = fixture == 1u ? 0.66f : 2.4f;
    float attack = fixture == 1u ? 0.012f : 0.42f;
    float release = fixture == 1u ? 0.07f : 0.6f;
    float envelope = fmaxf(0.0f, fminf(1.0f, fminf(sec / attack, (gate + release - sec) / release)));
    if (fixture == 1u)
        envelope *= expf(-2.2f * sec);
    float sum = 0.0f;
    for (unsigned i = 0; i < 4; i++) {
        float phase = 6.2831853f * chord_hz[i] * sec;
        sum += sinf(phase) + 0.28f * sinf(2.001f * phase) + 0.10f * sinf(2.998f * phase);
    }
    return 0.155f * envelope * sum;
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4)
        return 2;
    unsigned model = (unsigned)atoi(argv[1]), fixture = (unsigned)atoi(argv[2]);
    static const unsigned duration[] = {4, 5, 4, 7, 4};
    if (model > (PRISM_ALT_REVERB ? PRISM_REVERB_ROOM : PRISM_REVERB_SPACE) || fixture > 4)
        return 2;
    static struct prism_synth synth;
    static struct prism_fx_storage memory;
    synth.fx.memory = &memory;
    struct prism_fx_config p = {.mask = PRISM_FX_REVERB, .reverb_mix = fixture == 0 ? 1.0f : 0.45f,
        .room = 0.65f, .damp = 0.57f, .pre = 14.0f * 11.025f};
#ifndef LEGACY_REFERENCE
    p.reverb_model = model;
    p.decay = 0.68f;
    p.diffusion = 0.66f;
    p.modulation = 0.32f;
#endif
    if (argc == 4) {
        p.decay = 1.0f;
        p.room = 1.0f;
        p.diffusion = 1.0f;
        p.modulation = 0.65f;
        p.damp = 0.496f;
        p.lowcut = 0.15f;
        p.reverb_mix = 0.58f;
    }
    float in[BLOCK], zero[BLOCK] = {0};
    int32_t out[BLOCK * 2];
    unsigned random = 351u, count = (argc == 4 ? 40u : duration[fixture]) * PRISM_RATE;
    for (unsigned start = 0; start < count; start += BLOCK) {
        unsigned n = count - start < BLOCK ? count - start : BLOCK;
        for (unsigned i = 0; i < n; i++)
            in[i] = source(fixture, start + i, &random);
        prism_output_chain(&synth, 0, &p, out, in, in, zero, zero, 0, 0, n, 4096, 100, 0);
        for (unsigned i = 0; i < 2 * n; i++) {
            unsigned sample = (unsigned)(out[i] >> 8);
            if (putchar(sample & 255u) == EOF || putchar((sample >> 8) & 255u) == EOF)
                return 1;
        }
    }
    return 0;
}
