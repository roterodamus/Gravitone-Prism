/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "engine/params_generated.h"
#include "engine/synth.h"
#include "src/controls.h"

enum { PANEL_SOURCE = -1, MIDI_PER_BLOCK = 32 };
static const uint32_t settings_magic = 0x30535250u;
static int32_t values[PARAM_COUNT];
#ifdef PRISM_FX2_TRIAL
unsigned prism_fx2_mode;
static unsigned trace_used;
#endif
#if defined(PRISM_FX2_TRIAL) || FX_PM_ADMISSION
static uint32_t previous_render_ticks;
static unsigned previous_render_voices, previous_render_serial;
#endif
#ifdef PRISM_FX_TRIAL
unsigned prism_fx_flags;
#endif
#ifdef PRISM_M89_TRIAL
unsigned prism_m89_flags;
static unsigned prism_m89_credit;
#endif
#ifdef PRISM_M84_TRIAL
unsigned prism_m84_flags;
#endif
#ifdef PRISM_TRIAL
unsigned prism_trial_flags;
#endif
static uint32_t flash_jedec;
static struct prism_synth synth;
enum { WORKER_CAPACITY = PRISM_VOICES < 16u ? PRISM_VOICES : 16u };
_Static_assert(PRISM_VOICES <= 32u && PRISM_VOICES % 2u == 0, "voice mask and lane geometry");
static struct prism_controls controls;
static struct prism_render_params render_params;
static unsigned effective_voices, load_cap, last_complexity, headroom_blocks;
static unsigned patch_dirty, patch_serial, last_fx_cost;
static struct prism_controls note_controls;
/* 78% of 256 samples at 44.1 kHz, measured by the always-on 24 MHz timer. */
#define LOAD_FLOOR_TICKS (((APP_BLOCK * PLAT_TICKS_PER_US * 10000u / PRISM_RATE) * 78u))
static struct prism_fx_storage fx_memory PLAT_POOL;

_Static_assert(PARAM_COUNT <= APP_PARAM_MAX, "companion capacity");
enum { SETTINGS_SLOT_ID = 0x8100, SETTINGS_BUILD_LO = 0x8101, SETTINGS_BUILD_HI = 0x8102,
       SETTINGS_CLOCK = 0x8103, SETTINGS_FAVORITE_BASE = 0x8110, FAVORITE_LIMIT = 16,
       SETTINGS_EXTRA_ENTRIES = 124 + FAVORITE_LIMIT };
_Static_assert(4u + (PARAM_COUNT + SETTINGS_EXTRA_ENTRIES) * 4u <= APP_FILE_OBJ_MAX, "settings export capacity");

static uint16_t favorite_ids[FAVORITE_LIMIT];
static void restore_favorite(unsigned id);

static unsigned voice_ceiling(unsigned index)
{
    const char *label = param_global_ceiling_labels[index];
    unsigned first = (unsigned)(label[0] - '0');
    return label[1] ? first * 10u + (unsigned)(label[1] - '0') : first;
}
enum { WORKER_STATE_BYTES = __builtin_offsetof(struct prism_voice, note) };
static union {
#ifdef PRISM_HANDOFF_TRIAL
    struct prism_voice copies[WORKER_CAPACITY];
#else
    uint8_t voice[WORKER_CAPACITY][WORKER_STATE_BYTES];
#endif
    struct overlap_voice_state overlap[WORKER_CAPACITY];
} worker_state;
#ifdef PRISM_HANDOFF_TRIAL
static const struct prism_render_params *worker_params[WORKER_CAPACITY];
#define worker_voices (worker_state.copies)
#define WORKER_SNAPSHOT(i) (&worker_voices[(i)])
#else
#define WORKER_SNAPSHOT(i) (worker_state.voice[(i)])
#endif
static unsigned worker_slots[WORKER_CAPACITY], worker_count;
static unsigned worker_voice_mask;
static unsigned cached_active, cached_worker;
static int balance_dense_pm, balance_dry_sine;
static int safe_complex_active;

enum { HANDOFF_SCHEDULE = 1u, HANDOFF_IN_PLACE = 2u, HANDOFF_SKIP_EMPTY = 4u };
#ifdef PRISM_HANDOFF_TRIAL
#define HANDOFF_FLAGS (values[PARAM_GLOBAL_GLOW] >= 64 && values[PARAM_GLOBAL_GLOW] <= 71 \
    ? (unsigned)values[PARAM_GLOBAL_GLOW] - 64u : 7u)
#else
#define HANDOFF_FLAGS 7u
#endif
#ifdef PLAT_HOST
static unsigned fail_worker_once, worker_replays;
static unsigned test_late_copies, test_deadline_misses;
#endif
enum { WORKER_DELAYS = PRISM_OSCS + 2, DELAY_RINGS = 24 };
static struct prism_delay_window worker_windows[DELAY_RINGS];
static int16_t worker_delays[DELAY_RINGS][APP_BLOCK] PLAT_POOL;
static unsigned worker_saved;
static float mix_a[2][APP_BLOCK], mix_b[2][APP_BLOCK];
static float mod_a[APP_BLOCK], mod_b[APP_BLOCK];
static uint32_t peak_ticks[PRISM_VOICES + 1];
#include "src/chord/chord.h"

static struct {
    uint32_t keys, buttons, meter_at, cpu, xruns, xrun_at;
    uint8_t xrun_warning;
    int battery;
    uint8_t key_notes[NKEYS][CHORD_TONES], key_count[NKEYS], key_echo[NKEYS];
    uint8_t chord_active, chord_hold, chord_dirty, global_menu, global_at, global_row, glow;
    uint32_t root_age[NKEYS], root_order;
    uint8_t root_velocity[NKEYS], chord_root_key, chord_layout, chord_lock;
    struct chord_gesture chord_gesture;
    struct chord_voicing chord_voicing;
    uint8_t knob_seen;
    uint32_t knob_at[4];
    uint32_t strum_at;
    uint8_t strum_key, strum_started, strum_velocity, strum_down;
    uint8_t oct_fine, home_pending;
    uint8_t rec_tap, rec_wait, algo_popup;
    uint32_t rec_down_at, rec_up_at, algo_at;
    int algo_value;
    uint32_t home_started, save_started;
    uint8_t save_pending, save_menu, save_confirm, save_character;
    uint8_t preset_menu, preset_bank;
    unsigned preset_cursor;
    unsigned save_target;
    char save_name[17];
    unsigned page;
    int ble_page, ble_count, ble_status, ble_code, dirty, redraw;
    const char *status;
} prism_ui;

