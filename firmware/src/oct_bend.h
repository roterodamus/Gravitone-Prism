/* SPDX-License-Identifier: GPL-3.0-only */
static volatile int oct_direction;
static float oct_position;

/* n counts DAC frames even when the oscillator lane runs at half rate.
   Work on the block copies so cached tuning and MIDI expression stay intact. */
static void apply_oct_bend(unsigned n)
{
    static const unsigned ms[] = {0, 5, 50, 100, 250, 500, 1000, 2000};
    unsigned speed = values[PARAM_GLOBAL_OCT_BEND];
    if (!speed) {
        oct_position = 0;
        return;
    }
    float target = (float)oct_direction;
    float step = (float)(1000u * n) / (float)(PRISM_RATE * ms[speed]);
    float delta = target - oct_position;
    oct_position = delta > step ? oct_position + step : delta < -step ? oct_position - step : target;
    if (!oct_position)
        return;
    float range = oct_position > 0 ? values[PARAM_BEND_UP] : values[PARAM_BEND_DOWN];
    float ratio = fm_exp2f(oct_position * range / 12.0f);
    if (oct_position < 0)
        ratio = 1.0f / ratio;
    active_params.tune *= ratio;
    for (unsigned i = 0; i < PRISM_VOICES; i++)
        if (voice_params[i])
            local_params[i].tune *= ratio;
}
