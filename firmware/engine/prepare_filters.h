/* SPDX-License-Identifier: GPL-3.0-only */
static struct prism_filter_control filter_controls(const struct prism_controls *c, unsigned k)
{
    struct prism_filter_control f = c->filter[k];
    if (k == 0) {
        f.cutoff = c->cutoff;
        f.resonance = c->resonance;
        f.drive = c->drive;
        f.mode = c->filter_mode;
    } else if (k == 1) {
        f.cutoff = (int)bounded((float)(f.cutoff + c->filter_link), 0.0f, 100.0f);
    }
    if (k < 2 && (c->route == PRISM_SERIAL4 || c->route == PRISM_SERIAL6)) {
        if (f.model <= PRISM_DIODE)
            f.mode = c->route == PRISM_SERIAL6 && k == 0 ? 0 : 3;
        else if (f.model == PRISM_BIQUAD || f.model == PRISM_SALLEN_KEY)
            f.mode = 0;
    }
    if (k < 2 && c->route == PRISM_LP_HP)
        f.mode = k == 0 ? 0 : 2;
    if (!c->drift)
        f.drift = 0;
    return f;
}

static int same_filter(const struct prism_controls *c, const struct prism_controls *base, unsigned k)
{
    if (k < 2 && (c->route != base->route || c->half_rate != base->half_rate))
        return 0;
    if (k == 0 && (c->cutoff != base->cutoff || c->resonance != base->resonance ||
                   c->drive != base->drive || c->filter_mode != base->filter_mode))
        return 0;
    if ((k == 1 && c->filter_link != base->filter_link) || (k == 2 && !base->f3_on))
        return 0;
    return (!c->filter[k].drift || (c->drift == 0) == (base->drift == 0)) &&
           !__builtin_memcmp(&c->filter[k], &base->filter[k], sizeof c->filter[k]);
}

static void prepare_filters(const struct prism_controls *c, struct prism_render_params *p,
                            const struct prism_controls *base, const struct prism_render_params *prepared)
{
    static const unsigned cost[] = {0, 1, 1, 1, 2, 9, 5};
    p->route = c->route;
    p->mix = (float)c->filter_mix * 0.01f;
    p->filter_env = 0;
    p->global_cost = 0;
    p->global_source = 0;
    for (unsigned k = 0; k < 3; k++) {
        if (k == 1 && c->route == PRISM_SINGLE)
            continue;
        if (k == 2 && !c->f3_on) {
            p->filter[k].model = -1;
            continue;
        }
        struct prism_filter_control f = filter_controls(c, k);
        if (base && same_filter(c, base, k))
            p->filter[k] = prepared->filter[k];
        else
            filter_prepare(&p->filter[k], &f, k < 2 && c->half_rate);
        unsigned weight = (c->route != PRISM_SINGLE && k == 1 ? 8u : 0u) + cost[f.model];
        if (f.fm_amt || f.key || f.env_amt || (f.drift && c->drift))
            weight += 3;
        if (k < 2) {
            p->filter_env_source[k] = f.env_source;
            p->filter_env |= f.env_amt && !f.env_source;
            p->complexity += (int)weight;
        } else {
            p->global_source = f.fm_amt ? f.fm_src : PRISM_OFF;
            p->global_cost += 5 + (int)weight;
        }
    }
    if (base && c->half_rate == base->half_rate &&
        !__builtin_memcmp(c->filter_adsr, base->filter_adsr, sizeof c->filter_adsr) &&
        !__builtin_memcmp(&c->envelope[1], &base->envelope[1], sizeof c->envelope[1])) {
        p->filter_adsr = prepared->filter_adsr;
    } else {
        p->filter_adsr = prism_contour_rates(c->filter_adsr, &c->envelope[1]);
        if (c->half_rate) {
            p->filter_adsr.attack *= 2.0f;
            p->filter_adsr.decay *= 2.0f;
            p->filter_adsr.release *= 2.0f;
            p->filter_adsr.delay *= 0.5f;
            p->filter_adsr.hold *= 0.5f;
        }
    }
    if (p->filter_env)
        p->complexity += p->filter_adsr.extended ? 4 : 1;
    p->env5_adsr = base && !__builtin_memcmp(c->env5_adsr, base->env5_adsr, sizeof c->env5_adsr) &&
        !__builtin_memcmp(&c->envelope[2], &base->envelope[2], sizeof c->envelope[2])
        ? prepared->env5_adsr : prism_contour_rates(c->env5_adsr, &c->envelope[2]);
    if (c->f3_on) {
        p->env5_key = c->env5_key;
    }
}
