/* SPDX-License-Identifier: GPL-3.0-only */
#include "tone.h"
#include "fastmath.h"

static inline int32_t pcm24(float sample)
{
    if (!(sample >= -8388607.0f && sample <= 8388607.0f)) {
        if (sample < -8388607.0f)
            return -8388607;
        if (sample > 8388607.0f)
            return 8388607;
        return 0;
    }
    return (int32_t)sample;
}

void prism_tone_render(struct prism_tone *tone, int32_t *lr, uint32_t n,
                       uint32_t master, int note, unsigned velocity, int level, int tune, int pan)
{
    const float hz = 440.0f * fm_exp2f(((float)(note - 69) + (float)tune * 0.01f) / 12.0f);
    const float step = hz / 44100.0f;
    const float target = (float)velocity * (float)level * (1.0f / 12700.0f);
    const float gain = (float)master * (7000000.0f / 4096.0f);
    const float left = pan > 0 ? (float)(100 - pan) * 0.01f : 1.0f;
    const float right = pan < 0 ? (float)(100 + pan) * 0.01f : 1.0f;
    for (uint32_t i = 0; i < n; i++) {
        tone->envelope += (target - tone->envelope) * 0.004f;
        tone->master += (gain - tone->master) * 0.004f;
        if (tone->envelope < 1.0e-8f)
            tone->envelope = 0.0f;
        if (tone->master < 1.0e-8f)
            tone->master = 0.0f;
        float sample = 0.0f;
        if (tone->envelope > 0.0f) {
            sample = fm_sin_pi(tone->phase * FM_TWO_PI) * tone->envelope * tone->master;
            tone->phase += step;
            if (tone->phase >= 0.5f)
                tone->phase -= 1.0f;
        }
        lr[2 * i] = pcm24(sample * left);
        lr[2 * i + 1] = pcm24(sample * right);
    }
}
