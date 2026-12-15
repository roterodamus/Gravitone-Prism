/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

struct model_frame {
    float phase, dt, inv, width, p1, p2, p3;
    float offset, speed;
    float formant_h[2], formant_weight[2], formant_neighbor[2];
    float saw_dt[6], saw_inv[6];
#if PRISM_PERF_FORMANT
    unsigned formant_active;
#endif
#if PRISM_PERF_OSC
    float saw_center_gain;
    float *block_saw_phase;
#endif
    float fm_step, fm_amount, sync_ratio, sync_step, sync_inv, sync_part, sync_sine, sync_dc;
    float string_ap, string_damp;
    unsigned string_delay, economy, band, vowel;
    uint32_t table_step[2];
#ifdef PRISM_M84_TRIAL
    uint32_t animation_step, animation_depth;
    unsigned animate;
#endif
    uint32_t pm_phase, pm_step;
    int pm_depth[PRISM_SOURCES - 1u], pm_limit;
    float pm_scale;
    float vowel_blend;
    float octave[3], skew[3], cz[3], rect_mix;
    const int16_t *chip, *divider_table;
    unsigned divider;
    float grain_rate, grain_width, grain_inv_width;
};

#include "economy_tables.h"
#include "chip_tables.h"
#include "divider_tables.h"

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
#if PRISM_TRIAL_FORMANT_FLOAT
/* The table keeps integer-valued samples so interpolation rounds as before. */
static float formant_sine[FORMANT_SINE_SIZE];
#else
static int16_t formant_sine[FORMANT_SINE_SIZE];
#endif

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

static inline __attribute__((always_inline)) int sine_q15(uint32_t phase)
{
    unsigned index = phase >> 21;
    int fraction = (int)((phase >> 6) & 32767u);
    int a = ram_sine[index], b = ram_sine[index + 1u];
    return a + (((b - a) * fraction + 16384) >> 15);
}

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

static inline float string_read(const int16_t *ring, unsigned head, unsigned length)
{
    unsigned read = (head - length) & (PRISM_STRING - 1u);
    return (float)ring[read] * (1.0f / 32768.0f);
}

static inline float string_fractional(float sample, float previous_input, float previous_output, float allpass)
{
    return allpass < 1.0f ? allpass * (sample - previous_output) + previous_input : sample;
}

static inline void string_write(int16_t *ring, unsigned head, float current, float feedback,
                                float damping, float decay)
{
    float damped = current + (feedback - current) * damping;
    float next = bounded(damped * decay, -0.999f, 0.999f);
    ring[head] = (int16_t)(next * 32767.0f);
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
        float sample = string_read(osc->string, osc->string_head, length);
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
        } else {
            current = string_fractional(sample, osc->string_last, osc->string_ap, f->string_ap);
        }
        osc->string_ap = fm_flush(current);
        osc->string_last = sample;
    }
    string_write(osc->string, osc->string_head, current, osc->feedback, f->string_damp, 0.92f + f->p1 * 0.078f);
    osc->feedback = fm_flush(current);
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

static inline __attribute__((always_inline)) float full_supersaw(
    struct prism_model_state *osc, const struct model_frame *f, float phase, int modulated)
{
    float dt = f->dt;
    float center = wave_sample(PRISM_SAW, phase, dt, f->inv, f->width), detuned = 0.0f;
    if (f->p2 == 0.0f)
        return center;
#if PRISM_PERF_OSC
    if (!modulated) {
        float *phases = f->block_saw_phase ? f->block_saw_phase : osc->saw_phase;
        /* Let the compiler schedule each independent phase with constant offsets. */
#if defined(__clang__)
#pragma clang loop unroll(full)
#elif defined(__GNUC__)
#pragma GCC unroll 6
#endif
        for (unsigned i = 0; i < 6; i++) {
            float saw = phases[i], step = f->saw_dt[i];
            detuned += 2.0f * saw - 1.0f - blep(saw, step, f->saw_inv[i]);
            float next = saw + step;
            phases[i] = next >= 1.0f ? next - 1.0f : next;
        }
        return center * f->saw_center_gain + detuned * (0.80f / 6.0f) * f->p2;
    }
#endif
    for (unsigned i = 0; i < 6; i++) {
        float saw = osc->saw_phase[i], step = f->saw_dt[i], inv = f->saw_inv[i];
        if (modulated && f->speed != 0.0f) {
            step = bounded(step * f->speed, 0.000001f, 0.45f);
            inv = 1.0f / step;
        }
        float at = !modulated || f->offset == 0.0f ? saw : wrap_turn(saw + f->offset);
        detuned += 2.0f * at - 1.0f - blep(at, step, inv);
        float next = saw + step;
        osc->saw_phase[i] = next >= 1.0f ? next - 1.0f : next;
    }
    return center * (1.0f - 0.80f * f->p2) + detuned * (0.80f / 6.0f) * f->p2;
}

