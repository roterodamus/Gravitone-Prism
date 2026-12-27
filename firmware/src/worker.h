/* SPDX-License-Identifier: GPL-3.0-only */
enum { PERF_CONTROL, PERF_PREPARE, PERF_PRIMARY, PERF_WORKER, PERF_WAIT, PERF_OUTPUT, PERF_TOTAL, PERF_COUNT };
static struct prism_profile lane_stats[2];
static uint32_t perf_ticks[PERF_COUNT], last_worker_ticks;
static unsigned perf_blocks, perf_round, perf_capture, perf_voices, perf_notes, perf_serial;
static unsigned perf_primary_voices, perf_worker_voices;
static unsigned perf_overlap_blocks;
#ifdef PLAT_HOST
static unsigned overlap_fail_chunk, overlap_replays;
#endif
enum { HANDOFF_SPLIT, HANDOFF_SNAPSHOT, HANDOFF_RINGS, HANDOFF_JOIN, HANDOFF_COMMIT, HANDOFF_STAGES };
static uint32_t handoff_ticks[HANDOFF_STAGES];

static void profile_reset(void)
{
    memset(perf_ticks, 0, sizeof perf_ticks);
    memset(handoff_ticks, 0, sizeof handoff_ticks);
    memset(lane_stats, 0, sizeof lane_stats);
    perf_blocks = perf_overlap_blocks = 0;
    lane_stats[0].clock = lane_stats[1].clock = plat_ticks24;
}
#ifdef PLAT_HOST
static unsigned perf_test;
#endif

static void profile_record(unsigned stage, uint32_t ticks)
{
    perf_ticks[stage] += ticks;
}

#ifdef PRISM_FX2_TRIAL
static struct prism_profile trace_lane[2];
enum { FX2_TRACE_ROWS = 32 };
static struct {
    uint32_t total, output;
    unsigned char active, attack, tails, kernels, general, xruns;
} trace_rows[FX2_TRACE_ROWS];
static unsigned trace_capture;
#endif

static struct prism_profile *profile_lane(unsigned lane)
{
#ifdef PRISM_FX2_TRIAL
    if (trace_capture)
        return &trace_lane[lane];
#endif
    return perf_capture ? &lane_stats[lane] : 0;
}

static unsigned voice_path_credit(const struct prism_render_params *p, const struct prism_voice *v)
{
    if (prism_sparse_pm_supported(p, v))
        return ((unsigned)p->complexity + 3u) / 4u;
#ifdef PRISM_M89_TRIAL
    if (PRISM_M89_ENABLED(M89_VOICES) && prism_block_path(p, v))
        return prism_m89_credit;
#endif
    return 0;
}