int prism_flash_supported(uint32_t jedec)
{
    /* The platform reads the chip at boot. Keep that reading for the USB report. */
    flash_jedec = jedec;
    return jedec == 0x856014u || jedec == 0xB36014u;
}

static uint16_t learned_cc[120];
static uint16_t learn_target;
static uint16_t last_learned;
static uint8_t cc_values[120];
static unsigned bend = 8192, pressure, panel_pressure;
static uint32_t clock_pulses, last_clock, clock_interval;
static unsigned clock_stopped;

static uint32_t music_ticks(void)
{
#ifdef PLAT_HOST
    return plat_ms() * 24000u;
#else
    return plat_ticks24();
#endif
}

#include "src/arp/arp.h"

#include "src/oct_bend.h"
#include "src/midi/input.h"

#include "src/patch/prepare.h"

#include "src/fx.h"
static struct prism_fx_config active_fx;
static struct prism_fx_config read_fx(const int32_t *v, uint32_t midi_clock)
{
    return decode_fx(v, values, midi_clock);
}
#include "src/modulation.h"

#include "src/worker.h"

#include "src/performance.h"

#include "src/render_budget.h"

static struct prism_post_job post_job;
static uint32_t post_ticks, voice_ticks;
static unsigned voice_serial;
static unsigned switch_ticks[8], switch_count = 8;