static inline __attribute__((always_inline)) float full_formant(
    const struct model_frame *f, float phase, int modulated)
{
    float result = 0.36f * formant_lookup(phase);
#if PRISM_PERF_FORMANT
    if (!modulated) {
        for (unsigned mask = f->formant_active; mask; mask &= mask - 1u) {
            unsigned i = (unsigned)__builtin_ctz(mask);
            float position = f->formant_h[i] * phase;
            result += f->formant_weight[i] * formant_lookup(position);
            result += f->formant_neighbor[i] * formant_lookup(position + phase);
        }
        return result;
    }
#endif
    for (unsigned i = 0; i < 2; i++) {
        if ((f->formant_weight[i] > 0.0f || f->formant_neighbor[i] > 0.0f) &&
            (!modulated || f->speed == 0.0f || (f->formant_h[i] + 1.0f) * f->dt < 0.46f)) {
            float position = f->formant_h[i] * phase;
            result += f->formant_weight[i] * formant_lookup(position);
            result += f->formant_neighbor[i] * formant_lookup(position + phase);
        }
    }
    return result;
}

static inline float fm_model_sample(struct prism_model_state *osc, const struct model_frame *f,
                                    float phase, float high, float step)
{
    float mod = sine_turn(osc->aux + osc->feedback * f->p3 * high * 0.10f);
    osc->feedback = mod;
    osc->aux = wrap_turn(osc->aux + step);
    return sine_turn(phase + mod * f->fm_amount);
}

static inline float pd_model_sample(float phase, float high, float depth, float shape, float resonance)
{
    float knee = 0.5f + (0.85f * shape - 0.425f) * high * depth;
    float warp = phase < knee ? 0.5f * phase / knee : 0.5f + 0.5f * (phase - knee) / (1.0f - knee);
    float base = sine_turn(warp);
    if (resonance > 0.0f && high > 0.0f) {
        float cycles = 1.0f + high * depth * (2.0f + 5.0f * shape);
        float window = 1.0f - fm_fabsf(2.0f * phase - 1.0f);
        float resonant = sine_turn(phase * cycles) * window * window;
        base += high * resonance * (resonant - base);
    }
    return base;
}

static inline float fold_model_sample(const struct model_frame *f, float source, float high)
{
    float x = source * (1.0f + f->p1 * high * 4.0f) + (f->p2 - 0.5f) * high * f->p1;
    return 1.0f - 4.0f * fm_fabsf(wrap_turn(0.25f * (x + 1.0f)) - 0.5f);
}

static float divider_sample(struct prism_model_state *osc, const struct model_frame *f)
{
    static const float inverse[] = {0.5f, 1.0f / 3.0f, 0.25f};
    if (!osc->divider_table) {
        osc->divider_table = f->divider_table;
        osc->divider = f->divider;
        osc->divider_phase = wrap_turn(f->phase - f->offset) * inverse[f->divider];
    }
    if (!osc->divider_fade && osc->divider_table != f->divider_table) {
        osc->divider_next = f->divider_table;
        osc->divider_target = f->divider;
        osc->divider_next_phase = osc->divider_phase;
        osc->divider_fade = FADE_FRAMES;
    }
    float ratio = inverse[osc->divider];
    float phase = wrap_turn(osc->divider_phase + f->offset * ratio);
    float out = economy_lookup(osc->divider_table, phase_word(phase));
    osc->divider_phase = wrap_turn(osc->divider_phase + f->dt * ratio);
    if (osc->divider_fade) {
        float next_ratio = inverse[osc->divider_target];
        float next = wrap_turn(osc->divider_next_phase + f->offset * next_ratio);
        float blend = (float)(FADE_FRAMES - osc->divider_fade + 1u) / (float)FADE_FRAMES;
        out += blend * (economy_lookup(osc->divider_next, phase_word(next)) - out);
        osc->divider_next_phase = wrap_turn(osc->divider_next_phase + f->dt * next_ratio);
        if (!--osc->divider_fade) {
            osc->divider = osc->divider_target;
            osc->divider_table = osc->divider_next;
            osc->divider_phase = osc->divider_next_phase;
        }
    }
    return out;
}

static float grain_swarm_sample(struct prism_model_state *osc, const struct model_frame *f)
{
    static const float harmonic[] = {1.5f, 2.0f, 3.0f};
    static const float detune[] = {-0.21f, 0.27f, 0.46f};
    float root = wave_sample(PRISM_SINE, f->phase, f->dt, f->inv, f->width);
    float cloud = 0.0f;
    for (unsigned i = 0; i < 3; ++i) {
        float age = osc->grain[i].age + f->grain_rate;
        unsigned shift = 8u * i;
        unsigned seed = (osc->table_phase[0] >> shift) & 255u;
        if (!seed || age >= 1.0f) {
            age = seed ? age - 1.0f : (float)i / 3.0f;
            seed = 128u + (int)(126.0f * random_bipolar(&osc->random));
            osc->table_phase[0] = (osc->table_phase[0] & ~(255u << shift)) | (seed << shift);
            osc->grain[i].phase = 0.0f;
        }
        osc->grain[i].age = age;
        if (age < f->grain_width) {
            float position = age * f->grain_inv_width;
            float spread = detune[i] + ((float)seed - 128.0f) * (0.25f / 126.0f);
            float step = f->dt * (harmonic[i] + f->p2 * (spread + (position - 0.5f) * 0.6f));
            float gain = bounded((0.44f - step) * 20.0f, 0.0f, 1.0f);
            cloud += 4.0f * position * (1.0f - position) * gain *
                sine_turn(osc->grain[i].phase + f->offset);
            osc->grain[i].phase = wrap_turn(osc->grain[i].phase + step);
        }
    }
    return root * (1.0f - 0.45f * f->p3) + cloud * (f->p3 * (0.45f / 3.0f));
}

