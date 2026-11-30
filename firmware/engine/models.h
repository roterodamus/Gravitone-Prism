/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

struct model_frame {
    float phase, dt, inv, width, p1, p2, p3;
    float offset, speed;
    float formant_h[2], formant_weight[2], formant_neighbor[2];
    float saw_dt[6], saw_inv[6];
    float fm_step, fm_amount, sync_ratio, sync_step, sync_inv, sync_part, sync_sine, sync_dc;
    float string_ap, string_damp;
    unsigned string_delay, economy, band, vowel;
    uint32_t table_step[2];
#ifdef PRISM_M84_TRIAL
    uint32_t animation_step, animation_depth;
    unsigned animate;
#endif
    uint32_t pm_phase, pm_step;
    float pm_scale;
    float vowel_blend;
};

#include "economy_tables.h"

static inline float economy_lookup(const int16_t *table, uint32_t phase)
{
    unsigned i = phase >> 24;
    /* Signed 16-bit samples and a 15-bit fraction keep the product inside int32_t. */
    int32_t delta = (int32_t)table[i + 1] - table[i];
    int32_t fraction = (int32_t)((phase >> 9) & 32767u);
    return (float)(table[i] + ((delta * fraction + 16384) >> 15)) * (1.0f / 32768.0f);
}

static inline __attribute__((always_inline)) float pm_sine(uint32_t phase)
{
    /* Only retain the bits float represents exactly. This keeps the index below 2048. */
    return dsp_lookup(prism_pm_sine, (float)(phase >> 8) * (1.0f / 8192.0f));
}

static inline uint32_t phase_word(float phase)
{
    return (uint32_t)(phase * 4294967296.0f);
}

static int8_t morph_tables[2][8][128];
enum { FORMANT_SINE_SIZE = 1024 };
static int16_t formant_sine[FORMANT_SINE_SIZE];

static inline float wrap_turn(float phase)
{
    return phase - fm_floorf(phase);
}

static inline float sine_turn(float phase)
{
    if (PRISM_OPT_ENABLED(OPT_SINE))
        return dsp_lookup(prism_sine_table, wrap_turn(phase) * 512.0f);
    return fm_sin_turns(phase);
}

static inline float formant_lookup(float phase)
{
    /* Formant harmonics are positive. Masking the table index wraps each whole turn. */
    float position = phase * (float)FORMANT_SINE_SIZE;
    unsigned i = (unsigned)position;
    float a = (float)formant_sine[i & (FORMANT_SINE_SIZE - 1u)];
    float b = (float)formant_sine[(i + 1u) & (FORMANT_SINE_SIZE - 1u)];
    return (a + (b - a) * (position - (float)i)) * (1.0f / 32767.0f);
}

#include "spectral.h"

static int16_t ram_sine[2049];