static void render_post(uint32_t frames)
{
    uint32_t start = plat_ticks24();
    prism_post_render(&post_job, frames);
    post_ticks = plat_ticks24() - start;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t start = plat_ticks24();
    int had_pending = output_pipeline.pending;
    int play_queued = had_pending && values[PARAM_GLOBAL_CPU2_FX] && !values[PARAM_GLOBAL_RATE] &&
        n == APP_BLOCK && FM1B_CPU2 && plat_cpu2_on();
    struct prism_contour pending_env = {0};
    int output_job = 0, post_running = 0;
    uint32_t post_start = 0, expected_post = post_ticks;
    worker_accumulate = 0;
    int split_output = play_queued && split_queued_f3();
#if defined(PRISM_FX_TRIAL) || defined(PRISM_TRIAL)
    /* These comparisons can clear the live FX state while preparing parameters. */
    prepare_patch();
#endif
    if (play_queued) {
        pending_env = synth.env5;
        output_pipeline.out = lr;
        output_pipeline.master = master_q12;
#if !defined(PRISM_FX_TRIAL) && !defined(PRISM_TRIAL) && !defined(PRISM_HANDOFF_TRIAL) && !PRISM_ALT_REVERB
        if ((FX_FLAGS & FX_BLOCK) && output_pipeline.fx.mask && !output_pipeline.fx.options) {
            const struct prism_render_params *p = &output_pipeline.params;
            prism_post_prepare(&post_job, &synth, p, &output_pipeline.fx, lr,
                mix_a[0], mix_a[1], mix_b[0], mix_b[1], p->global_source ? mod_a : 0,
                p->global_source ? mod_b : 0, n, master_q12, output_pipeline.level, output_pipeline.pan);
            post_start = plat_ticks24();
            post_running = plat_cpu2_run(render_post, n);
            if (!post_running)
                render_post(n);
            output_job = -1;
        } else
#endif
        if (!split_output)
            output_job = plat_cpu2_run(render_queued_output, n);
    }
    output_pipeline.pending = 0;
    perf_capture = (++perf_round & 31u) == 0u;
#ifdef PLAT_HOST
    perf_capture |= perf_test;
#endif
#if !defined(PRISM_FX_TRIAL) && !defined(PRISM_TRIAL)
    prepare_patch();
#endif
    unsigned prepared_rate = render_params.half_rate;
    int rate_change = prepared_rate != last_rate;
    if (rate_change)
        retime_voices(render_params.half_rate);
    int single_core = !FM1B_CPU2 || !plat_cpu2_on();
    unsigned complexity = (unsigned)(render_params.complexity + render_params.global_cost);
    if (complexity < last_complexity)
        load_cap = PRISM_VOICES;
    last_complexity = complexity;
    unsigned limit = single_core ? prism_budget_limit(&render_params, 56) : render_params.limit;
    if (limit > render_params.limit)
        limit = render_params.limit;
#ifdef PRISM_M89_TRIAL
    int credit_enabled = PRISM_M89_ENABLED(M89_SAFE_COST);
#else
    int credit_enabled = !single_core && !prepared_rate;
#endif
    unsigned safe_cost = credit_enabled && !values[PARAM_GLOBAL_GUARD] ? safe_voice_cost(&render_params) : 0u;
    if (safe_cost)
        limit = safe_voice_limit(&render_params, single_core ? 56u : 104u, safe_cost);
    unsigned dry_limit = !single_core && !values[PARAM_GLOBAL_GUARD] ? safe_dry_limit(&render_params) : 0;
    int use_dry_credit = dry_limit > limit;
    if (use_dry_credit)
        limit = dry_limit;
    unsigned complex_limit = safe_complex_limit(&render_params, single_core);
    int use_complex_credit = complex_limit > limit;
    if (use_complex_credit)
        limit = complex_limit;
    if (values[PARAM_GLOBAL_GUARD])
        limit = (unsigned)controls.limit;
    unsigned ceiling = voice_ceiling((unsigned)values[PARAM_GLOBAL_CEILING]);
    limit_reason = limit < (unsigned)controls.limit ? "DSP COST" : "PATCH";
    if (limit > ceiling) {
        limit = ceiling;
        limit_reason = "GLOBAL CEILING";
    }
    if (limit > load_cap)
        limit_reason = "CPU LOAD";
    if (limit > load_cap)
        limit = load_cap;
    if (!limit)
        limit = 1;
    int had_credit = dry_credit_active || safe_complex_active;
    if ((had_credit || use_complex_credit) && limit < effective_voices)
        prism_trim(&synth, limit, controls.steal);
    if (limit > effective_voices || had_credit || use_complex_credit)
        effective_voices = limit;
    dry_credit_active = use_dry_credit;
    safe_complex_active = 0;
    unsigned dry_serial = patch_serial;

#if defined(PRISM_FX2_TRIAL) || FX_PM_ADMISSION
    unsigned midi_limit = effective_voices;
    if (at_dense_pm_boundary())
        effective_voices = previous_render_voices;
#endif
    /* Reuse the previous block's buses and ENV5 only after the output job has joined. */
    if (play_queued && output_job >= 0) {
        int failed = output_job && plat_cpu2_wait() != 0;
        if (failed) {
            recover_output_worker(pending_env);
            play_queued = 0;
        } else if (!output_job) {
            if (split_output)
                render_queued_split(n);
            else
                render_queued_output(n);
        }
        single_core = !plat_cpu2_on();
    }
    take_midi();
    update_pitch_wheel(n);
#if defined(PRISM_FX2_TRIAL) || FX_PM_ADMISSION
    effective_voices = midi_limit;
#endif
    prepare_patch();
    if (perf_serial != patch_serial || (perf_capture && perf_blocks >= 256u)) {
        if (perf_serial != patch_serial)
            attack_peak = steady_peak = 0;
        perf_serial = patch_serial;
        profile_reset();
    }
    if (values[PARAM_ARP_ON] || arp.active) {
        uint32_t arp_start = plat_ticks24();
        arp_render(n);
        uint32_t elapsed = plat_ticks24() - arp_start;
        if (elapsed > arp_peak_ticks)
            arp_peak_ticks = elapsed;
    }
    sync_mpe_voices();
    unsigned mod_limit = prepare_modulation(n, single_core);
    if (prepared_rate != active_params.half_rate)
        retime_voices(active_params.half_rate);
    if (safe_cost) {
        /* MIDI, program changes and modulation can change eligibility after admission. */
#ifndef PRISM_M89_TRIAL
        safe_cost = active_params.half_rate ? 0u : safe_voice_cost(&active_params);
#else
        safe_cost = safe_voice_cost(&active_params);
#endif
        if (!safe_cost) {
            unsigned original = single_core ? prism_budget_limit(&active_params, 56u) : active_params.limit;
            if (mod_limit > original)
                mod_limit = original;
        }
    }
    if (use_dry_credit && (single_core || dry_serial != patch_serial)) {
        /* A MIDI edit in the admission block can send the voices back to the
           general renderer. Reapply the current budget before rendering. */
        unsigned revised = single_core ? 0u : safe_dry_limit(&active_params);
        unsigned original = single_core ? prism_budget_limit(&active_params, 56u) : active_params.limit;
        if (revised <= original) {
            revised = original;
            dry_credit_active = 0;
        }
        if (mod_limit > revised)
            mod_limit = revised;
    }
    unsigned revised_complex = use_complex_credit ? safe_complex_limit(&active_params, single_core) : 0;
    unsigned effects = fx_cost(&active_fx);
    if (effects) {
        unsigned points = single_core ? 56u : 104u;
        active_params.global_cost += (int)effects;
        if (modulation_count)
            points -= voice_modulation ? (single_core ? 11u : 19u) : (single_core ? 6u : 10u);
        unsigned fx_limit = prism_budget_limit(&active_params, points);
        if (safe_cost)
            fx_limit = safe_voice_limit(&active_params, points, safe_cost);
        for (unsigned k = 0; k < PRISM_VOICES && voice_modulation; k++) {
            if (voice_params[k]) {
                unsigned limit_with_fx = prism_budget_limit(voice_params[k], points - effects);
                if (limit_with_fx < fx_limit)
                    fx_limit = limit_with_fx;
            }
        }
        if (effects < last_fx_cost)
            load_cap = PRISM_VOICES;
        if (mod_limit > fx_limit)
            mod_limit = fx_limit;
    } else if (last_fx_cost) {
        load_cap = PRISM_VOICES;
    }
    last_fx_cost = effects;
    if (use_complex_credit) {
        unsigned original = single_core ? prism_budget_limit(&active_params, 56u) : active_params.limit;
        unsigned ordinary = mod_limit < original ? mod_limit : original;
        mod_limit = revised_complex > ordinary ? revised_complex : ordinary;
        unsigned revised_ceiling = voice_ceiling((unsigned)values[PARAM_GLOBAL_CEILING]);
        if (mod_limit > revised_ceiling)
            mod_limit = revised_ceiling;
        safe_complex_active = revised_complex > ordinary && limit > ordinary && mod_limit > ordinary;
    }
    if (!values[PARAM_GLOBAL_GUARD] && limit > mod_limit) {
        limit = mod_limit;
        limit_reason = "DSP COST";
    }
    /* Six crossfading voices on the heaviest patches can miss six
       consecutive deadlines. Avoid a third voice per core on that switch.
       Restrict this to carried notes, never an idle preset selection. */
    int heavy = mod_limit <= 2 || active_params.limit <= 2;
    /* Reserve transition headroom for three modulated
       oscillators when distortion and the FX chain are also active. */
    int crossfade_load = effects && modulation_count &&
        (active_params.enabled & 7u) == 7u && active_params.dist_type;
    if (!switch_count && !single_core && values[PARAM_GLOBAL_GUARD] &&
        limit > 4 && (heavy || crossfade_load) && !active_params.half_rate) {
        unsigned carried = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            carried += synth.voice[i].stage != PRISM_IDLE;
        if (carried > 4) {
            limit = load_cap = 4;
            headroom_blocks = 0;
            limit_reason = "SWITCH LOAD";
        }
    }
    limit = bind_delays(limit);
    if (limit != effective_voices) {
        effective_voices = limit;
        prism_trim(&synth, limit, controls.steal);
    }
    unsigned active = 0, active_mask = 0, sounding_mask = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (synth.voice[i].stage != PRISM_IDLE || synth.voice[i].tail != 0.0f) {
            active++;
            active_mask |= 1u << i;
            if (synth.voice[i].stage != PRISM_IDLE)
                sounding_mask |= 1u << i;
        }
    }
