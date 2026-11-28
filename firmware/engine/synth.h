/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

#define PRISM_RATE 44100u
#define PRISM_VOICES 8u
#define PRISM_OSCS 3u
#define PRISM_STRING 2048u
#define PRISM_HELD 64u

enum prism_wave {
    PRISM_SINE = 1, PRISM_TRI = 2, PRISM_SAW = 3,
    PRISM_HYBRID = 4, PRISM_SQUARE = 5, PRISM_PULSE = 6,
    PRISM_FM = 7, PRISM_PD, PRISM_FOLD, PRISM_SYNC,
    PRISM_WHITE, PRISM_PINK, PRISM_PINK_FAST, PRISM_BROWN,
    PRISM_KS, PRISM_SUPERSAW, PRISM_FORMANT,
    PRISM_WALKER, PRISM_MORPH, PRISM_FEEDBACK,
};

struct prism_controls {
    int tune, attack, decay, sustain, release;
    int cutoff, resonance, drive, filter_mode;
    int sub_model, sub_octave, sub_level, sub_width, noise_level, noise_color;
    int ring_pair, ring_level, ring_mix;
    int unison, detune, spread, uni_phase, glide_ms, glide_mode, glide_type, glide_curve;
    int drift, drift_rate, age;
    int voice_mode, steal, limit;
    struct {
        enum prism_wave wave;
        int coarse, fine, level, width, p1, p2, p3, drift, key_loss, phase, reset;
    } osc[PRISM_OSCS];
};

struct prism_model_state {
    float aux, feedback, noise[3], walk, walk2;
    float saw_phase[6];
    uint32_t random;
    int16_t *string;
    unsigned string_head, string_fill;
    float string_last, string_ap;
};

struct prism_osc {
    float phase, dc;
    enum prism_wave wave, next;
    unsigned fade;
    struct prism_model_state state, incoming;
};

struct prism_string_window {
    int16_t *ring;
    unsigned head;
};

struct prism_voice {
    int note, source;
    uint32_t age;
    float velocity, env, release_step, last, tail;
    float filter[4], sub_phase, noise_state, noise_previous;
    uint32_t random;
    float drift[PRISM_OSCS];
    float pitch_note, glide_start;
    unsigned glide_elapsed, glide_total;
    float cents, pan_l, pan_r, group_gain;
    enum { PRISM_IDLE, PRISM_ATTACK, PRISM_DECAY, PRISM_SUSTAIN, PRISM_RELEASE } stage;
    struct prism_osc osc[PRISM_OSCS];
};

struct prism_synth {
    struct prism_voice voice[PRISM_VOICES];
    uint32_t age;
    float output_gain;
    int last_note, have_last, voice_mode;
    struct { int note, source; unsigned velocity; uint32_t age; } held[PRISM_HELD];
    unsigned held_count;
    uint32_t press_age;
};

struct prism_render_params {
    float steps[PRISM_OSCS], levels[PRISM_OSCS], widths[PRISM_OSCS];
    float shape[PRISM_OSCS][3], osc_drift[PRISM_OSCS], key_loss[PRISM_OSCS];
    float sub_level, sub_step, sub_width, noise_level, noise_color, ring_level, ring_mix;
    int sub_model, ring_pair;
    float drift, drift_rate, age;
    unsigned limit, enabled;
    int complexity, glide_type;
    float glide_curve;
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

struct prism_string_window prism_string_window(const struct prism_voice *voice,
                                                const struct prism_render_params *params, unsigned osc);
void prism_init_models(void);
void prism_attach_strings(struct prism_synth *synth, int16_t storage[PRISM_VOICES][PRISM_OSCS][PRISM_STRING]);
void prism_play(struct prism_synth *synth, const struct prism_controls *controls, unsigned limit,
                int source, int note, unsigned velocity);
void prism_stop_source(struct prism_synth *synth, const struct prism_controls *controls, unsigned limit,
                       int source, int immediate);
void prism_render_bus(struct prism_voice *voices, unsigned count, const struct prism_render_params *params,
                      float *left, float *right, unsigned frames);
void prism_output_bus(struct prism_synth *synth, int32_t *stereo, const float *left_a, const float *right_a,
                      const float *left_b, const float *right_b, unsigned frames, unsigned master, int level, int pan);
