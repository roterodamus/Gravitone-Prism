/* SPDX-License-Identifier: GPL-3.0-only */
#include "cases.h"

static volatile uint32_t primitive_int_sink;
static volatile float primitive_float_sink;
static uint32_t primitive_words[BENCH_FRAMES];

static inline int32_t primitive_sat16(int32_t x)
{
    return x > 32767 ? 32767 : x < -32768 ? -32768 : x;
}

static inline int32_t primitive_q15(int32_t a, int32_t b)
{
    return (a * b) >> 15;
}

static float primitive_float_batch(const volatile uint32_t *data, int flush)
{
    float sum = 0.0f;
    if (flush) {
        for (unsigned i = 0; i < BENCH_FRAMES; i++) {
            fm_bits_t value = {.u = data[i]};
            sum += fm_flush(value.f * 1.25f);
        }
    } else {
        for (unsigned i = 0; i < BENCH_FRAMES; i++) {
            fm_bits_t value = {.u = data[i]};
            sum += value.f * 1.25f;
        }
    }
    return sum;
}

#if defined(__PI32V2__)
unsigned prism_primitive_counted(const uint32_t *p, unsigned n, unsigned sum);
unsigned prism_primitive_repeat(const uint32_t *p, unsigned n, unsigned sum);
#else
static unsigned prism_primitive_counted(const uint32_t *p, unsigned n, unsigned sum)
{
    do { sum += *p++; } while (--n);
    return sum;
}

static unsigned prism_primitive_repeat(const uint32_t *p, unsigned n, unsigned sum)
{
    return prism_primitive_counted(p, n, sum);
}
#endif

uint32_t prism_primitive_sample(unsigned row, uint32_t (*clock)(void))
{
    uint32_t random = 1787;
    for (unsigned i = 0; i < BENCH_FRAMES; i++) {
        random = random * 1664525u + 1013904223u;
        uint32_t bits = random >> 16;
        if (row >= BENCH_NORMAL_MUL)
            bits |= row == BENCH_NORMAL_MUL || row == BENCH_NORMAL_FLUSH ? 0x3e000000u : 0u;
        primitive_words[i] = bits;
    }
    const volatile uint32_t *data = primitive_words;
    uint32_t integer = 0;
    float sum = 0.0f;
    float z[4] = {0}, low;
    int32_t q[4] = {0};
    uint32_t start = clock();
    if (row == BENCH_COUNTED_INT || row == BENCH_REPEAT_INT) {
        integer = row == BENCH_COUNTED_INT ? prism_primitive_counted(primitive_words, BENCH_FRAMES, 0)
                                          : prism_primitive_repeat(primitive_words, BENCH_FRAMES, 0);
    } else if (row >= BENCH_NORMAL_MUL) {
        sum = primitive_float_batch(data, row == BENCH_NORMAL_FLUSH || row == BENCH_SUBNORMAL_FLUSH);
    } else for (unsigned i = 0; i < BENCH_FRAMES; i++) {
        int32_t x = (int32_t)data[i] - 32768;
        switch (row) {
        case BENCH_INT_MAC:
            integer = integer * 17u + (uint32_t)x;
            break;
        case BENCH_FLOAT_MAC:
            sum = sum * 0.85f + (float)x;
            break;
        case BENCH_INT_SAT:
            integer = (uint32_t)primitive_sat16(x + (int32_t)integer);
            break;
        case BENCH_FLOAT_SAT:
            sum = bounded((float)x + sum, -32768.0f, 32767.0f);
            break;
        case BENCH_INT_SHIFT:
            integer = ((integer << 5) | (integer >> 27)) ^ (uint32_t)x;
            break;
        case BENCH_FIXED_LADDER:
            for (unsigned k = 0; k < 4; k++) {
                int32_t correction = primitive_q15(4096, x - q[k]);
                x = q[k] + correction;
                q[k] = primitive_sat16(x + correction);
            }
            integer += (uint32_t)x;
            break;
        case BENCH_FLOAT_LADDER: {
            float v = (float)x * (1.0f / 32768.0f);
            for (unsigned k = 0; k < 4; k++) {
                float correction = 0.125f * (v - z[k]);
                v = z[k] + correction;
                z[k] = bounded(v + correction, -1.0f, 32767.0f / 32768.0f);
            }
            sum += v;
            break;
        }
        case BENCH_FIXED_SVF: {
            int32_t band = primitive_q15(29789, q[0] + primitive_q15(4096, x - q[1]));
            int32_t l = q[1] + primitive_q15(4096, band);
            q[0] = primitive_sat16(2 * band - q[0]);
            q[1] = primitive_sat16(2 * l - q[1]);
            integer += (uint32_t)primitive_q15(20480, band);
            break;
        }
        case BENCH_FLOAT_SVF:
            sum += svf_step((float)x * (1.0f / 32768.0f), z, .125f, .625f, 29789.0f / 32768.0f, &low);
            break;
        default:
            break;
        }
    }
    uint32_t elapsed = clock() - start;
    primitive_int_sink = integer;
    primitive_float_sink = sum;
    if (row == BENCH_REPEAT_INT) {
        uint32_t expected = 0;
        for (unsigned i = 0; i < BENCH_FRAMES; i++)
            expected += primitive_words[i];
        if (integer != expected)
            return UINT32_MAX;
    }
    return elapsed;
}