#ifdef PRISM_FX2_TRIAL
    unsigned trace_attacks = 0, trace_tails = 0;
    int record_trace = FX2_MODE >= FX2_TRACE && FX2_MODE <= FX2_BURST_BOTH;
    trace_capture = record_trace && trace_used < FX2_TRACE_ROWS &&
        (trace_used || (active >= 20u && synth.age != previous_age));
    if (record_trace)
        perf_capture = 0;
    if (trace_capture) {
        trace_lane[0].kernel_blocks = trace_lane[1].kernel_blocks = 0;
        trace_lane[0].general_blocks = trace_lane[1].general_blocks = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            trace_attacks += synth.voice[i].stage == PRISM_ATTACK;
            trace_tails += synth.voice[i].tail != 0.0f;
        }
    }
#endif
    if (perf_capture) {
        perf_voices = perf_notes = 0;
        for (unsigned i = 0; i < PRISM_VOICES; i++) {
            const struct prism_voice *v = &synth.voice[i];
            if (v->stage == PRISM_IDLE || v->stage == PRISM_RELEASE)
                continue;
            perf_voices++;
            unsigned first = 1;
            for (unsigned j = 0; j < i; j++) {
                const struct prism_voice *prior = &synth.voice[j];
                first &= prior->stage == PRISM_IDLE || prior->stage == PRISM_RELEASE ||
                    prior->note != v->note || prior->source != v->source;
            }
            perf_notes += first;
        }
    }
    if (active) {
        /* Update the shared table before either render lane can read it. */
        for (unsigned k = 0; k < PRISM_OSCS; k++) {
            if (controls.osc[k].wave == PRISM_SPECTRAL && (active_params.enabled & (1u << k))) {
                prism_evolve_block();
                break;
            }
        }
    }
    unsigned prefix_a = 0, prefix_b = 0, assigned = 0;
    if (post_running) {
        /* A lone early voice on an even split can leave CPU2 a full voice
           behind. Start a pair only when at least one voice should fit before
           FX finish. An odd split can always use its extra primary voice. */
        if (active && !active_params.share_ladder && !active_params.global_source &&
            !active_params.half_rate) {
            assigned = active > 1 ? split_lanes(active_mask, sounding_mask, active) : 0;
            unsigned a = active_mask & ~assigned, b = assigned;
            int extra = __builtin_popcount(a) > __builtin_popcount(b);
            while (a && plat_cpu2_busy()) {
                uint32_t now = plat_ticks24();
#ifndef PLAT_HOST
                /* A crossfade is more expensive than the settled voice.
                   With equal lanes, avoid serializing an entire voice behind
                   the previous patch's FX on the first transition block. */
                if (!extra && (!switch_count ||
                    (voice_serial == patch_serial &&
                     now - post_start + voice_ticks >= expected_post)))
                    break;
#else
                (void)post_start;
                (void)expected_post;
#endif
                unsigned bit = a & (0u - a);
                prism_render_lane_continue(synth.voice, PRISM_VOICES, &active_params, voice_params,
                    mix_a[0], mix_a[1], 0, n, profile_lane(0), bit, prefix_a != 0);
                voice_ticks = plat_ticks24() - now;
                voice_serial = patch_serial;
                prefix_a |= bit;
                a ^= bit;
                if (extra) {
                    extra = 0;
                    continue;
                }
                if (!b || !plat_cpu2_busy())
                    break;
                bit = b & (0u - b);
                prism_render_lane_continue(synth.voice, PRISM_VOICES, &active_params, voice_params,
                    mix_b[0], mix_b[1], 0, n, profile_lane(0), bit, prefix_b != 0);
                prefix_b |= bit;
                b ^= bit;
            }
        }
        if (plat_cpu2_wait() != 0) {
            synth.fx = (struct prism_fx){.memory = &fx_memory};
            play_queued = 0;
            single_core = 1;
        }
    }
    uint32_t control_end = perf_capture ? plat_ticks24() : 0;
#if PRISM_PERF_FADE_RESUME == 2
    prism_fade_resume_safe = !values[PARAM_GLOBAL_GUARD];
#endif
    /* The worker owns its slots until join. Keep their starting state for replay. */
    int queue_output = 0;
    uint32_t output_start = 0;
#if PRISM_ALT_REVERB
    int overlap = n == APP_BLOCK && !last_rate && !single_core && !had_pending &&
        !values[PARAM_GLOBAL_CPU2_FX] && overlap_eligible(active_mask, sounding_mask, active);
    if (overlap) {
        overlap_render(lr, n, master_q12, active_mask, active);
    } else
