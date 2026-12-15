/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* First-order antiderivative anti-aliasing for the symmetric clip. */
static inline float clip_area(float x)
{
    float a = fm_fabsf(x);
    return a <= 1.0f ? 0.5f * a * a : a - 0.5f;
}

static inline float aa_clip_mode(struct prism_dist_state *s, float x, unsigned fast)
{
    float old = s->previous;
    s->previous = x;
#if PRISM_PERF_ADAA_CACHE
    float old_area = s->previous_area, area = clip_area(x);
    s->previous_area = area;
#endif
    if (fast) {
        if (x >= 1.0f && old >= 1.0f)
            return 1.0f;
        if (x <= -1.0f && old <= -1.0f)
            return -1.0f;
        if (fm_fabsf(x) <= 1.0f && fm_fabsf(old) <= 1.0f)
            return 0.5f * (old + x);
    }
    float dx = x - old;
#if PRISM_PERF_ADAA_CACHE
    return fm_fabsf(dx) > 0.001f ? (area - old_area) / dx
#else
    return fm_fabsf(dx) > 0.001f ? (clip_area(x) - clip_area(old)) / dx
#endif
        : bounded(0.5f * (old + x), -1.0f, 1.0f);
}

static inline float distortion_sample(struct prism_dist_state *s, const struct prism_render_params *p, float input)
{
    float x = bounded(input * p->dist_drive, -16.0f, 16.0f), wet;
    switch (p->dist_type) {
    case PRISM_LIGHT: wet = x / (1.0f + 0.35f * fm_fabsf(x)); break;
    case PRISM_SOFT: wet = x / (1.0f + fm_fabsf(x)); break;
    case PRISM_MIDDLE: {
        float y = aa_clip_mode(s, x, p->fast_clip);
        wet = y * (1.5f - 0.5f * y * y);
        break;
    }
    case PRISM_HARD:
#ifdef PRISM_M8_HARD_2X
        if (!p->half_rate) {
            if (!s->oversample.initialized)
                s->held = s->low = input;
            float last = s->oversample.initialized ? s->previous : x;
            float delayed_input = s->oversample.initialized ? 0.5f * (s->held + s->low) : input;
            wet = halfband_pair(&s->oversample,
                bounded(0.5f * (last + x), -1.0f, 1.0f), bounded(x, -1.0f, 1.0f));
            s->previous = x;
            s->low = s->held;
            s->held = input;
            input = delayed_input;
            break;
        }
        s->oversample.initialized = 0;
#endif
        wet = aa_clip_mode(s, x, p->fast_clip);
        break;
    case PRISM_DIGITAL: {
        float y = aa_clip_mode(s, x, p->fast_clip);
        float steps = 256.0f - 240.0f * p->dist_amount;
        wet = fm_floorf(y * steps + 0.5f) / steps;
        break;
    }
    case PRISM_SHAPER: {
        float y = aa_clip_mode(s, x, p->fast_clip);
        float cubic = y * y * y;
        wet = y + p->dist_shape * (4.0f * cubic - 4.0f * y);
        break;
    }
    case PRISM_RECTIFY:
        wet = (1.0f - p->dist_shape) * (0.5f * (x + fm_fabsf(x))) + p->dist_shape * fm_fabsf(x);
        wet /= 1.0f + wet;
        break;
    case PRISM_BITS: {
        float steps = 512.0f - 508.0f * p->dist_amount;
        wet = fm_floorf(bounded(x, -1.0f, 1.0f) * steps + 0.5f) / steps;
        break;
    }
    case PRISM_RATE_REDUCE:
        if (s->count == 0) {
            s->held = bounded(x, -1.0f, 1.0f);
            s->count = (unsigned)(1.0f + 31.0f * p->dist_amount);
        }
        s->count--;
        wet = s->held;
        break;
    case PRISM_LP_DIST:
    case PRISM_HP_DIST: {
        float shaped = aa_clip_mode(s, x, p->fast_clip);
        s->low = fm_flush(s->low + (0.02f + 0.38f * p->dist_shape) * (shaped - s->low));
        wet = p->dist_type == PRISM_LP_DIST ? s->low : shaped - s->low;
        break;
    }
    default: return input;
    }
    s->dc = fm_flush(s->dc + 0.002f * (wet - s->dc));
    return input + p->dist_mix * (wet - s->dc - input);
}
