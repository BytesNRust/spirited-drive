/* See light_brush.h. */
#include "light_brush.h"

#include "light_band.h"

#include <math.h>
#include <stdio.h>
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

/* the light shown at a cell as the stroke began: made and paint, 0..255 */
static int shown_at(const LightStroke *s, long node, int point)
{
    const size_t at = (size_t)node * LT_POINTS + (size_t)point;
    return clamped((long)s->base[at] + s->before[at], 0, 255);
}

/* the mean light along the road about a node, over the brush's reach (at least one node each way), as the stroke began; the ends of the track take what is there */
static double stretch_mean(const LightStroke *s, unsigned node, int point)
{
    const long reach = s->brush.nodes < 1 ? 1 : s->brush.nodes;
    long sum = 0, count = 0;
    for (long n = (long)node - reach; n <= (long)node + reach; n++) {
        if (n < 0 || n >= (long)s->nodes) continue;
        sum += shown_at(s, n, point), count++;
    }
    return count > 0 ? (double)sum / (double)count : 0.0;
}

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
            } else if (s->brush.tool == LIGHT_BRUSH_SMOOTH) {
                const int shown = shown_at(s, (long)node, p);
                v = shown + (int)lround((stretch_mean(s, node, p) - shown) * w) - base;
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

void light_brush_footprint(const LightBrush *b, unsigned node, int row, unsigned nodes, unsigned *n0, unsigned *n1, int *r0, int *r1)
{
    const unsigned reach = (unsigned)b->nodes;
    *n0 = node > reach ? node - reach : 0;
    *n1 = nodes == 0 ? 0 : node + reach < nodes ? node + reach : nodes - 1;
    *r0 = row - b->points > 0 ? row - b->points : 0;
    *r1 = row + b->points < LT_POINTS - 1 ? row + b->points : LT_POINTS - 1;
}

static void undo_free(LightUndoStroke *k)
{
    free(k->was);
    free(k->before);
    free(k->after);
    memset(k, 0, sizeof *k);
}

static void drop_redo(LightUndo *u)
{
    for (int i = 0; i < u->redo; i++) undo_free(&u->stroke[u->count + i]);
    u->redo = 0;
}

void light_undo_clear(LightUndo *u)
{
    drop_redo(u);
    for (int i = 0; i < u->count; i++) undo_free(&u->stroke[i]);
    u->count = 0;
}

static void keep_entry(LightUndo *u, LightUndoStroke k)
{
    drop_redo(u);
    if (u->count == LIGHT_UNDO_MAX) {
        undo_free(&u->stroke[0]);
        memmove(u->stroke, u->stroke + 1, (LIGHT_UNDO_MAX - 1) * sizeof u->stroke[0]);
        u->count--;
    }
    u->stroke[u->count++] = k;
}

void light_undo_push(LightUndo *u, const LightStroke *s, int time, char *before, size_t before_size, const LightTrack *file)
{
    LightUndoStroke k = { time, 0, NULL, before, NULL, before_size, 0 };
    k.was = malloc((size_t)s->nodes * sizeof *k.was);
    for (unsigned n = 0; k.was != NULL && n < s->nodes; n++) {
        int now[LT_POINTS];
        light_stroke_offsets(s, n, now);
        const int *const was = s->before + (size_t)n * LT_POINTS;
        if (memcmp(now, was, sizeof now) == 0) continue;
        k.was[k.n].node = n;
        memcpy(k.was[k.n].value, was, sizeof now);
        k.n++;
    }
    size_t size = 0;
    if (k.n > 0) k.after = light_track_format(file, &size);
    if (k.n == 0 || before == NULL) {
        undo_free(&k);
        return;
    }
    keep_entry(u, k);
}

void light_undo_keep(LightUndo *u, char *before, size_t before_size, const LightTrack *file, unsigned gesture)
{
    LightUndoStroke *const top = u->count > 0 ? &u->stroke[u->count - 1] : NULL;
    size_t size = 0;
    if (top != NULL && (gesture == LIGHT_UNDO_JOIN || (gesture != 0 && top->was == NULL && top->gesture == gesture))) {
        drop_redo(u);
        free(before);
        free(top->after);
        top->after = light_track_format(file, &size);
        return;
    }
    LightUndoStroke k = { 0, 0, NULL, before, light_track_format(file, &size), before_size, gesture == LIGHT_UNDO_JOIN ? 0 : gesture };
    keep_entry(u, k);
}

void light_undo_seal(LightUndo *u)
{
    if (u->count > 0) u->stroke[u->count - 1].gesture = 0;
}

/* the file from a kept text, or 0 when it does not parse */
static int file_from(LightTrack *file, const char *text, size_t size)
{
    LightTrack made;
    char reason[LT_WHY];
    if (text == NULL || !light_track_parse(text, size, file->nodes, &made, reason, sizeof reason)) return 0;
    light_track_free(file);
    *file = made;
    return 1;
}

int light_undo_pop(LightUndo *u, LightTrack *file, char *why, size_t cap)
{
    if (u->count == 0) {
        if (why != NULL && cap > 0) snprintf(why, cap, "nothing to undo");
        return 0;
    }
    LightUndoStroke *const k = &u->stroke[u->count - 1];
    size_t size = 0;
    char *now = light_track_format(file, &size);
    int done = 0;
    if (k->was == NULL || (now != NULL && k->after != NULL && strcmp(now, k->after) == 0))   /* nothing changed since: the text as it was, its comments and the order of its lines too */
        done = file_from(file, k->before, k->before_size);
    free(now);
    if (!done && k->was == NULL) return 0;
    if (!done) {   /* only the stroke's nodes go back, so there is no text to make again */
        if (!light_track_set_paint(file, k->time, k->was, k->n, why, cap)) return 0;
        drop_redo(u);
        undo_free(k);
        u->count--;
    } else {
        u->count--;
        u->redo++;
    }
    light_undo_seal(u);
    return 1;
}

int light_undo_redo(LightUndo *u, LightTrack *file, char *why, size_t cap)
{
    const LightUndoStroke *const k = u->redo > 0 ? &u->stroke[u->count] : NULL;
    if (k == NULL || k->after == NULL || !file_from(file, k->after, strlen(k->after))) {
        if (why != NULL && cap > 0) snprintf(why, cap, "nothing to redo");
        return 0;
    }
    u->count++;
    u->redo--;
    light_undo_seal(u);
    return 1;
}
