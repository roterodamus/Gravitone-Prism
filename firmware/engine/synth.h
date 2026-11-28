/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

#define PRISM_RATE 44100u
#define PRISM_VOICES 8u
#define PRISM_OSCS 3u

enum prism_wave {
    PRISM_SINE = 1, PRISM_TRI = 2, PRISM_SAW = 3,
    PRISM_SQUARE = 5, PRISM_PULSE = 6,
};

struct prism_controls {
    int tune, attack, decay, sustain, release;
    int cutoff, resonance, drive, filter_mode;
    struct {
        enum prism_wave wave;
        int coarse, fine, level, width;
    } osc[PRISM_OSCS];
};

struct prism_osc {
    float phase;
    enum prism_wave wave, next;
    unsigned fade;
};

struct prism_voice {
    int note, source;
    uint32_t age;
    float velocity, env, release_step, last, tail;
    float filter[4];
    enum { PRISM_IDLE, PRISM_ATTACK, PRISM_DECAY, PRISM_SUSTAIN, PRISM_RELEASE } stage;
    struct prism_osc osc[PRISM_OSCS];
};

struct prism_synth {
    struct prism_voice voice[PRISM_VOICES];
    uint32_t age;
    float output_gain;
};

struct prism_render_params {
    float steps[PRISM_OSCS], levels[PRISM_OSCS], widths[PRISM_OSCS];
    enum prism_wave waves[PRISM_OSCS];
    float tune, attack, decay, sustain, release;
    float ladder_g, ladder_pole, feedback, feedback_gain, input_gain;
    int filter_mode;
};

void prism_note_on(struct prism_synth *synth, int source, int note, unsigned velocity, unsigned limit);
void prism_note_off(struct prism_synth *synth, int source, int note);
void prism_all_notes_off(struct prism_synth *synth, int source, int immediate);
void prism_set_voice_limit(struct prism_synth *synth, unsigned limit);
void prism_prepare(const struct prism_controls *controls, struct prism_render_params *params);
void prism_render_voices(struct prism_voice *voices, unsigned count, const struct prism_render_params *params,
                         float *mix, unsigned frames);
void prism_output(struct prism_synth *synth, int32_t *stereo, const float *left, const float *right,
                  unsigned frames, unsigned master, int level, int pan);
