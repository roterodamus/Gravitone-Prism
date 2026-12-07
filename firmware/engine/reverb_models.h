/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Model-local segments of the shared arena. The second column is the segment length. */
struct reverb_segment { unsigned offset, size; };

static const struct reverb_segment plate_segments[] = {
    {0, 71}, {71, 103}, {174, 149}, {323, 223},
    {546, 211}, {757, 743}, {1500, 179},
    {1679, 263}, {1942, 689}, {2631, 185},
};
static const struct reverb_segment hall_segments[] = {
    {0, 271}, {271, 313}, {584, 367}, {951, 421}, {1372, 479},
    {1851, 541}, {2392, 613}, {3005, 691}, {3696, 57}, {3753, 83},
};
static const struct reverb_segment room_segments[] = {
    {0, 173}, {173, 211}, {384, 263}, {647, 293}, {940, 43}, {983, 59},
};
_Static_assert(2816 + 2048 <= PRISM_REVERB_ARENA && 3836 + 1024 <= PRISM_REVERB_ARENA,
               "Reverb segments and pre-delay fit their arena");

static void reverb_prepare(struct prism_reverb_network *s, const struct prism_fx_config *p)
{
    unsigned model = p->reverb_model;
    if (model != PRISM_REVERB_ROOM && s->prepared_model == model &&
        p->room == s->prepared_room && p->decay == s->prepared_decay && p->damp == s->prepared_damp)
        return;
    s->prepared_model = model;
    s->prepared_room = p->room;
    s->prepared_decay = p->decay;
    s->prepared_damp = p->damp;
    const struct reverb_segment *segments = model == PRISM_REVERB_PLATE ? plate_segments :
        model == PRISM_REVERB_HALL ? hall_segments : room_segments;
    unsigned count = model == PRISM_REVERB_ROOM ? 6u : PRISM_REVERB_LINES;
    float size = 0.39f + 0.56f * p->room;
    float rt60 = 0.20f + (model == PRISM_REVERB_ROOM ? 2.4f : 7.4f) * p->decay * p->decay;
    float hf_time = rt60 * (0.18f + 0.82f * p->damp);
    float cycle = model == PRISM_REVERB_PLATE ?
        (float)(211 + 743 + 179 + 263 + 689 + 185) * size / 22050.0f : 0.0f;
    for (unsigned i = 0; i < count; i++) {
        struct prism_reverb_line *line = &s->line[i];
        line->delay = size * (float)(segments[i].size - 7u);
        if (model == PRISM_REVERB_PLATE && (i == 6u || i == 9u))
            line->lo_gain = fm_exp2f(-9.965784f * cycle * 0.5f / rt60);
        else if (model == PRISM_REVERB_HALL && i < 8u) {
            float seconds = line->delay / 11025.0f;
            line->lo_gain = fm_exp2f(-9.965784f * seconds / rt60);
            line->hi_gain = fm_exp2f(-9.965784f * seconds / hf_time);
        } else if (model == PRISM_REVERB_ROOM && i < 4u) {
            line->lo_gain = fm_exp2f(-9.965784f * line->delay / (11025.0f * rt60));
        }
    }
}

static inline __attribute__((always_inline)) float reverb_tap_at(
    const int16_t *arena, struct reverb_segment segment, const struct prism_reverb_line *line, struct fx_position at)
{
    return fx_read(arena + segment.offset, segment.size, line->head, line->fill, at, 0);
}

static inline float reverb_tap(const int16_t *arena, struct reverb_segment segment,
                               const struct prism_reverb_line *line, float at)
{
    return reverb_tap_at(arena, segment, line, fx_position(at));
}

static inline void reverb_write(int16_t *arena, struct reverb_segment segment,
                                struct prism_reverb_line *line, float sample)
{
    arena[segment.offset + line->head] = fx_store(sample, 0);
    line->head = fx_next(line->head, segment.size);
    if (line->fill < segment.size)
        line->fill++;
}

static inline __attribute__((always_inline)) float reverb_allpass_at(
    int16_t *arena, struct reverb_segment segment, struct prism_reverb_line *line, float input,
    float g, struct fx_position at)
{
    float delayed = reverb_tap_at(arena, segment, line, at);
    float out = delayed - g * input;
    reverb_write(arena, segment, line, input + g * out);
    return out;
}

static inline float reverb_allpass(int16_t *arena, struct reverb_segment segment,
                                   struct prism_reverb_line *line, float input, float g, float offset)
{
    return reverb_allpass_at(arena, segment, line, input, g, fx_position(line->delay + offset));
}

