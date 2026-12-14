/* See light_band.h. */
#include "light_band.h"

#include <stdlib.h>
#include <string.h>

const int light_band_row_point[LT_POINTS] = { 10, 9, 8, 7, 6, 0, 1, 2, 3, 4, 5 };

void light_band_base(const LightTrack *f, int time, const unsigned char *made, unsigned nodes, unsigned char *out, unsigned char *marks)
{
    const size_t cells = (size_t)nodes * LT_POINTS;
    memcpy(out, made, cells);
    memset(marks, 0, cells);
    for (int i = 0; i < light_track_count(f, time, LT_ROWS); i++) {
        LightTrackRows r;
        if (!light_track_get_rows(f, time, i, &r)) continue;
        for (unsigned n = r.from; n <= r.to && n < nodes; n++) {
            memcpy(out + (size_t)n * LT_POINTS, r.value, LT_POINTS);
            for (int p = 0; p < LT_POINTS; p++) marks[(size_t)n * LT_POINTS + (size_t)p] |= LIGHT_BAND_ROWS;
        }
    }
    for (int i = 0; i < light_track_count(f, time, LT_BRIGHTNESS); i++) {
        LightTrackBrightness b;
        if (!light_track_get_brightness(f, time, i, &b)) continue;
        for (unsigned n = b.from; n <= b.to && n < nodes; n++)
            for (int p = 0; p < LT_POINTS; p++) {
                if (!((b.mask >> p) & 1u)) continue;
                const size_t at = (size_t)n * LT_POINTS + (size_t)p;
                const unsigned v = out[at] * b.percent / 100u;   /* as game/race/track_light_file.c track_light_apply */
                out[at] = (unsigned char)(v > 255 ? 255 : v);
                marks[at] |= LIGHT_BAND_BRIGHTNESS;
            }
    }
}

void light_band_cells(const LightTrack *f, int time, const unsigned char *made, unsigned nodes, unsigned char *out, unsigned char *marks)
{
    light_band_base(f, time, made, nodes, out, marks);
    const size_t cells = (size_t)nodes * LT_POINTS;
    int *paint = malloc(cells * sizeof *paint);
    if (paint == NULL) return;
    light_track_paint_offsets(f, time, nodes, paint);
    for (size_t at = 0; at < cells; at++) {
        if (paint[at] == 0) continue;
        const int v = out[at] + paint[at];
        out[at] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
        marks[at] |= LIGHT_BAND_PAINT;
    }
    free(paint);
}

void light_band_fit(LightBandView *v, unsigned nodes, double width)
{
    if (nodes == 0 || width <= 0) return;
    const double whole = width / nodes, most = whole > LIGHT_BAND_MAX_PX ? whole : LIGHT_BAND_MAX_PX;
    if (v->px < whole) v->px = whole;
    if (v->px > most) v->px = most;
    const double last = nodes - width / v->px;
    if (v->first > last) v->first = last;
    if (v->first < 0) v->first = 0;
}

void light_band_whole(LightBandView *v, unsigned nodes, double width)
{
    v->first = 0, v->px = 0;
    light_band_fit(v, nodes, width);
}

void light_band_zoom(LightBandView *v, double at, double factor, unsigned nodes, double width)
{
    if (nodes == 0 || width <= 0 || v->px <= 0) return;
    const double node = v->first + at / v->px;
    v->px *= factor;
    light_band_fit(v, nodes, width);
    v->first = node - at / v->px;
    light_band_fit(v, nodes, width);
}

void light_band_pan(LightBandView *v, double dx, unsigned nodes, double width)
{
    if (v->px <= 0) return;
    v->first -= dx / v->px;
    light_band_fit(v, nodes, width);
}

unsigned light_band_node_at(const LightBandView *v, double at, unsigned nodes)
{
    if (nodes == 0 || v->px <= 0) return 0;
    const double node = v->first + at / v->px;
    if (node <= 0) return 0;
    return node >= nodes - 1 ? nodes - 1 : (unsigned)node;
}

unsigned light_band_step(double px, double room)
{
    static const unsigned STEPS[] = { 1, 5, 10, 50, 100, 500, 1000 };
    int i = 0;
    while (i < 6 && STEPS[i] * px < room - 1e-9) i++;
    return STEPS[i];
}

void light_band_frame(double left, double right, double min, double lo, double hi, double *a, double *b)
{
    if (left < lo) left = lo;   // cut to the band first: what is left of it is what has to be seen
    if (right > hi) right = hi;
    if (right - left < min) {
        left = (left + right - min) * 0.5;
        right = left + min;
        if (left < lo) left = lo, right = lo + min;
        if (right > hi) right = hi, left = hi - min;
    }
    *a = left;
    *b = right;
}
