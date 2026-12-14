/* SPDX-License-Identifier: GPL-3.0-only */

static void panel_graph_line(int x, int y, int end_x, int end_y, int grid, int thickness, uint16_t color)
{
    /* Rasterize on the coarse grid so diagonal strokes have square steps. */
    x /= grid; y /= grid; end_x /= grid; end_y /= grid;
    int inset = (thickness - grid) / 2;
    int dx = end_x >= x ? end_x - x : x - end_x;
    int dy = end_y >= y ? y - end_y : end_y - y;
    int sx = x < end_x ? 1 : -1, sy = y < end_y ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        panel_rect(x * grid - inset, y * grid - inset, thickness, thickness, color);
        if (x == end_x && y == end_y)
            break;
        int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x += sx;
        }
        if (twice <= dx) {
            error += dx;
            y += sy;
        }
    }
}

static void draw_wave_icon(int column, unsigned model)
{
    /* Canonical silhouettes. Complex models show their characteristic shape. */
    static const int8_t traces[][17] = {
        {0,3,7,9,10,9,7,3,0,-3,-7,-9,-10,-9,-7,-3,0}, /* Sine */
        {-9,-7,-5,-2,0,2,5,7,9,7,5,2,0,-2,-5,-7,-9},
        {-9,-8,-7,-6,-5,-4,-3,-2,-1,0,1,2,3,4,6,9,-9},
        {8,8,8,8,8,-8,-8,-8,-8,-8,-8,-8,-8,-8,-8,-8,8},
        {-9,-7,-5,-3,0,3,5,7,9,8,7,6,5,4,3,2,-9},
        {0,3,8,-9,9,-7,4,-3,0,0,2,-3,3,-2,1,0,0},
        {0,9,-8,7,-6,5,-4,3,-3,2,-2,1,-1,1,-1,0,0},
        {0,8,-3,9,-6,-2,7,8,0,-8,-7,2,6,-9,3,-8,0},
        {0,3,7,9,10,9,7,3,0,0,0,0,0,0,0,0,0},
        {0,8,10,7,0,-3,0,2,0,-4,-6,-3,2,6,6,4,0},
        {-9,-9,-6,-6,-3,-3,0,0,3,3,6,6,9,9,9,9,-9},
        {-9,-3,3,9,8,6,5,3,2,1,-1,-2,-4,-5,-7,-8,-9},
        {0,8,10,8,5,2,0,-2,-4,-6,-8,-9,-10,-9,-7,-4,0},
        {0,8,10,7,5,2,0,-2,-4,-5,-6,-7,-8,-9,-10,-9,0},
        {-5,10,10,-5,-5,-5,2,2,-5,-5,-5,6,6,-5,-5,-5,-5},
        {0,1,4,-7,9,-7,3,0,-1,2,-5,7,-5,2,0,-1,0},
        {8,8,8,8,8,8,8,8,-8,-8,-8,-8,-8,-8,-8,-8,8}, /* LFO square */
        {9,8,7,6,5,4,3,2,1,0,-1,-2,-3,-4,-6,-9,9},
        {-5,-5,-5,-5,7,7,7,7,1,1,1,1,-8,-8,-8,-8,-5},
        {-5,-2,1,4,7,6,4,2,1,-1,-3,-5,-8,-6,-3,0,3},
        {-6,-5,-3,1,5,7,7,6,4,0,-4,-6,-7,-5,-3,-2,-2},
    };
    const int8_t *trace = traces[model - 1u];
    for (int i = 0; i < 16; ++i) {
        int x = column + 11 + i * 2;
        panel_graph_line(x, 118 - trace[i], x + 2, 118 - trace[i + 1], 2, 2, PANEL_INK);
    }
}

static void draw_envelope(const struct panel_envelope *env)
{
    enum { LEFT = 14, RIGHT = 225, TOP = 76, BOTTOM = 160 };
    const uint16_t trace_color = RGB(36, 36, 36);
    float total = 0.0f;
    unsigned present = 0;
    for (unsigned i = 0; i < 6; ++i) {
        total += env->time[i];
        present += env->time[i] > 0.0f;
    }
    if (total <= 0.0f)
        return;

    float levels[] = {0.0f, 0.0f, 1.0f, 1.0f, env->sustain, env->sustain, 0.0f};
    if (env->type == 2u) {
        levels[1] = env->sustain;
        levels[3] = env->sustain;
    }
    float slopes[] = {0.0f, env->slope[0], 0.0f, env->slope[1], 0.0f, env->slope[2]};
    float position = LEFT;
    for (unsigned i = 0; i < 6; ++i) {
        if (env->time[i] <= 0.0f)
            continue;
        float width = 5.0f + (RIGHT - LEFT - 5.0f * present) * env->time[i] / total;
        int last_x = (int)(position + 0.5f);
        int last_y = BOTTOM - (int)((BOTTOM - TOP) * levels[i] + 0.5f);
        for (unsigned j = 1; j <= 12; ++j) {
            float t = (float)j * (1.0f / 12.0f);
            float slope = slopes[i];
            float curve = slope >= 0.0f ? t * t : t * (2.0f - t);
            float mix = t + (slope < 0.0f ? -slope : slope) * (curve - t);
            float level = levels[i] + mix * (levels[i + 1] - levels[i]);
            int x = (int)(position + width * t + 0.5f);
            int y = BOTTOM - (int)((BOTTOM - TOP) * level + 0.5f);
            panel_graph_line(last_x, last_y, x, y, 1, 4, trace_color);
            last_x = x;
            last_y = y;
        }
        position += width;
    }
    if (env->loop)
        panel_text(&tiny16, "AD LOOP", LEFT, BOTTOM + 13, 66, PANEL_LEFT, 0, PANEL_INK);
}