struct reverb_block_taps {
    struct fx_position line[PRISM_REVERB_LINES], early[2], pre;
    float diffusion, damp, wander, input_pole;
    int use_pre;
};

static void reverb_block_taps(struct reverb_block_taps *taps, const struct prism_reverb_network *s,
                              const struct prism_fx_config *p, unsigned plate)
{
    unsigned scale = plate ? 2u : 1u;
    float samples = p->pre * (float)scale;
    taps->use_pre = samples >= 1.0f;
    taps->pre = fx_position(samples);
    taps->input_pole = p->lowcut > 0.0f ? (0.009f + 0.28f * p->lowcut * p->lowcut) / (float)scale : 0.0f;
    taps->diffusion = plate ? 0.18f + 0.53f * p->diffusion : 0.62f * p->diffusion;
    taps->damp = 0.04f + 0.90f * p->damp;
    taps->wander = (plate ? 4.0f : 3.2f) * p->modulation;
    for (unsigned i = 0; i < PRISM_REVERB_LINES; i++)
        taps->line[i] = fx_position(s->line[i].delay);
    if (plate)
        for (unsigned i = 0; i < 2; i++)
            taps->early[i] = fx_position(s->line[5u + i * 3u].delay * 0.43f);
}

static inline float reverb_wander(unsigned phase, unsigned line, float depth)
{
    unsigned position = (phase * (1u + (line & 3u)) + 0x9e3779b9u * line) >> 16;
    unsigned tri = position < 32768u ? position : 65535u - position;
    return depth * ((float)tri * (1.0f / 16384.0f) - 1.0f);
}

static inline __attribute__((always_inline)) float reverb_feed(struct prism_reverb_network *s, int16_t *arena, float input,
                          const struct prism_fx_config *p, unsigned scale, const struct reverb_block_taps *taps)
{
    unsigned length = PRISM_PRE_RING * scale;
    int16_t *pre = arena + PRISM_REVERB_ARENA - length;
    float samples = p->pre * (float)scale;
    int use_pre = taps ? taps->use_pre : samples >= 1.0f;
    float feed = use_pre ? fx_read(pre, length, s->pre_head, s->pre_fill,
                                   taps ? taps->pre : fx_position(samples), 0) : input;
    pre[s->pre_head] = fx_store(input, 0);
    s->pre_head = fx_next(s->pre_head, length);
    if (s->pre_fill < length)
        s->pre_fill++;
    float pole = taps ? taps->input_pole : p->lowcut > 0.0f
        ? (0.009f + 0.28f * p->lowcut * p->lowcut) / (float)scale : 0.0f;
    if (pole > 0.0f) {
        s->input_low = fm_flush(fx_lerp(s->input_low, feed, pole));
        feed -= s->input_low;
    } else {
        s->input_low = 0.0f;
    }
    return feed;
}

static inline __attribute__((always_inline)) struct prism_stereo reverb_plate(struct prism_reverb_network *s, int16_t *arena,
                                        const struct prism_fx_config *p, float feed, const struct reverb_block_taps *taps)
{
    float diffusion = taps ? taps->diffusion : 0.18f + 0.53f * p->diffusion;
    for (unsigned i = 0; i < 4u; i++)
        feed = reverb_allpass_at(arena, plate_segments[i], &s->line[i], feed, i < 2u ? diffusion : -diffusion,
                                taps ? taps->line[i] : fx_position(s->line[i].delay));
    float feedback[2] = {s->tank[1], s->tank[0]}, tap[2], early[2];
    for (unsigned channel = 0; channel < 2; channel++) {
        unsigned i = 4u + 3u * channel;
        struct prism_reverb_line *line = &s->line[i];
        float depth = taps ? taps->wander : 4.0f * p->modulation;
        struct fx_position moving = taps && !depth ? taps->line[i]
            : fx_position(line->delay + reverb_wander(s->phase, channel, depth));
        float input = reverb_allpass_at(arena, plate_segments[i], line, 0.46f * feed + feedback[channel], -diffusion, moving);
        float delayed = reverb_tap_at(arena, plate_segments[i + 1u], line + 1,
                                      taps ? taps->line[i + 1u] : fx_position(line[1].delay));
        early[channel] = reverb_tap_at(arena, plate_segments[i + 1u], line + 1,
                                       taps ? taps->early[channel] : fx_position(line[1].delay * 0.43f));
        reverb_write(arena, plate_segments[i + 1u], line + 1, input);
        line[1].low = fm_flush(fx_lerp(line[1].low, delayed, taps ? taps->damp : 0.04f + 0.90f * p->damp));
        tap[channel] = reverb_allpass_at(arena, plate_segments[i + 2u], line + 2, line[1].low, diffusion,
                                        taps ? taps->line[i + 2u] : fx_position(line[2].delay));
        s->tank[channel] = tap[channel] * line[2].lo_gain;
    }
    s->phase += 53403u;
    return (struct prism_stereo){0.68f * tap[0] + 0.28f * (early[0] - early[1]),
                                 0.68f * tap[1] + 0.28f * (early[1] + early[0])};
}

