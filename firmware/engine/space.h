/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* All models use one 11.025 kHz tank. Keep the hot loop free of time conversions. */
static void space_prepare(struct prism_reverb_network *n, const struct prism_fx_config *p)
{
    if (n->prepared_model == p->reverb_model && n->prepared_room == p->room &&
        n->prepared_decay == p->decay && n->prepared_damp == p->damp)
        return;
    n->prepared_model = p->reverb_model;
    n->prepared_room = p->room;
    n->prepared_decay = p->decay;
    n->prepared_damp = p->damp;
    static const unsigned lengths[][4] = {
        {113, 173, 239, 331}, {197, 271, 353, 443}, {79, 127, 163, 223},
        {89, 101, 193, 211}, {269, 331, 401, 443}
    };
    unsigned model = p->reverb_model - PRISM_REVERB_PLATE;
    int spring = p->reverb_model == PRISM_REVERB_SPRING;
    int space = p->reverb_model == PRISM_REVERB_SPACE;
    static const float tails[] = {8.0f, 8.0f, 2.2f, 4.2f, 15.0f};
    float seconds = 0.24f + tails[model] * p->decay * p->decay;
    n->space.diffuser_delay[0] = spring ? 7u : 43u;
    n->space.diffuser_delay[1] = spring ? 19u : 107u;
    n->space.phase_step = space ? 64897u : 129813u;
    n->space.depth = (space ? 6.0f : spring ? 0.8f : 3.0f);
    for (unsigned i = 0; i < 4; i++) {
        n->space.delay[i] = (unsigned)((float)lengths[model][i] * (0.44f + 0.56f * p->room)) | 1u;
        n->space.gain[i] = fm_exp2f(-9.965784f * (float)n->space.delay[i] / (11025.0f * seconds));
    }
    n->space.damping = (p->reverb_model == PRISM_REVERB_PLATE || spring ? 0.26f : space ? 0.08f : 0.14f) + 0.63f * p->damp;
}

static struct prism_stereo space_step(struct prism_fx *s, const struct prism_fx_config *p,
                                      struct prism_stereo x)
{
    struct prism_fx_resample *r = &s->reverb.rate;
    /* Fold before the two linear poles. The dry path stays stereo. */
    r->input.l = fm_flush(fx_lerp(r->input.l, 0.5f * (x.l + x.r), 0.40f));
    r->anti.l = fm_flush(fx_lerp(r->anti.l, r->input.l, 0.40f));
    r->phase = (r->phase + 1u) & 3u;
    if (!r->phase) {
        struct prism_reverb_network *n = &s->reverb.network;
        unsigned h = s->reverb.head, fill = s->reverb.fill;
        unsigned pre = (unsigned)(p->pre + 0.5f);
        float feed = !pre ? r->anti.l : fill < pre ? 0.0f :
            (float)s->memory->space_pre[(h - pre) & 1023u] * (1.0f / 8192.0f);
        s->memory->space_pre[h] = fx_store(r->anti.l, 0);
        n->input_low = fm_flush(fx_lerp(n->input_low, feed, 0.009f + 0.28f * p->lowcut * p->lowcut));
        if (p->lowcut > 0.0f)
            feed -= n->input_low;
        float g = 0.72f * p->diffusion;
        for (unsigned i = 0; i < ((p->options & PRISM_FX_LITE) ? 1u : 2u); i++) {
            unsigned d = n->space.diffuser_delay[i];
            int16_t *ring = s->memory->diffuser[i];
            float y = (fill < d ? 0.0f : (float)ring[(h-d)&127u] * (1.0f/8192.0f)) - g * feed;
            ring[h&127u] = fx_store(feed + g*y, 0);
            feed = y;
            g = -g;
        }
        if (p->reverb_model == PRISM_REVERB_SPRING) {
            /* Short dispersive all-passes spread a pluck into a spring chirp. */
            for (unsigned i = 0; i < 4; i++) {
                float y = n->space.dispersion[i] - 0.76f * feed;
                n->space.dispersion[i] = fm_flush(feed + 0.76f * y);
                feed = y;
            }
        }
        n->phase += n->space.phase_step;
        float motion = n->space.depth * p->modulation * (1.0f - fm_fabsf((float)(n->phase >> 16) / 16384.0f - 2.0f));
        unsigned head = s->reverb.pre_head;
        float f[4], sum = 0.0f;
        for (unsigned i = 0; i < 4; i++) {
            unsigned d = n->space.delay[i];
            const float *ring = s->memory->tank[i];
            struct fx_position tap = i ? (struct fx_position){d, 0.0f} : fx_position((float)d + motion);
            unsigned at = head + 448u - tap.delay;
            if (at >= 448u)
                at -= 448u;
            float y = fill < tap.delay ? 0.0f : ring[at];
            if (!i)
                y = fx_lerp(y, fill <= tap.delay ? 0.0f : ring[at ? at-1u : 447u], tap.fraction);
            f[i] = s->reverb.low[i] = fm_flush(fx_lerp(s->reverb.low[i], y, n->space.damping));
            sum += f[i];
        }
        /* Householder reflection followed by a signed permutation. */
        for (unsigned i = 0; i < 4; i++) {
            float v = (f[(i+1u)&3u] - 0.5f*sum) * n->space.gain[i];
            s->memory->tank[i][head] = bounded(0.32f*feed + (i ? v : -v), -4.0f, 4.0f);
        }
        s->reverb.pre_head = fx_next(head, 448u);
        s->reverb.head = (h+1u)&1023u;
        s->reverb.fill += fill < 1024u;
        r->previous = r->wet;
        r->wet = (struct prism_stereo){0.59f*(f[0]+f[1]-f[2]), 0.59f*(f[2]+f[3]+f[1])};
    }
    return fx_wet(r, x, p->reverb_mix, 0.25f);
}