#endif
    {
        int offloaded = 0;
        unsigned worker_mask = 0;
        last_worker_ticks = 0;
        uint32_t launch = control_end;
        unsigned frames = n >> active_params.half_rate;
        if (active > 1 && !single_core && FM1B_CPU2) {
            worker_mask = prefix_a ? assigned & ~prefix_b : split_lanes(active_mask, sounding_mask, active);
            uint32_t split_end = perf_capture ? plat_ticks24() : 0;
            if (worker_mask) {
                if (prefix_b) {
                    memcpy(partial_b, mix_b, sizeof partial_b);
                    worker_accumulate = 1;
                }
                snapshot_worker_voices(worker_mask);
                uint32_t snapshot_end = perf_capture ? plat_ticks24() : 0;
                worker_delay_checkpoint(frames, 0);
                launch = perf_capture ? plat_ticks24() : 0;
                offloaded = plat_cpu2_run(render_worker, frames);
                if (perf_capture) {
                    handoff_ticks[HANDOFF_SPLIT] += split_end - control_end;
                    handoff_ticks[HANDOFF_SNAPSHOT] += snapshot_end - split_end;
                    handoff_ticks[HANDOFF_RINGS] += launch - snapshot_end;
                }
            }
        }
        if (perf_capture) {
            perf_worker_voices = offloaded ? (unsigned)__builtin_popcount(worker_mask) : 0;
            perf_primary_voices = active - perf_worker_voices;
        }
        uint32_t primary_start = perf_capture ? plat_ticks24() : 0;
        prism_render_lane_continue(synth.voice, PRISM_VOICES, &active_params, voice_params,
                                   mix_a[0], mix_a[1], active_params.global_source ? mod_a : 0,
                                   frames, profile_lane(0), prefix_a ? active_mask & ~(prefix_a | assigned) :
                                   offloaded ? active_mask & ~worker_mask : active_mask, prefix_a != 0);
        uint32_t primary_end = perf_capture ? plat_ticks24() : 0;
        int joined = FM1B_CPU2 && offloaded && plat_cpu2_wait() == 0;
#ifdef PLAT_HOST
        if (joined && fail_worker_once) {
            fail_worker_once = 0;
            worker_replays++;
            joined = 0;
        }
#endif
        uint32_t join_end = perf_capture ? plat_ticks24() : 0;
        if (joined) {
#ifdef PRISM_HANDOFF_TRIAL
            if (!(HANDOFF_FLAGS & HANDOFF_IN_PLACE))
                for (unsigned w = 0; w < worker_count; w++)
                    synth.voice[worker_slots[w]] = worker_voices[w];
#endif
            if (perf_capture) {
                handoff_ticks[HANDOFF_JOIN] += join_end - primary_end;
                handoff_ticks[HANDOFF_COMMIT] += plat_ticks24() - join_end;
            }
        } else {
            if (offloaded) {
                if (HANDOFF_FLAGS & HANDOFF_IN_PLACE)
                    for (unsigned w = 0; w < worker_count; w++)
                        memcpy(&synth.voice[worker_slots[w]], WORKER_SNAPSHOT(w), WORKER_STATE_BYTES);
                worker_delay_checkpoint(frames, 1);
            }
            if (offloaded && prefix_b)
                memcpy(mix_b, partial_b, sizeof partial_b);
            prism_render_lane_continue(synth.voice, PRISM_VOICES, &active_params, voice_params,
                                       mix_b[0], mix_b[1], active_params.global_source ? mod_b : 0,
                                       frames, profile_lane(0), prefix_a ? assigned & ~prefix_b :
                                       offloaded ? worker_mask : 0, prefix_b != 0);
        }
        output_start = perf_capture ? plat_ticks24() : 0;
#ifdef PRISM_FX2_TRIAL
        if (trace_capture)
            output_start = plat_ticks24();
#endif
        rate_change = active_params.half_rate != last_rate;
        if (rate_change)
            memset(history, 0, sizeof history);
        if (active_params.half_rate) {
            upsample_sum(mix_a[0], mix_b[0], n, history[0]);
            upsample_sum(mix_a[1], mix_b[1], n, history[1]);
            if (active_params.global_source)
                upsample_sum(mod_a, mod_b, n, history[2]);
            else
                memset(history[2], 0, sizeof history[2]);
        }
        if (FM1B_CPU2 && !plat_cpu2_on())
            prism_output_worker_set(0, 0);
        queue_output = values[PARAM_GLOBAL_CPU2_FX] && !active_params.half_rate &&
            n == APP_BLOCK && FM1B_CPU2 && plat_cpu2_on();
        if (queue_output) {
            output_pipeline.params = active_params;
            output_pipeline.fx = active_fx;
            output_pipeline.level = patch_output_level;
            output_pipeline.pan = values[PARAM_PAN];
            output_pipeline.pending = 1;
            if (!play_queued)
                memset(lr, 0, n * 2u * sizeof *lr);
        } else {
            prism_output_chain(&synth, &active_params, &active_fx, lr, mix_a[0], mix_a[1], mix_b[0], mix_b[1],
                            active_params.global_source ? mod_a : 0, active_params.global_source ? mod_b : 0,
                            n, master_q12, patch_output_level, values[PARAM_PAN]);
        }
        if (perf_capture) {
            profile_record(PERF_PREPARE, (offloaded ? launch : primary_start) - control_end);
            profile_record(PERF_PRIMARY, primary_end - primary_start + (offloaded ? 0 : output_start - primary_end));
            profile_record(PERF_WORKER, last_worker_ticks);
            profile_record(PERF_WAIT, offloaded ? output_start - primary_end : 0);
        }
    }
    if (rate_change || had_pending != queue_output || (had_pending && !play_queued)) {
        unsigned fade = n < 64 ? n : 64;
        for (unsigned i = 0; i < fade; i++)
            for (unsigned ch = 0; ch < 2; ch++) {
                unsigned at = 2*i + ch;
                lr[at] = last_output[ch] + (int32_t)(((float)lr[at] - last_output[ch]) * (float)i / fade);
            }
    }
    last_output[0] = lr[2*n-2];
    last_output[1] = lr[2*n-1];
    last_rate = active_params.half_rate;
    uint32_t ticks = plat_ticks24() - start;
    if (switch_count < 8)
        switch_ticks[switch_count++] = ticks;
    unsigned *peak = synth.age != previous_age ? &attack_peak : &steady_peak;
    previous_age = synth.age;
    if (ticks > *peak)
        *peak = ticks;
    if (perf_capture) {
        profile_record(PERF_CONTROL, control_end - start);
#if PRISM_ALT_REVERB
        if (!overlap)
#endif
            profile_record(PERF_OUTPUT, start + ticks - output_start);
        profile_record(PERF_TOTAL, ticks);
        perf_blocks++;
    }
    if (ticks > peak_ticks[active])
        peak_ticks[active] = ticks;
    unsigned threshold = values[PARAM_GLOBAL_GUARD] ? LOAD_FLOOR_TICKS / 78u * 90u : LOAD_FLOOR_TICKS;
    unsigned xruns = plat_xruns();
#ifdef PLAT_HOST
    xruns += test_deadline_misses;
    if (test_late_copies && active == test_late_copies) {
        /* Emulate the historical late block. DMA exposes the miss on the next render. */
        ticks = active == 7u ? 139866u : 140123u;
        test_late_copies = 0;
        test_deadline_misses++;
    }
#endif
#if defined(PRISM_FX2_TRIAL) || FX_PM_ADMISSION
    previous_render_voices = active;
    previous_render_ticks = ticks;
    previous_render_serial = patch_serial;
#endif
#ifdef PRISM_FX2_TRIAL
    if (trace_capture) {
        unsigned i = trace_used;
        trace_rows[i].total = ticks;
        trace_rows[i].output = start + ticks - output_start;
        trace_rows[i].active = (unsigned char)active;
        trace_rows[i].attack = (unsigned char)trace_attacks;
        trace_rows[i].tails = (unsigned char)trace_tails;
        trace_rows[i].kernels = (unsigned char)(trace_lane[0].kernel_blocks + trace_lane[1].kernel_blocks);
        trace_rows[i].general = (unsigned char)(trace_lane[0].general_blocks + trace_lane[1].general_blocks);
        trace_rows[i].xruns = (unsigned char)(xruns - previous_xruns);
        trace_used++;
    }