void prism_init_models(void)
{
    for (unsigned i = 0; i <= 2048; i++) {
        float x = 32767.0f * prism_pm_sine[i];
        ram_sine[i] = (int16_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    }
    for (unsigned i = 0; i < FORMANT_SINE_SIZE; i++)
        formant_sine[i] = (int16_t)bounded(32767.0f * sine_turn((float)i / FORMANT_SINE_SIZE), -32767.0f, 32767.0f);
    spectral_init();
    /* Original tables use five harmonics and fit in 2 KiB. Generate before starting either render lane. */
    for (unsigned bank = 0; bank < 2; bank++) {
        for (unsigned frame = 0; frame < 8; frame++) {
            for (unsigned x = 0; x < 128; x++) {
                float value = 0.0f;
                float mix = (float)frame / 7.0f;
                for (unsigned h = 1; h <= 5; h++) {
                    float weight = bank == 0 ? (h == 1 ? 1.0f : mix / (float)h)
                        : 1.0f / (1.0f + fm_fabsf((float)h - (1.0f + 4.0f * mix)));
                    value += weight * sine_turn((float)(h * x) / 128.0f);
                }
                morph_tables[bank][frame][x] = (int8_t)(bounded(value * 42.0f, -127.0f, 127.0f));
            }
        }
    }
}

static inline float table_frame(const int8_t *frame, float phase)
{
    float position = phase * 128.0f;
    unsigned ix = (unsigned)position;
    float a = (float)frame[ix & 127u];
    return a + ((float)frame[(ix + 1u) & 127u] - a) * (position - (float)ix);
}

static void tune_string(struct model_frame *f)
{
    f->string_damp = 0.10f + 0.40f * f->p2;
    float period = bounded(f->inv - f->string_damp, 2.0f, (float)(PRISM_STRING - 2u));
    f->string_delay = (unsigned)period;
    float fraction = period - (float)f->string_delay;
    float w = FM_PI * f->dt;
    f->string_ap = fraction > 0.005f
        ? fm_sin_pi(w * (1.0f - fraction)) / fm_sin_pi(w * (1.0f + fraction)) : 1.0f;
}

static float string_sample(struct prism_model_state *osc, const struct model_frame *f)
{
    if (!osc->string)
        return sine_turn(f->phase);
    unsigned length = f->string_delay;
    float current;
    if (osc->string_fill <= length) {
        current = osc->string_fill == 0 ? random_bipolar(&osc->random)
            : random_bipolar(&osc->random) * (0.75f + f->p2 * 0.25f);
    } else {
        unsigned read = (osc->string_head - length) & (PRISM_STRING - 1u);
        float sample = (float)osc->string[read] * (1.0f / 32768.0f);
        if (f->offset != 0.0f) {
            /* A string's phase offset is a moving read tap. Keep one write per sample for rollback. */
            float delay = bounded((float)length * (1.0f - f->offset), 2.0f, PRISM_STRING - 2.0f);
            unsigned tap = (unsigned)delay;
            if (osc->string_fill > tap) {
                unsigned pos = (osc->string_head - tap) & (PRISM_STRING - 1u);
                float a = (float)osc->string[pos], b = (float)osc->string[(pos - 1u) & (PRISM_STRING - 1u)];
                current = (a + (delay - (float)tap) * (b - a)) * (1.0f / 32768.0f);
            } else {
                current = sample;
            }
        } else if (f->string_ap < 1.0f) {
            current = f->string_ap * (sample - osc->string_ap) + osc->string_last;
        } else {
            current = sample;
        }
        osc->string_ap = fm_flush(current);
        osc->string_last = sample;
    }
    float damped = current + (osc->feedback - current) * f->string_damp;
    osc->feedback = fm_flush(current);
    float next = bounded(damped * (0.92f + f->p1 * 0.078f), -0.999f, 0.999f);
    osc->string[osc->string_head] = (int16_t)(next * 32767.0f);
    osc->string_head = (osc->string_head + 1u) & (PRISM_STRING - 1u);
    if (osc->string_fill < PRISM_STRING)
        osc->string_fill++;
    return bounded(current, -1.1f, 1.1f);
}

static inline float pink_light(float white, float *low)
{
    *low = fm_flush(*low + (white - *low) * 0.12f);
    return white * 0.24f + *low * 1.25f;
}

static float model_sample(struct prism_model_state *osc, enum prism_wave wave, const struct model_frame *f)
{
    float phase = f->phase, dt = f->dt;
    if (wave <= PRISM_PULSE && wave != PRISM_HYBRID)
        return wave_sample(wave, phase, dt, f->inv, f->width);
    if (wave >= PRISM_WHITE && wave <= PRISM_BROWN) {
        float w = random_bipolar(&osc->random);
        if (wave == PRISM_WHITE)
            return w;
        if (wave == PRISM_PINK_FAST)
            return pink_light(w, &osc->noise[0]);
        if (wave == PRISM_BROWN) {
            osc->noise[0] = fm_flush(osc->noise[0] * 0.994f + w * 0.125f);
            return bounded(osc->noise[0], -1.0f, 1.0f);
        }
        static const float rates[] = {0.01f, 0.065f, 0.34f};
        float result = 0.12f * w;
        for (unsigned i = 0; i < 3; i++) {
            osc->noise[i] = fm_flush(osc->noise[i] + (w - osc->noise[i]) * rates[i]);
            result += osc->noise[i] * (0.92f - (float)i * 0.28f);
        }
        return result;
    }

    /* Suppress nonlinear upper sidebands progressively as the carrier approaches Nyquist. */
    float high = bounded((0.20f - dt) * 9.0f, 0.0f, 1.0f);
    switch (wave) {
    case PRISM_HYBRID: {
        float tri = wave_sample(PRISM_TRI, phase, dt, f->inv, f->width);
        float saw = wave_sample(PRISM_SAW, phase, dt, f->inv, f->width);
        return tri + f->p1 * (saw - tri);
    }
    case PRISM_FM: {
        float mod = sine_turn(osc->aux + osc->feedback * f->p3 * high * 0.10f);
        osc->feedback = mod;
        osc->aux = wrap_turn(osc->aux + f->fm_step);
        return sine_turn(phase + mod * f->fm_amount);
    }
    case PRISM_PD:
    case PRISM_WALKER: {
        float depth = wave == PRISM_WALKER ? bounded(f->p1 * (0.67f + osc->walk), 0.0f, 1.0f) : f->p1;
        float shape = wave == PRISM_WALKER ? bounded(f->p2 + osc->walk2 * 0.4f, 0.0f, 1.0f) : f->p2;
        float knee = 0.5f + (0.85f * shape - 0.425f) * high * depth;
        float warp = phase < knee ? 0.5f * phase / knee : 0.5f + 0.5f * (phase - knee) / (1.0f - knee);
        float base = sine_turn(warp);
        if (wave == PRISM_PD && f->p3 > 0.0f && high > 0.0f) {
            float cycles = 1.0f + high * depth * (2.0f + 5.0f * shape);
            float window = 1.0f - fm_fabsf(2.0f * phase - 1.0f);
            float resonant = sine_turn(phase * cycles) * window * window;
            base += high * f->p3 * (resonant - base);
        }
        return base;
    }
    case PRISM_FOLD: {
        float source = f->p3 > 0.5f ? wave_sample(PRISM_TRI, phase, dt, f->inv, f->width) : sine_turn(phase);
        float x = source * (1.0f + f->p1 * high * 4.0f) + (f->p2 - 0.5f) * high * f->p1;
        return 1.0f - 4.0f * fm_fabsf(wrap_turn(0.25f * (x + 1.0f)) - 0.5f);
    }
    case PRISM_SYNC: {
        float ratio = f->sync_ratio;
        if (ratio <= 1.01f)
            return wave_sample(PRISM_SAW, phase, dt, f->inv, f->width);
        float slave = wrap_turn(phase * ratio);
        float part = f->sync_part;
        float edge = blep(slave, f->sync_step, f->sync_inv);
        if (phase < dt || (phase > 1.0f - dt && part < 0.0001f))
            edge = 0.0f;
        float reset = (part < 0.0001f ? 1.0f : part) * blep(phase, dt, f->inv);
        float synced = 2.0f * slave - 1.0f - edge - reset + part * (1.0f - part) / ratio;
        float round = sine_turn(slave) - 0.5f * f->sync_sine * blep(phase, dt, f->inv) - f->sync_dc;
        return synced + f->p2 * (round - synced);
    }
    case PRISM_KS:
        return string_sample(osc, f);
    case PRISM_SUPERSAW: {
        if (f->economy) {
            unsigned band = f->band;
            if (f->speed > 1.0f && band)
                band--;
            const int16_t *table = economy_saw[band];
            float center = economy_lookup(table, phase_word(phase));
            if (!f->p2)
                return center;
#ifdef PRISM_M84_TRIAL
            if (f->animate) {
                uint32_t phase_lfo = osc->table_phase[0];
                osc->table_phase[0] += f->animation_step;
                unsigned ramp = phase_lfo >> 23;
                unsigned triangle = ramp < 256u ? ramp : 511u - ramp;
                uint32_t offset = (uint32_t)((int32_t)triangle - 127) * f->animation_depth;
                uint32_t carrier = phase_word(phase);
                float sides = economy_lookup(table, carrier + offset) + economy_lookup(table, carrier - offset);
                return center * (1.0f - 0.8f * f->p2) + sides * (0.4f * f->p2);
            }
#endif
            uint32_t offset = phase_word(wrap_turn(f->offset));
            float sides = 0.0f;
            for (unsigned i = 0; i < 2; i++) {
                sides += economy_lookup(table, osc->table_phase[i] + offset);
                osc->table_phase[i] += f->speed ? (uint32_t)((float)f->table_step[i] * f->speed) : f->table_step[i];
            }
            return center * (1.0f - 0.8f * f->p2) + sides * (0.4f * f->p2);
        }
        float center = wave_sample(PRISM_SAW, phase, dt, f->inv, f->width), detuned = 0.0f;
        if (f->p2 == 0.0f)
            return center;
        for (unsigned i = 0; i < 6; i++) {
            float saw = osc->saw_phase[i], step = f->saw_dt[i], inv = f->saw_inv[i];
            if (f->speed != 0.0f) {
                step = bounded(step * f->speed, 0.000001f, 0.45f);
                inv = 1.0f / step;
            }
            float at = f->offset == 0.0f ? saw : wrap_turn(saw + f->offset);
            detuned += 2.0f * at - 1.0f - blep(at, step, inv);
            float next = saw + step;
            osc->saw_phase[i] = next >= 1.0f ? next - 1.0f : next;
        }
        return center * (1.0f - 0.80f * f->p2) + detuned * (0.80f / 6.0f) * f->p2;
    }
    case PRISM_FORMANT: {
        if (f->economy) {
            unsigned bank = f->vowel + ((f->speed > 1.0f && f->vowel < 64u) ? 8u : 0u);
            uint32_t word = phase_word(phase);
            float a = economy_lookup(economy_vowel[bank], word);
            float b = economy_lookup(economy_vowel[bank+1], word);
            return a + (b-a) * f->vowel_blend;
        }
        float result = 0.36f * formant_lookup(phase);
        for (unsigned i = 0; i < 2; i++) {
            if ((f->formant_weight[i] > 0.0f || f->formant_neighbor[i] > 0.0f) &&
                (f->speed == 0.0f || (f->formant_h[i] + 1.0f) * dt < 0.46f)) {
                float position = f->formant_h[i] * phase;
                result += f->formant_weight[i] * formant_lookup(position);
                result += f->formant_neighbor[i] * formant_lookup(position + phase);
            }
        }
        return result;
    }
    case PRISM_MORPH: {
        float scan = bounded(f->p1 + osc->walk * 0.35f, 0.0f, 1.0f) * 6.999f;
        unsigned frame = (unsigned)scan;
        const int8_t (*table)[128] = morph_tables[f->p2 >= 0.5f];
        float a = table_frame(table[frame], phase), b = table_frame(table[frame + 1u], phase);
        float blend = bounded((0.09f - dt) * 33.0f, 0.0f, 1.0f);
        return blend * (a + (b - a) * (scan - (float)frame)) * (1.0f / 127.0f)
            + (1.0f - blend) * sine_turn(phase);
    }
    case PRISM_SPECTRAL:
        return spectral_sample(phase, dt, f->p1, f->p2);
    case PRISM_FEEDBACK: {
        float y = sine_turn(phase + osc->feedback * f->p1 * high * 0.23f + osc->walk * f->p2 * 0.12f);
        osc->feedback = fm_flush(y * 0.70f + osc->feedback * 0.30f);
        return y;
    }
    default:
        return sine_turn(phase);
    }
}