static inline __attribute__((always_inline)) struct prism_stereo reverb_hall(struct prism_reverb_network *s, int16_t *arena,
                                       const struct prism_fx_config *p, float feed, const struct reverb_block_taps *taps)
{
    float diffusion = taps ? taps->diffusion : 0.62f * p->diffusion;
    feed = reverb_allpass_at(arena, hall_segments[8], &s->line[8], feed, diffusion,
                            taps ? taps->line[8] : fx_position(s->line[8].delay));
    feed = reverb_allpass_at(arena, hall_segments[9], &s->line[9], feed, -diffusion,
                            taps ? taps->line[9] : fx_position(s->line[9].delay));
    float depth = taps ? taps->wander : 3.2f * p->modulation;
    float filtered[8], sum = 0.0f, left = 0.0f, right = 0.0f;
    for (unsigned i = 0; i < 8; i++) {
        struct prism_reverb_line *line = &s->line[i];
        struct fx_position at = taps && !depth ? taps->line[i]
            : fx_position(line->delay + reverb_wander(s->phase, i, depth));
        float y = reverb_tap_at(arena, hall_segments[i], line, at);
        /* Split at about 650 Hz, then apply independent loop decay gains. */
        line->low = fm_flush(fx_lerp(line->low, y, 0.31f));
        filtered[i] = line->lo_gain * line->low + line->hi_gain * (y - line->low);
        sum += filtered[i];
        left += i & 1u ? y : -y;
        right += i & 4u ? y : -y;
    }
    /* Householder reflection of the damped line returns. */
    float reflect = 0.25f * sum;
    for (unsigned i = 0; i < 8; i++)
        reverb_write(arena, hall_segments[i], &s->line[i],
                     (i & 2u ? -0.22f : 0.22f) * feed + filtered[i] - reflect);
    s->phase += 38261u;
    return (struct prism_stereo){0.42f * left, 0.42f * right};
}

static struct prism_stereo reverb_room(struct prism_reverb_network *s, int16_t *arena,
                                       const struct prism_fx_config *p, float feed)
{
    float mix[2] = {0.0f, 0.0f};
    for (unsigned i = 0; i < 4; i++) {
        struct prism_reverb_line *line = &s->line[i];
        float y = reverb_tap(arena, room_segments[i], line, line->delay);
        line->low = fm_flush(fx_lerp(line->low, y, 0.06f + 0.89f * p->damp));
        reverb_write(arena, room_segments[i], line, 0.42f * feed + line->low * line->lo_gain);
        mix[i & 1u] += y;
    }
    float g = 0.68f * p->diffusion;
    for (unsigned i = 0; i < 2; i++)
        mix[i] = reverb_allpass(arena, room_segments[4u + i], &s->line[4u + i], mix[i],
                               g, reverb_wander(s->phase, i, 1.6f * p->modulation));
    s->phase += 123141u;
    return (struct prism_stereo){0.64f * mix[0], 0.64f * mix[1]};
}

static inline struct prism_stereo reverb_alternate(struct prism_fx *s, const struct prism_fx_config *p,
                                                    struct prism_stereo input)
{
    unsigned model = p->reverb_model;
    unsigned scale = model == PRISM_REVERB_PLATE ? 2u : 1u;
    if (fx_decimate(&s->reverb.rate, input, 4u / scale)) {
        struct prism_reverb_network *network = &s->reverb.network;
        int16_t *arena = s->memory->reverb_arena;
        float feed = reverb_feed(network, arena, 0.5f * (s->reverb.rate.anti.l + s->reverb.rate.anti.r), p, scale, 0);
        s->reverb.rate.wet = model == PRISM_REVERB_PLATE ? reverb_plate(network, arena, p, feed, 0) :
            model == PRISM_REVERB_HALL ? reverb_hall(network, arena, p, feed, 0) : reverb_room(network, arena, p, feed);
    }
    return fx_wet(&s->reverb.rate, input, p->reverb_mix, 0.25f * (float)scale);
}
