/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#ifdef PRISM_FX2_TRIAL
#define FX2_MAC(x) ((x) = (x) * multiplier + bias)

static PRISM_HOT float fx2_dependent(float x, float multiplier, float bias, unsigned count)
{
    while (count--) {
        FX2_MAC(x); FX2_MAC(x); FX2_MAC(x); FX2_MAC(x);
        FX2_MAC(x); FX2_MAC(x); FX2_MAC(x); FX2_MAC(x);
    }
    return x;
}

static PRISM_HOT float fx2_independent(float x, float multiplier, float bias, unsigned count)
{
    float y = x + 0.125f, z = x + 0.250f, w = x + 0.375f;
    while (count--) {
        FX2_MAC(x); FX2_MAC(y); FX2_MAC(z); FX2_MAC(w);
        FX2_MAC(x); FX2_MAC(y); FX2_MAC(z); FX2_MAC(w);
    }
    return x + y + z + w;
}

#undef FX2_MAC

void prism_fx2_bench(uint32_t (*clock)(void), uint32_t result[2])
{
    static volatile float seed = 0.125f, multiplier = 0.99997f, bias = 0.000002f, sink;
    for (unsigned kind = 0; kind < 2; kind++) {
        float (*run)(float, float, float, unsigned) =
            kind ? PRISM_HOT_CALL(fx2_independent) : PRISM_HOT_CALL(fx2_dependent);
        result[kind] = UINT32_MAX;
        for (unsigned trial = 0; trial < 24; trial++) {
            float x = seed, a = multiplier, b = bias;
            uint32_t start = clock();
            sink = run(x, a, b, 256);
            uint32_t elapsed = clock() - start;
            if (elapsed < result[kind])
                result[kind] = elapsed;
        }
    }
    (void)sink;
}
#endif
