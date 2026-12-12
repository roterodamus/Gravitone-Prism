/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#if PRISM_PERF_OVERLAP
enum { OVERLAP_FRAMES = PRISM_PERF_OVERLAP };
#else
enum { OVERLAP_FRAMES = 64 };
#endif
_Static_assert(APP_BLOCK % OVERLAP_FRAMES == 0, "overlap slices must fill the audio block");
static unsigned overlap_worker_mask;

static int overlap_eligible(unsigned mask, unsigned sounding, unsigned active)
{
    int front = active_params.dist_type || active_params.filter[2].model >= 0;
    int network = active_fx.reverb_model == PRISM_REVERB_PLATE || active_fx.reverb_model == PRISM_REVERB_HALL;
    return (PRISM_PERF_OVERLAP ? active == 6u : active >= 18u) && mask == sounding && balance_dense_pm && !modulation_count && !voice_modulation &&
        active_fx.mask == PRISM_FX_REVERB && !(active_fx.options & PRISM_FX_LITE) &&
        !front && network &&
        prism_overlap_eligible(synth.voice, &active_params, mask);
}

static void overlap_worker(uint32_t offset)
{
    uint32_t start = perf_capture ? plat_ticks24() : 0;
    prism_overlap_voice_chunk(synth.voice, &active_params, overlap_worker_mask,
                              mix_b[0] + offset, mix_b[1] + offset, OVERLAP_FRAMES);
    if (perf_capture)
        last_worker_ticks += plat_ticks24() - start;
}

static void emit_overlap_chunk(int32_t *out, unsigned offset)
{
    prism_overlap_output_chunk(&synth, &active_params, &active_fx, out + 2u * offset,
        mix_a[0] + offset, mix_a[1] + offset, mix_b[0] + offset, mix_b[1] + offset, OVERLAP_FRAMES);
}

static void overlap_render(int32_t *out, unsigned frames, unsigned master, unsigned mask, unsigned active)
{
    uint32_t start = perf_capture ? plat_ticks24() : 0;
    unsigned worker = split_lanes(mask, mask, active);
    unsigned copies = (unsigned)__builtin_popcount(worker);
    unsigned extra = active_fx.reverb_model == PRISM_REVERB_PLATE ? 2u : 1u;
    while (extra-- && copies < WORKER_CAPACITY && copies + 1u < active) {
        unsigned primary = mask & ~worker;
        worker |= 1u << (31u - (unsigned)__builtin_clz(primary));
        copies++;
    }
    overlap_worker_mask = worker;
    last_worker_ticks = 0;
    prism_overlap_voice_begin(synth.voice, &active_params, mask);
    prism_overlap_output_begin(&synth, &active_params, &active_fx, frames, master, values[PARAM_LEVEL], values[PARAM_PAN]);
    if (perf_capture) {
        perf_primary_voices = active - copies;
        perf_worker_voices = copies;
        perf_overlap_blocks++;
        lane_stats[0].kernel_blocks += active - copies;
        lane_stats[1].kernel_blocks += copies;
        profile_record(PERF_PREPARE, plat_ticks24() - start);
    }
    for (unsigned offset = 0; offset < frames; offset += OVERLAP_FRAMES) {
        uint32_t checkpoint = perf_capture ? plat_ticks24() : 0;
        prism_overlap_voice_checkpoint(synth.voice, worker_state.overlap, worker, 0);
        int launched = plat_cpu2_run(overlap_worker, offset);
        uint32_t mark = perf_capture ? plat_ticks24() : 0;
        prism_overlap_voice_chunk(synth.voice, &active_params, mask & ~worker,
                                  mix_a[0] + offset, mix_a[1] + offset, OVERLAP_FRAMES);
        if (perf_capture) {
            profile_record(PERF_PREPARE, mark - checkpoint);
            uint32_t now = plat_ticks24();
            profile_record(PERF_PRIMARY, now - mark);
            mark = now;
        }
        /* The preceding slice has joined. Its buses can be consumed while the
           worker owns the following slice, even if that next job must replay. */
        if (offset)
            emit_overlap_chunk(out, offset - OVERLAP_FRAMES);
        if (perf_capture) {
            uint32_t now = plat_ticks24();
            profile_record(PERF_OUTPUT, now - mark);
            mark = now;
        }
        int joined = launched && plat_cpu2_wait() == 0;
#ifdef PLAT_HOST
        if (joined && overlap_fail_chunk == 1u + offset / OVERLAP_FRAMES) {
            overlap_fail_chunk = 0;
            overlap_replays++;
            joined = 0;
        }
#endif
        if (!joined) {
            if (launched)
                prism_overlap_voice_checkpoint(synth.voice, worker_state.overlap, worker, 1);
            overlap_worker(offset);
        }
        if (perf_capture)
            profile_record(PERF_WAIT, plat_ticks24() - mark);
    }
    uint32_t mark = perf_capture ? plat_ticks24() : 0;
    emit_overlap_chunk(out, frames - OVERLAP_FRAMES);
    prism_overlap_voice_end(synth.voice, mask);
    if (perf_capture) {
        profile_record(PERF_OUTPUT, plat_ticks24() - mark);
        profile_record(PERF_WORKER, last_worker_ticks);
    }
}