#endif
    /* At four voices a fifth adds a third full job on one core. Keep
       the current chord when this patch already uses most of the block. */
    if (!single_core && values[PARAM_GLOBAL_GUARD] && heavy &&
        active == 4 && active_mask == sounding_mask && load_cap > 4 &&
        ticks > LOAD_FLOOR_TICKS * 9u / 10u)
        load_cap = 4;
    if ((ticks > threshold || xruns != previous_xruns) && active > 1) {
        if (load_cap >= active)
            load_cap = active - 1u;
        headroom_blocks = 0;
    } else if (load_cap < PRISM_VOICES && (!active || load_cap <= active) && ticks < threshold * 2u / 3u) {
        /* Existing notes keep their slots. The next note-on can use the recovered headroom. */
        if (++headroom_blocks >= 128u) {
            load_cap++;
            headroom_blocks = 0;
        }
    } else {
        headroom_blocks = 0;
    }
    previous_xruns = xruns;
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    reset_remote();
    midi_wheel = bend = 8192;
    pressure = panel_pressure = 0;
    memset(cc_values, 0, sizeof cc_values);
    oct_direction = 0;
    oct_position = 0;
    patch_dirty = 1;
    prism_ui.chord_hold = prism_ui.strum_down = 0;
    prism_ui.chord_root_key = NKEYS;
    memset(&prism_ui.chord_gesture, 0, sizeof prism_ui.chord_gesture);
    arp_release();
    memset(&arp, 0, sizeof arp);
    midi_key_count = 0;
    memset(mpe_input, 0, sizeof mpe_input);
    memset(midi_sustain, 0, sizeof midi_sustain);
    for (unsigned key = 0; key < NKEYS; key++)
        if (prism_ui.key_echo[key])
            for (unsigned k = 0; k < (prism_ui.strum_key == key + 1u ?
                    prism_ui.strum_started : prism_ui.key_count[key]); k++)
                send_note(prism_ui.key_notes[key][k], 0);
    prism_ui.strum_key = 0;
    memset(prism_ui.key_count, 0, sizeof prism_ui.key_count);
    memset(prism_ui.root_age, 0, sizeof prism_ui.root_age);
    memset(&synth, 0, sizeof synth);
    for (unsigned k = 0; k < 2; k++)
        synth.global_filter[k].delay = global_combs[k];
    output_pipeline.pending = 0;
    memset(history, 0, sizeof history);
    last_output[0] = last_output[1] = 0;
    attack_peak = steady_peak = last_rate = delays_in_use = 0;
    previous_age = synth.age;
    previous_xruns = plat_xruns();
    limit_reason = "PATCH";
    synth.fx.memory = &fx_memory;
    plat_unlock(lock);
}

int app_param(uint32_t i, plat_param_t *param)
{
    if (i >= PARAM_COUNT)
        return -1;
    *param = param_defs[i];
    return 0;
}

const char *app_param_group(uint32_t group)
{
    return group < sizeof param_groups / sizeof *param_groups ? param_groups[group] : 0;
}

int32_t app_param_get(uint32_t i)
{
    return i < PARAM_COUNT ? values[i] : 0;
}

int32_t app_param_set(uint32_t i, int32_t value)
{
    if (i >= PARAM_COUNT)
        return 0;
    const plat_param_t *def = &param_defs[i];
    value = clamp(value, def->min, def->max);
    if (i == PARAM_GLOBAL_CEILING && voice_ceiling((unsigned)value) > 8u)
        value = 1;
    if (value && is_destination(i) && target_index(value) < 0)
        value = 0;
    if (values[i] != value) {
        uint32_t lock = plat_lock();
        values[i] = value;
        patch_dirty = 1;
        if (i == PARAM_OCTAVE || (i >= PARAM_GLOBAL_TRANSPOSE && i <= PARAM_CHORD_LIGHTS) || i == PARAM_CHORD_LAYOUT)
            prism_ui.chord_dirty = 1;
        if (i == PARAM_POLY)
            prism_set_voice_limit(&synth, (unsigned)value);
        plat_unlock(lock);
        prism_ui.dirty = prism_ui.redraw = 1;
    }
    return value;
}

#include "src/patch/store.h"

#include "src/patch/settings.h"
#include "src/midi/peer.h"

int app_file_busy(void)
{
    return app_notes_held();
}

#if defined(PLAT_HOST) && PRISM_PERF_PHASER_SPLIT
static int fail_output_once;
static unsigned output_replays;

static int output_worker_join(void)
{
    int result = plat_cpu2_wait();
    if (!result && fail_output_once) {
        fail_output_once = 0;
        output_replays++;
        return -1;
    }
    return result;
}
#endif

static int output_worker_dispatch(void (*job)(uint32_t), uint32_t frames)
{
    return FM1B_CPU2 && plat_cpu2_on() && plat_cpu2_run(job, frames);
}

