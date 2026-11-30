/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "fx.h"

#define PRISM_RATE 44100u
#define PRISM_VOICES 32u
static inline uint32_t prism_voice_mask(unsigned count)
{
    return count >= 32u ? UINT32_MAX : (1u << count) - 1u;
}
#define PRISM_OSCS 3u
#define PRISM_STRING 2048u
#define PRISM_HELD 64u
#define PRISM_COMB 2048u

enum prism_filter_model { PRISM_MOOG, PRISM_POLYVOX, PRISM_DIODE, PRISM_BIQUAD,
    PRISM_SALLEN_KEY, PRISM_VOWEL, PRISM_COMB_FILTER };
enum prism_route { PRISM_SINGLE, PRISM_SERIAL4, PRISM_SERIAL6, PRISM_SERIAL,
    PRISM_PARALLEL, PRISM_BLEND, PRISM_SPLIT, PRISM_STEREO, PRISM_LP_HP };
enum prism_source { PRISM_OFF, PRISM_SRC_OSC1, PRISM_SRC_OSC2, PRISM_SRC_OSC3,
    PRISM_SRC_SUB, PRISM_SRC_NOISE, PRISM_SRC_F1, PRISM_SRC_F2, PRISM_SRC_RING, PRISM_SOURCES };
enum prism_distortion { PRISM_DIST_OFF, PRISM_LIGHT, PRISM_SOFT, PRISM_MIDDLE, PRISM_HARD,
    PRISM_DIGITAL, PRISM_SHAPER, PRISM_RECTIFY, PRISM_BITS, PRISM_RATE_REDUCE, PRISM_LP_DIST, PRISM_HP_DIST };

struct prism_filter_control {
    int model, mode, cutoff, resonance, drive, env_amt, key, fm_src, fm_amt, shape, shift, env_source, drift;
};

enum prism_stage { PRISM_IDLE, PRISM_ATTACK, PRISM_DECAY, PRISM_SUSTAIN, PRISM_RELEASE, PRISM_DELAY, PRISM_HOLD };
struct prism_envelope_control { int delay, hold, velocity, key, slope[3], loop, retrig; };
struct prism_adsr {
    float attack, decay, sustain, release, delay, hold, velocity, key, slope[3];
    int loop, retrig, extended;
};
struct prism_contour { float value, release, elapsed, from, output; unsigned stage; };
struct prism_adsr prism_contour_rates(const int settings[4], const struct prism_envelope_control *extra);
void prism_contour_gate(struct prism_contour *env, int trigger, int held);
float prism_contour_advance(struct prism_contour *env, const struct prism_adsr *p, unsigned frames,
                           int note, float velocity);

struct prism_filter {
    int model, mode, fm_src;
    unsigned half_rate;
    float position, resonance, drive, env_amt, key, fm_amt, shape, shift, drift;
    float g[4], inv[3], pole, feedback, feedback_gain, q, delay;
};

struct prism_filter_state {
    float z[6], position;
    unsigned model_tag, head, fill;
    int16_t *delay;
};

struct prism_dist_state { float previous, low, dc, held; unsigned count; };

struct prism_mod_send { unsigned source; float phase, pitch; };

enum prism_wave {
    PRISM_SINE = 1, PRISM_TRI = 2, PRISM_SAW = 3,
    PRISM_HYBRID = 4, PRISM_SQUARE = 5, PRISM_PULSE = 6,
    PRISM_FM = 7, PRISM_PD, PRISM_FOLD, PRISM_SYNC,
    PRISM_WHITE, PRISM_PINK, PRISM_PINK_FAST, PRISM_BROWN,
    PRISM_KS, PRISM_SUPERSAW, PRISM_FORMANT,
    PRISM_WALKER, PRISM_MORPH, PRISM_FEEDBACK, PRISM_SPECTRAL,
};

