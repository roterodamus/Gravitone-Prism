/* SPDX-License-Identifier: GPL-3.0-only */
#include "cases.h"

#ifndef PRISM_PRIMITIVES_ONLY
static struct prism_fx_storage bench_fx_memory PLAT_POOL;
static int16_t bench_delay[PRISM_STRING] PLAT_POOL;
#endif
static uint32_t bench_stats[BENCH_COUNT][3], bench_samples[BENCH_REPEATS];
static unsigned bench_row, bench_repeat;

static void bench_frame(void)
{
    if (bench_row == BENCH_COUNT || synth.held_count)
        return;
#ifdef PRISM_PRIMITIVES_ONLY
    uint32_t ticks = prism_primitive_sample(bench_row, plat_ticks24);
#else
    uint32_t ticks = prism_bench_sample(bench_row, plat_ticks24, &bench_fx_memory, bench_delay);
#endif
    unsigned slot = bench_repeat++;
    while (slot && ticks < bench_samples[slot - 1u]) {
        bench_samples[slot] = bench_samples[slot - 1u];
        slot--;
    }
    bench_samples[slot] = ticks;
    if (bench_repeat == BENCH_REPEATS) {
        bench_stats[bench_row][0] = bench_samples[0];
        bench_stats[bench_row][1] = bench_samples[BENCH_REPEATS / 2];
        bench_stats[bench_row][2] = bench_samples[BENCH_REPEATS - 1];
        bench_row++;
        bench_repeat = 0;
    }
}

static void bench_report(void (*line)(const char *text))
{
    char text[44];
    char *out = append_number(append_text(text, "GBENCH "), (int)bench_row, 1);
    out = append_number(append_text(out, " "), BENCH_COUNT, 1);
    out = append_number(append_text(out, " "), BENCH_FRAMES, 1);
    append_number(append_text(out, " "), BENCH_REPEATS, 1);
    line(text);
    for (unsigned row = 0; row < bench_row; row++) {
        out = append_number(append_text(text, "GBR "), (int)row, 1);
        for (unsigned k = 0; k < 3; k++)
            out = append_number(append_text(out, " "), (int)bench_stats[row][k], 1);
        line(text);
    }
}