void app_init(void)
{
    oct_direction = 0;
    oct_position = 0;
    plat_usb_audio_full(1);
    memset(&prism_ui, 0, sizeof prism_ui);
    memset(&chord_midi, 0, sizeof chord_midi);
    memset(&synth, 0, sizeof synth);
    for (unsigned k = 0; k < 2; k++)
        synth.global_filter[k].delay = global_combs[k];
    output_pipeline.pending = 0;
    memset(history, 0, sizeof history);
    last_output[0] = last_output[1] = 0;
    attack_peak = steady_peak = last_rate = delays_in_use = 0;
    previous_age = synth.age;
    previous_xruns = plat_xruns();
    limit_reason = "PATCH";
    synth.fx.memory = &fx_memory;
    memset(peak_ticks, 0, sizeof peak_ticks);
    memset(perf_ticks, 0, sizeof perf_ticks);
    memset(handoff_ticks, 0, sizeof handoff_ticks);
    memset(lane_stats, 0, sizeof lane_stats);
    perf_blocks = perf_round = perf_capture = 0;
    cached_active = cached_worker = 0;
#ifdef PLAT_HOST
    fail_worker_once = worker_replays = 0;
    test_late_copies = test_deadline_misses = 0;
    overlap_fail_chunk = overlap_replays = 0;
#endif
    load_cap = PRISM_VOICES;
    dry_credit_active = 0;
    safe_complex_active = 0;
    last_complexity = last_fx_cost = headroom_blocks = 0;
    prism_init_models();
    if (FM1B_CPU2 && plat_cpu2_set(1) == 0)
#if defined(PLAT_HOST) && PRISM_PERF_PHASER_SPLIT
        prism_output_worker_set(output_worker_dispatch, output_worker_join);
#else
        prism_output_worker_set(output_worker_dispatch, plat_cpu2_wait);
#endif
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        values[i] = param_defs[i].def;
    memset(learned_cc, 0, sizeof learned_cc);
    memset(cc_values, 0, sizeof cc_values);
    learn_target = last_learned = 0;
    midi_wheel = bend = 8192;
    panel_pressure = 0;
    memset(&arp, 0, sizeof arp);
    arp_peak_ticks = clock_stopped = midi_key_count = 0;
    memset(midi_sustain, 0, sizeof midi_sustain);
    memset(mpe_input, 0, sizeof mpe_input);
    mpe_mode = 0;
    prism_ui.chord_root_key = NKEYS;
    pressure = clock_pulses = last_clock = clock_interval = 0;
    reset_modulation();
#ifndef PLAT_HOST
    touch_on(1);
#endif
    selected_slot = -1;
    upload.active = 0;
    patch_title(0);
    values[PARAM_POLY] = 6; /* New INIT. Sparse PRP1 files retain the historical default of four. */
    memset(favorite_ids, 0, sizeof favorite_ids);
    restore_settings();
    controller_init();
    if (selected_slot >= 0) {
        unsigned slot = (unsigned)selected_slot % PATCH_SLOTS;
        const uint8_t *bank = bank_data((unsigned)selected_slot / PATCH_SLOTS);
        unsigned n = bank ? slot_length(bank, slot) : 0;
        const uint8_t *patch = n ? slot_data(bank, slot) : 0;
        patch_title(patch && patch_valid(patch, n) ? patch : 0);
    }
    patch_dirty = 1;
    prepare_patch();
    effective_voices = render_params.limit;
}

static void perf_report(void (*line)(const char *));
#ifdef PRISM_BENCH
static void bench_frame(void);
#endif
#include "src/ui/panel.h"
#include "src/ui/splash.h"
#ifdef PRISM_BENCH
#include "src/bench/report.h"
#endif

/* Each transport line stays under the 43-character text payload. */
static void profile_pair(void (*line)(const char *text), char *out, char *text,
                         const struct prism_tick_count *measurement)
{
    out = append_number(append_text(out, " "), (int)measurement->ticks, 1);
    append_number(append_text(out, " "), (int)measurement->count, 1);
    line(text);
}

static void perf_report(void (*line)(const char *))
{
    char text[88];
    char *out;
#ifdef PLAT_HOST
    out = append_number(append_text(text, "M8 PERF BLOCKS "), (int)perf_blocks, 1);
    for (unsigned i = 0; i < PERF_COUNT; i++)
        out = append_number(append_text(out, " "), (int)(perf_ticks[i] / (perf_blocks ? perf_blocks : 1u)), 1);
    line(text);
#endif
    append_text(append_text(text, "M89 CAP "), limit_reason);
    line(text);
    out = append_number(append_text(text, "M89 COVERAGE "), (int)perf_notes, 1);
    out = append_number(append_text(out, " "), (int)perf_voices, 1);
    out = append_number(append_text(out, " "), (int)(lane_stats[0].kernel_blocks + lane_stats[1].kernel_blocks), 1);
    append_number(append_text(out, " "), (int)(lane_stats[0].general_blocks + lane_stats[1].general_blocks), 1);
    line(text);
    const char *labels[] = {"CONTROL", "SETUP", "PRIMARY", "WORKER", "JOIN", "OUTPUT", "TOTAL"};
    for (unsigned i = 0; i < PERF_COUNT; i++) {
        out = append_text(append_text(text, "M81 "), labels[i]);
        append_number(append_text(out, " "), (int)(perf_ticks[i] / (perf_blocks ? perf_blocks : 1u)), 1);
        line(text);
    }
    static const char *const handoff_labels[] = {"SPLIT", "SNAPSHOT", "RINGS", "JOIN", "COMMIT"};
    for (unsigned i = 0; i < HANDOFF_STAGES; i++) {
        out = append_text(append_text(text, "WORKER HANDOFF "), handoff_labels[i]);
        append_number(append_text(out, " "), (int)(handoff_ticks[i] / (perf_blocks ? perf_blocks : 1u)), 1);
        line(text);
    }
    out = append_number(append_text(text, "M90 SPLIT "), (int)perf_primary_voices, 1);
    append_number(append_text(out, " "), (int)perf_worker_voices, 1);
    line(text);
    append_number(append_text(text, "FX OVERLAP BLOCKS "), (int)perf_overlap_blocks, 1);
    line(text);
    for (unsigned base = 0; base < switch_count; base += 4) {
        out = append_text(text, base ? "PATCH LATE" : "PATCH EARLY");
        for (unsigned i = base; i < base + 4 && i < switch_count; i++)
            out = append_number(append_text(out, " "), (int)switch_ticks[i], 1);
        line(text);
    }
    append_number(append_text(text, "M81 BLOCKS "), (int)perf_blocks, 1);
    line(text);
    append_number(append_text(text, "M81 ATTACK PEAK "), (int)attack_peak, 1);
    line(text);
    append_number(append_text(text, "M81 STEADY PEAK "), (int)steady_peak, 1);
    line(text);
    for (unsigned lane = 0; lane < 2; lane++) {
#ifndef PLAT_HOST
        const char *stages[] = {" OSC ", " FILTER ", " AMP "};
        for (unsigned k = 0; k < PRISM_STAGE_COUNT; k++) {
            out = append_number(append_text(text, "M81 LANE "), (int)lane, 1);
            append_number(append_text(out, stages[k]), (int)lane_stats[lane].ticks[k], 1);
            line(text);
        }
        out = append_number(append_text(text, "M81 LANE "), (int)lane, 1);
        append_number(append_text(out, " FRAMES "), (int)lane_stats[lane].samples, 1);
#else
        out = append_number(append_text(text, "M8 PERF LANE "), (int)lane, 1);
        out = append_number(append_text(out, " "), (int)lane_stats[lane].samples, 1);
        for (unsigned k = 0; k < PRISM_STAGE_COUNT; k++)
            out = append_number(append_text(out, " "), (int)lane_stats[lane].ticks[k], 1);
#endif
        line(text);
        out = append_number(append_text(text, "M8 PERF FAST "), (int)lane, 1);
        out = append_number(append_text(out, " "), (int)lane_stats[lane].fast_samples, 1);
        append_number(append_text(out, " "), (int)lane_stats[lane].fast_ticks, 1);
        line(text);
        out = append_number(append_text(text, "M85 U "), (int)lane, 1);
        profile_pair(line, out, text, &lane_stats[lane].uncoupled);
        for (unsigned type = 0; type < 2; type++) {
            for (unsigned k = 0; k < PRISM_OSCS; k++) {
                for (unsigned src = 0; src < PRISM_SOURCES - 1u; src++) {
                    const struct prism_tick_count *cell = &lane_stats[lane].coupled[type][k][src];
                    if (!cell->count)
                        continue;
                    out = append_number(append_text(text, type ? "M85 X " : "M85 C "), (int)lane, 1);
                    out = append_number(append_text(out, " "), (int)k + 1, 1);
                    out = append_number(append_text(out, " "), (int)src + 1, 1);
                    profile_pair(line, out, text, cell);
                }
            }
        }
        for (unsigned k = 0; k < 2; k++) {
            out = append_number(append_text(text, "M85 F "), (int)lane, 1);
            out = append_number(append_text(out, " "), (int)k + 1, 1);
            profile_pair(line, out, text, &lane_stats[lane].filter_fm[k]);
        }
    }
}

