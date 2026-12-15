/* SPDX-License-Identifier: GPL-3.0-only */
static volatile int oct_direction;
static unsigned midi_wheel = 8192;
static float oct_position;

/* A single master wheel drives both pitch and BEND matrix routes. While the
   panel owns it, remember incoming wheel changes for the return gesture. */
static void update_pitch_wheel(unsigned frames)
{
    static const unsigned ms[] = {0, 5, 50, 100, 250, 500, 1000, 2000};
    unsigned speed = values[PARAM_GLOBAL_OCT_BEND];
    unsigned wheel = midi_wheel;
    if (speed && (oct_direction || oct_position)) {
        float target = (float)oct_direction;
        float step = (float)(1000u * frames) / (float)(PRISM_RATE * ms[speed]);
        float delta = target - oct_position;
        oct_position = delta > step ? oct_position + step : delta < -step ? oct_position - step : target;
        if (oct_position > 0)
            wheel += (unsigned)((16383u - wheel) * oct_position + 0.5f);
        else
            wheel -= (unsigned)(wheel * -oct_position + 0.5f);
    } else {
        oct_position = 0;
    }
    if (wheel != bend) {
        int down = values[PARAM_BEND_DOWN], up = values[PARAM_BEND_UP];
        if (bend_cents(wheel, down, up) != bend_cents(bend, down, up))
            patch_dirty = 1;
        bend = wheel;
    }
}