static float model_sample(struct prism_model_state *osc, enum prism_wave wave, const struct model_frame *f)
{
    float phase = f->phase, dt = f->dt;
    if (wave <= PRISM_PULSE && wave != PRISM_HYBRID)
        return wave_sample(wave, phase, dt, f->inv, f->width);
    if (wave == PRISM_RECT_SINE) {
        float sample = wave_sample(PRISM_SINE, phase, dt, f->inv, f->width);
        /* Remove the analytic mean of a half-wave rectified sine. */
        float rect = (sample > 0.0f ? sample : 0.0f) - 0.318309886f;
        return sample + f->rect_mix * (rect - sample);
    }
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
    case PRISM_OCTAVE_COLOR: {
        float s = wave_sample(PRISM_SINE, phase, dt, f->inv, f->width);
        return f->octave[1] + s * (f->octave[0] + s * (-2.0f * f->octave[1] + s * f->octave[2]));
    }
    case PRISM_CHIP_STEPS: {
        if (!f->chip)
            return wave_sample(PRISM_SINE, phase, dt, f->inv, f->width);
        if (!osc->chip_current)
            osc->chip_current = f->chip;
        if (!osc->chip_fade && osc->chip_current != f->chip) {
            osc->chip_next = f->chip;
            osc->chip_fade = FADE_FRAMES;
        }
        uint32_t word = phase_word(phase);
        float out = economy_lookup(osc->chip_current, word);
        if (osc->chip_fade) {
            float amount = (float)(FADE_FRAMES - osc->chip_fade + 1u) / (float)FADE_FRAMES;
            out += amount * (economy_lookup(osc->chip_next, word) - out);
            if (!--osc->chip_fade)
                osc->chip_current = osc->chip_next;
        }
        return out;
    }
    case PRISM_SKEW_TRI: {
        float knee = f->skew[0];
        float slope_up = f->skew[1], slope_down = f->skew[2];
        float triangle = phase < knee ? -1.0f + phase * slope_up
                                     : 1.0f - (phase - knee) * slope_down;
        return triangle + (slope_up + slope_down) * 0.5f *
            (blamp(phase, dt, f->inv) - blamp(shifted(phase, knee), dt, f->inv));
    }
    case PRISM_PULSE_DIV:
        return divider_sample(osc, f);
    case PRISM_GRAIN_SWARM:
        return grain_swarm_sample(osc, f);
    case PRISM_CZ_BEND: {
        float knee = f->cz[0];
        float warped = phase < knee ? phase * f->cz[1]
                                    : 0.5f + (phase - knee) * f->cz[2];
        return wave_sample(PRISM_SINE, warped, dt, f->inv, f->width);
    }
    case PRISM_HYBRID: {
        float tri = wave_sample(PRISM_TRI, phase, dt, f->inv, f->width);
        float saw = wave_sample(PRISM_SAW, phase, dt, f->inv, f->width);
        return tri + f->p1 * (saw - tri);
    }
    case PRISM_FM:
        return fm_model_sample(osc, f, phase, high, f->fm_step);
    case PRISM_PD:
        return pd_model_sample(phase, high, f->p1, f->p2, f->p3);
    case PRISM_WALKER: {
        float depth = bounded(f->p1 * (0.67f + osc->walk), 0.0f, 1.0f);
        float shape = bounded(f->p2 + osc->walk2 * 0.4f, 0.0f, 1.0f);
        return pd_model_sample(phase, high, depth, shape, 0.0f);
    }
    case PRISM_FOLD: {
        float source = f->p3 > 0.5f ? wave_sample(PRISM_TRI, phase, dt, f->inv, f->width) : sine_turn(phase);
        return fold_model_sample(f, source, high);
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
        return full_supersaw(osc, f, phase, 1);
    }
    case PRISM_FORMANT: {
        if (f->economy) {
            unsigned bank = f->vowel + ((f->speed > 1.0f && f->vowel < 64u) ? 8u : 0u);
            uint32_t word = phase_word(phase);
            float a = economy_lookup(economy_vowel[bank], word);
            float b = economy_lookup(economy_vowel[bank+1], word);
            return a + (b-a) * f->vowel_blend;
        }
        return full_formant(f, phase, 1);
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