/* Put expensive voices first. Cap the second lane at the number of rollback buffers. */
static unsigned split_lanes(unsigned active, unsigned sounding, unsigned copies)
{
#if PRISM_PERF_SIX_SPLIT
    if (copies == 6u && sounding == active && !active_params.share_ladder) {
        unsigned worker = 0;
        for (unsigned pairs = active; pairs; ) {
            pairs &= pairs - 1u;
            worker |= pairs & (0u - pairs);
            pairs &= pairs - 1u;
        }
        return worker;
    }
#endif
    if ((HANDOFF_FLAGS & HANDOFF_SCHEDULE) && active == sounding &&
        !active_params.share_ladder && !voice_modulation
#ifdef PRISM_M89_TRIAL
        && !PRISM_M89_ENABLED(M89_BALANCE)
#endif
    ) {
        /* Equal costs and no shared group give the original alternating
           assignment in slot order. The same active mask reuses it. */
        if (cached_active != active) {
            unsigned mask = 0;
            for (unsigned pairs = active; pairs; ) {
                pairs &= pairs - 1u;
                if (!pairs)
                    break;
                unsigned worker = pairs & (0u - pairs);
                mask |= worker;
                pairs ^= worker;
            }
            cached_active = active;
            cached_worker = mask;
        }
        int dense = balance_dense_pm && copies >= 21u && copies <= 30u &&
            ((copies & 1u) || copies >= 28u);
        int dry_odd = balance_dry_sine && (copies & 1u) && !active_fx.mask;
        /* These loads timed better with one more slot on the worker. Take the
           highest primary slot and keep the original order of the other voices. */
        int safe_supersaw = safe_complex_active && copies == 9u && active_params.waves[0] == PRISM_SUPERSAW;
        if ((dense || dry_odd || safe_supersaw) && !modulation_count) {
            unsigned primary = active & ~cached_worker;
            return cached_worker | (1u << (31u - (unsigned)__builtin_clz(primary)));
        }
        return cached_worker;
    }
    unsigned order[PRISM_VOICES], costs[PRISM_VOICES], count = 0;
    for (unsigned i = 0; i < PRISM_VOICES; i++) {
        if (!(active & (1u << i)))
            continue;
        const struct prism_voice *v = &synth.voice[i];
        const struct prism_render_params *p = voice_params[i] ? voice_params[i] : &active_params;
        costs[i] = v->stage == PRISM_IDLE ? 1u : (unsigned)p->complexity;
#ifdef PRISM_M89_TRIAL
        if (PRISM_M89_ENABLED(M89_BALANCE) && !active_params.global_source) {
            unsigned credit = voice_path_credit(p, v);
            if (credit < costs[i])
                costs[i] -= credit;
        }
#endif
        unsigned at = count++;
        while (at && costs[i] > costs[order[at - 1]]) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = i;
    }
    unsigned main_cost = 0, worker_cost = 0, mask = 0;
    worker_count = 0;
    unsigned remaining = active;
    unsigned shared = active;
    if (active_params.share_ladder)
        for (unsigned i = 0; i < PRISM_VOICES; i++)
            if (voice_params[i])
                shared &= ~(1u << i);
    for (unsigned k = 0; k < count; k++) {
        unsigned slot = order[k], group = 1u << slot;
        if (!(remaining & group))
            continue;
        if (active_params.share_ladder && (shared & group))
            group = prism_shared_mask(synth.voice, PRISM_VOICES, &active_params, shared & remaining, slot);
        unsigned copies = (unsigned)__builtin_popcount(group);
        unsigned cost = costs[slot] * copies;
        if (worker_count + copies <= WORKER_CAPACITY && worker_cost < main_cost) {
            worker_cost += cost;
            mask |= group;
            worker_count += copies;
        } else {
            main_cost += cost;
        }
        remaining &= ~group;
    }
    return mask;
}

static void snapshot_worker_voices(unsigned mask)
{
    worker_voice_mask = mask;
    worker_count = 0;
    for (; mask; mask &= mask - 1u) {
        unsigned slot = (unsigned)__builtin_ctz(mask);
        worker_slots[worker_count] = slot;
#ifdef PRISM_HANDOFF_TRIAL
        if (!(HANDOFF_FLAGS & HANDOFF_IN_PLACE))
            worker_voices[worker_count] = synth.voice[slot];
        else
#endif
            memcpy(WORKER_SNAPSHOT(worker_count), &synth.voice[slot], WORKER_STATE_BYTES);
#ifdef PRISM_HANDOFF_TRIAL
        worker_params[worker_count] = voice_params[slot];
#endif
        worker_count++;
    }
}

static int worker_accumulate;
static float partial_b[2][APP_BLOCK] PLAT_POOL;

static void render_worker(uint32_t frames)
{
    uint32_t start = perf_capture ? plat_ticks24() : 0;
#ifdef PRISM_HANDOFF_TRIAL
    if (!(HANDOFF_FLAGS & HANDOFF_IN_PLACE)) {
        prism_render_lane_measured(worker_voices, worker_count, &active_params, worker_params,
            mix_b[0], mix_b[1], active_params.global_source ? mod_b : 0, frames,
            profile_lane(1), prism_voice_mask(worker_count));
    } else
#endif
    {
        prism_render_lane_continue(synth.voice, PRISM_VOICES, &active_params, voice_params,
            mix_b[0], mix_b[1], active_params.global_source ? mod_b : 0, frames,
            profile_lane(1), worker_voice_mask, worker_accumulate);
    }
    if (perf_capture)
        last_worker_ticks = plat_ticks24() - start;
}
