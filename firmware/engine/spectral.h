/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Refresh eight table samples per control block, between crossfades of completed tables. */
enum { SPECTRAL_SIZE = 256, SPECTRAL_PARTIALS = 12, SPECTRAL_SLICE = 8 };

struct spectral_drift {
    int16_t table[2][SPECTRAL_SIZE];
    float amplitude[SPECTRAL_PARTIALS];
    uint32_t random;
    unsigned active, cursor;
};

static void spectral_refresh(struct spectral_drift *s)
{
    for (unsigned n = 0; n < SPECTRAL_SLICE; n++) {
        unsigned x = s->cursor + n;
        float sample = 0.0f;
        for (unsigned h = 0; h < SPECTRAL_PARTIALS; h++)
            sample += s->amplitude[h] * (float)formant_sine[(4u * x * (h + 1u)) & (FORMANT_SINE_SIZE - 1u)];
        s->table[1u - s->active][x] = (int16_t)bounded(sample, -32767.0f, 32767.0f);
    }
    s->cursor += SPECTRAL_SLICE;
    if (s->cursor == SPECTRAL_SIZE) {
        s->active ^= 1u;
        s->cursor = 0;
    }
}

static void spectral_target(struct spectral_drift *s)
{
    for (unsigned h = 0; h < SPECTRAL_PARTIALS; h++) {
        float weight = (h == 0 ? 0.42f : 0.14f / (1.0f + 0.25f * (float)h));
        s->amplitude[h] += (weight * (1.0f + 0.6f * random_bipolar(&s->random)) - s->amplitude[h]) * 0.3f;
    }
}

static float spectral_table(const int16_t *table, float phase)
{
    float pos = phase * SPECTRAL_SIZE;
    unsigned x = (unsigned)pos;
    float a = (float)table[x & (SPECTRAL_SIZE - 1u)];
    float b = (float)table[(x + 1u) & (SPECTRAL_SIZE - 1u)];
    return (a + (b - a) * (pos - (float)x)) * (1.0f / 32768.0f);
}

static struct spectral_drift spectral;
static unsigned spectral_block;
static float spectral_blend;

static void spectral_init(void)
{
    spectral = (struct spectral_drift){.random = 8173};
    spectral_block = 0;
    for (unsigned i = 0; i < 12; i++)
        spectral_target(&spectral);
    for (unsigned i = 0; i < SPECTRAL_SIZE / SPECTRAL_SLICE; i++)
        spectral_refresh(&spectral);
    for (unsigned i = 0; i < SPECTRAL_SIZE; i++)
        spectral.table[1u - spectral.active][i] = spectral.table[spectral.active][i];
    spectral_blend = 1.0f;
}

void prism_evolve_block(void)
{
    unsigned block = spectral_block++ & 63u;
    if (block == 32u)
        spectral_target(&spectral);
    if (block >= 32u)
        spectral_refresh(&spectral);
    spectral_blend = block == 63u ? 0.0f : bounded((float)block / 32.0f, 0.0f, 1.0f);
}

static float spectral_sample(float phase, float dt, float richness, float position)
{
    float sine = sine_turn(phase);
    float band = richness * bounded((0.04f - dt) / 0.014f, 0.0f, 1.0f);
    if (band == 0.0f)
        return sine;
    float at = wrap_turn(phase + position);
    float b = spectral_table(spectral.table[spectral.active], at);
    if (spectral_blend < 1.0f) {
        float a = spectral_table(spectral.table[1u - spectral.active], at);
        b = a + (b - a) * spectral_blend;
    }
    return sine + band * (b - sine);
}
