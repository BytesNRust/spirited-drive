/* See light_brush.h. */
#include "light_brush.h"

#include "light_band.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int light_stroke_begin(LightStroke *s, const LightBrush *b, const LightTrack *f, int time, const unsigned char *made, unsigned nodes)
{
    const size_t cells = (size_t)nodes * LT_POINTS;
    memset(s, 0, sizeof *s);
    s->brush = *b, s->nodes = nodes, s->last_node = -1;
    unsigned char *marks = malloc(cells);
    s->base = malloc(cells);
    s->before = malloc(cells * sizeof *s->before);
    s->weight = calloc(cells, sizeof *s->weight);
    if (nodes == 0 || marks == NULL || s->base == NULL || s->before == NULL || s->weight == NULL) {
        free(marks);
        light_stroke_end(s);
        return 0;
    }
    light_band_base(f, time, made, nodes, s->base, marks);
    light_track_paint_offsets(f, time, nodes, s->before);
    free(marks);
    return 1;
}

/* the brush held over one node and row: every cell it covers takes the most it was given */
static void dab(LightStroke *s, long node, int row, unsigned *lo, unsigned *hi, int *changed)
{
    const LightBrush *b = &s->brush;
    for (long n = node - b->nodes; n <= node + b->nodes; n++) {
        if (n < 0 || n >= (long)s->nodes) continue;
        for (int r = row - b->points; r <= row + b->points; r++) {
            if (r < 0 || r >= LT_POINTS) continue;
            const float w = b->soft ? (1.0f - (float)labs(n - node) / (float)(b->nodes + 1)) * (1.0f - (float)abs(r - row) / (float)(b->points + 1)) : 1.0f;
            float *at = &s->weight[(size_t)n * LT_POINTS + (size_t)light_band_row_point[r]];
            if (w <= *at) continue;
            *at = w;
            if (!*changed || (unsigned)n < *lo) *lo = (unsigned)n;
            if (!*changed || (unsigned)n > *hi) *hi = (unsigned)n;
            *changed = 1;
        }
    }
}

int light_stroke_to(LightStroke *s, unsigned node, int row, unsigned *lo, unsigned *hi)
{
    if (s->weight == NULL) return 0;
    const long from = s->last_node < 0 ? (long)node : s->last_node;
    const int from_row = s->last_node < 0 ? row : s->last_row;
    const long dn = (long)node - from;
    const int dr = row - from_row;
    const long steps = labs(dn) > abs(dr) ? labs(dn) : abs(dr);
    int changed = 0;
    for (long i = 0; i <= steps; i++) {
        const double t = steps == 0 ? 0.0 : (double)i / (double)steps;
        dab(s, from + lround(t * (double)dn), from_row + (int)lround(t * dr), lo, hi, &changed);
    }
    s->last_node = (long)node, s->last_row = row;
    return changed;
}

static int clamped(long v, long lo, long hi) { return (int)(v < lo ? lo : v > hi ? hi : v); }

void light_stroke_offsets(const LightStroke *s, unsigned node, int out[LT_POINTS])
{
    for (int p = 0; p < LT_POINTS; p++) {
        const size_t at = (size_t)node * LT_POINTS + (size_t)p;
        const int old = s->before[at], base = s->base[at];
        const double w = (double)s->weight[at];
        int v = old;
        if (w > 0.0) {
            if (s->brush.tool == LIGHT_BRUSH_ERASE) {
                v = old - (int)lround(old * w);
            } else if (s->brush.tool == LIGHT_BRUSH_FLATTEN) {
                const int shown = clamped((long)base + old, 0, 255);
                const int want = shown + (int)lround((s->brush.value - shown) * w);
                v = want - base;
            } else {
                const int give = (int)lround(s->brush.strength * w) * (s->brush.tool == LIGHT_BRUSH_DARKEN ? -1 : 1);
                /* no further than black or full light; an offset already past it (the made light changed since) is left */
                v = clamped((long)old + give, old < -base ? old : -base, old > 255 - base ? old : 255 - base);
            }
        }
        out[p] = clamped(v, -255, 255);
    }
}

void light_stroke_end(LightStroke *s)
{
    free(s->base), free(s->before), free(s->weight);
    s->base = NULL, s->before = NULL, s->weight = NULL;
    s->last_node = -1;
}