void app_log(void (*line)(const char *text))
{
#ifdef PRISM_BENCH
    bench_report(line);
#endif
    static const char digits[] = "0123456789ABCDEF";
    char text[] = "GRAVITONE FLASH 000000";
    for (unsigned i = 0; i < 6; i++)
        text[sizeof text - 7u + i] = digits[(flash_jedec >> (20 - 4 * i)) & 15u];
    line(text);
    for (unsigned i = 0; i <= PRISM_VOICES; i += 3) {
        char profile[40];
        char *out = append_number(append_text(profile, "M5 T24 "), (int)i, 1);
        for (unsigned j = i; j < i + 3 && j <= PRISM_VOICES; j++)
            out = append_number(append_text(out, " "), (int)peak_ticks[j], 1);
        line(profile);
    }
    char core[40];
    char *out = append_number(append_text(core, "M5 CORE2 "), FM1B_CPU2 ? plat_cpu2_on() : 0, 1);
    out = append_number(append_text(out, " FAIL "), FM1B_CPU2 ? plat_cpu2_gave_up() : 0, 1);
    append_number(append_text(out, " XRUN "), (int)plat_xruns(), 1);
    line(core);
    char workload[64];
    out = append_number(append_text(workload, "M5 ROUTE "), render_params.route, 1);
    out = append_number(append_text(out, " F3 "), render_params.filter[2].model >= 0, 1);
    out = append_number(append_text(out, " DIST "), render_params.dist_type, 1);
    out = append_number(append_text(out, " COUPLED "), (int)render_params.coupled, 1);
    append_number(append_text(out, " STACK "), FM1B_CPU2 ? (int)plat_cpu2_stack() : 0, 1);
    line(workload);
    char fx_line[40];
    out = append_number(append_text(fx_line, "M5 FX MASK "), (int)active_fx.mask, 1);
    append_number(append_text(out, " COST "), (int)last_fx_cost, 1);
    line(fx_line);
    char capacity[40];
    out = append_number(append_text(capacity, "M5 LIMIT "), (int)effective_voices, 1);
    append_number(append_text(out, " LOAD CAP "), (int)load_cap, 1);
    line(capacity);
    append_number(append_text(capacity, "SAFE COMPLEX "), safe_complex_active, 1);
    line(capacity);
    char clock[32];
    append_number(append_text(clock, "M5 CLK KHZ "), (int)plat_cpu_khz(), 1);
    line(clock);
    char arp_line[64];
    out = append_number(append_text(arp_line, "M7 ARP PEAK T24 "), (int)arp_peak_ticks, 1);
    append_number(append_text(out, " KEYS "), arp.count, 1);
    line(arp_line);
    out = append_number(append_text(capacity, "M85 NOTES "), (int)perf_notes, 1);
    append_number(append_text(out, " COPIES "), (int)perf_voices, 1);
    line(capacity);
    out = append_number(append_text(capacity, "M87 KERNEL "), (int)(lane_stats[0].kernel_blocks + lane_stats[1].kernel_blocks), 1);
    append_number(append_text(out, " GENERAL "), (int)(lane_stats[0].general_blocks + lane_stats[1].general_blocks), 1);
    line(capacity);
    if (selected_slot >= 0) {
        out = append_text(capacity, "M87 SLOT ");
        *out++ = (char)('A' + (unsigned)selected_slot / PATCH_SLOTS);
        append_number(out, (int)((unsigned)selected_slot % PATCH_SLOTS + 1u), 3);
        line(capacity);
    }
#ifdef PRISM_FX2_TRIAL
    if (FX2_MODE == 60u) {
        uint32_t result[2];
        prism_fx2_bench(plat_ticks24, result);
        char bench[64];
        char *end = append_number(append_text(bench, "FX2 CHAIN "), (int)result[0], 1);
        append_number(append_text(end, " "), (int)result[1], 1);
        line(bench);
    }
    if (FX2_MODE >= FX2_TRACE && FX2_MODE <= FX2_BURST_BOTH) {
        for (unsigned i = 0; i < trace_used; i++) {
            char record[80];
            char *end = append_number(append_text(record, "FX2 BLOCK "), (int)i, 1);
            const unsigned data[] = {trace_rows[i].total, trace_rows[i].output, trace_rows[i].active,
                trace_rows[i].attack, trace_rows[i].tails, trace_rows[i].kernels,
                trace_rows[i].general, trace_rows[i].xruns};
            for (unsigned k = 0; k < sizeof data / sizeof *data; k++)
                end = append_number(append_text(end, " "), (int)data[k], 1);
            line(record);
        }
    }
#endif
    perf_report(line);
}