struct prism_controls {
    int half_rate, economy;
    int tune, attack, decay, sustain, release;
    int cutoff, resonance, drive, filter_mode;
    struct prism_filter_control filter[3]; /* F1 cutoff, resonance, drive and mode use the legacy fields above. */
    int route, filter_mix, filter_link, f3_on, env5_trigger, env5_key;
    int filter_adsr[4], env5_adsr[4];
    struct prism_envelope_control envelope[3];
    int dist_type, dist_amount, dist_boost, dist_mix, dist_shape;
    int fm_amount[PRISM_OSCS][PRISM_OSCS], fm_type[PRISM_OSCS][PRISM_OSCS];
    int aux_source[PRISM_OSCS], aux_amount[PRISM_OSCS], aux_type[PRISM_OSCS];
    int ring_src, ring_mod;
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
    uint32_t table_phase[2];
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

struct prism_delay_window {
    int16_t *ring;
    unsigned head, length;
};

struct prism_voice {
    int note, source;
    uint32_t age;
    float velocity, env, release_step, last, tail;
    struct prism_filter_state filters[2];
    struct prism_contour filter_env, amp_env;
    float extra_env[2];
    float previous[PRISM_SOURCES];
    float sub_phase, noise_state, noise_previous;
    uint32_t random;
    float drift[PRISM_OSCS];
    float pitch_note, glide_start;
    unsigned glide_elapsed, glide_total;
    float cents, pan_l, pan_r, group_gain;
    enum prism_stage stage;
    struct prism_osc osc[PRISM_OSCS];
};

struct prism_synth {
    struct prism_fx fx;
    struct prism_voice voice[PRISM_VOICES];
    uint32_t age;
    float output_gain, output_pan_l, output_pan_r;
    int last_note, have_last, voice_mode;
    struct { int note, source; unsigned velocity; uint32_t age; } held[PRISM_HELD];
    unsigned held_count;
    uint32_t press_age;
    struct prism_filter_state global_filter[2];
    struct prism_dist_state distortion[2];
    struct prism_contour env5;
    int env5_note;
    float env5_velocity, filter_drift;
    uint32_t filter_random;
    unsigned global_tag, dist_tag;
    float global_dc[2];
};

struct prism_render_params {
    float steps[PRISM_OSCS], levels[PRISM_OSCS], widths[PRISM_OSCS];
    float shape[PRISM_OSCS][3], osc_drift[PRISM_OSCS], key_loss[PRISM_OSCS];
    float sub_level, sub_step, sub_width, noise_level, noise_color, ring_level, ring_mix;
    int sub_model, ring_pair;
    float drift, drift_rate, age;
    unsigned half_rate, economy;
    unsigned limit, enabled, fast_sine, share_ladder;
    int complexity, glide_type;
    float glide_curve;
    enum prism_wave waves[PRISM_OSCS];
    float tune, attack, decay, sustain, release;
    struct prism_filter filter[3];
    struct prism_adsr amp_adsr, filter_adsr, env5_adsr;
    int route, global_source, global_cost, filter_env, filter_env_source[2], env5_key;
    float mix, ring_mod;
    int ring_src;
    unsigned coupled, mod_osc[PRISM_OSCS], xmod_osc[PRISM_OSCS], source_mask;
    struct prism_mod_send send[PRISM_OSCS][PRISM_SOURCES - 1u];
    int dist_type;
    float dist_amount, dist_drive, dist_mix, dist_shape;
};

void prism_note_on(struct prism_synth *synth, int source, int note, unsigned velocity, unsigned limit);
void prism_note_off(struct prism_synth *synth, int source, int note);
void prism_all_notes_off(struct prism_synth *synth, int source, int immediate);
void prism_trim(struct prism_synth *synth, unsigned limit, int steal);
void prism_set_voice_limit(struct prism_synth *synth, unsigned limit);
void prism_prepare(const struct prism_controls *controls, struct prism_render_params *params);
void prism_render_voices(struct prism_voice *voices, unsigned count, const struct prism_render_params *params,
                         float *mix, unsigned frames);
void prism_output(struct prism_synth *synth, int32_t *stereo, const float *left, const float *right,
                  unsigned frames, unsigned master, int level, int pan);

struct prism_delay_window prism_string_window(const struct prism_voice *voice,
                                                const struct prism_render_params *params, unsigned osc);
void prism_init_models(void);
void prism_evolve_block(void);
void prism_attach_strings(struct prism_synth *synth, int16_t storage[PRISM_VOICES][PRISM_OSCS][PRISM_STRING]);
void prism_play(struct prism_synth *synth, const struct prism_controls *controls, unsigned limit,
                int source, int note, unsigned velocity);
void prism_stop_source(struct prism_synth *synth, const struct prism_controls *controls, unsigned limit,
                       int source, int immediate);
void prism_render_bus(struct prism_voice *voices, unsigned count, const struct prism_render_params *params,
                      float *left, float *right, unsigned frames);
void prism_output_bus(struct prism_synth *synth, int32_t *stereo, const float *left_a, const float *right_a,
                      const float *left_b, const float *right_b, unsigned frames, unsigned master, int level, int pan);

void prism_attach_combs(struct prism_synth *synth, int16_t storage[2 * PRISM_VOICES + 2][PRISM_COMB]);
unsigned prism_budget_limit(const struct prism_render_params *params, unsigned points);
void prism_render_lane(struct prism_voice *voices, unsigned count, const struct prism_render_params *params,
                      float *left, float *right, float *mod, unsigned frames);
void prism_output_fx(struct prism_synth *synth, const struct prism_render_params *params, int32_t *stereo,
                     const float *a, const float *ar, const float *b, const float *br,
                     const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan);
struct prism_delay_window prism_comb_window(const struct prism_voice *voice,
                                             const struct prism_render_params *params, unsigned filter);
int prism_filter_mode(int model, int mode);
enum prism_profile_stage { PRISM_OSC_TICKS, PRISM_FILTER_TICKS, PRISM_AMP_TICKS, PRISM_STAGE_COUNT };
struct prism_tick_count { uint32_t ticks, count; };
struct prism_profile {
    uint32_t (*clock)(void);
    uint32_t kernel_blocks, general_blocks;
    uint32_t ticks[PRISM_STAGE_COUNT], samples, fast_ticks, fast_samples;
    struct prism_tick_count uncoupled, coupled[2][PRISM_OSCS][PRISM_SOURCES - 1u], filter_fm[2];
};
unsigned prism_shared_mask(const struct prism_voice *voices, unsigned count,
                           const struct prism_render_params *params, unsigned allowed, unsigned first);
void prism_render_lane_measured(struct prism_voice *voices, unsigned count,
                                const struct prism_render_params *base,
                                const struct prism_render_params *const *per_voice,
                                float *mix, float *right, float *mod, unsigned frames,
                                struct prism_profile *profile, unsigned mask);
void prism_render_lane_mod(struct prism_voice *voices, unsigned count, const struct prism_render_params *p,
                           const struct prism_render_params *const *per_voice,
                           float *mix, float *right, float *mod, unsigned frames);

void prism_output_worker_set(int (*run)(void (*job)(uint32_t), uint32_t), int (*wait)(void));
void prism_output_chain(struct prism_synth *synth, const struct prism_render_params *params,
                        const struct prism_fx_config *fx, int32_t *stereo,
                        const float *a, const float *ar, const float *b, const float *br,
                        const float *mod_a, const float *mod_b, unsigned frames, unsigned master, int level, int pan);
