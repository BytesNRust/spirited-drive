/* See light_band.h. */
#include "light_band.h"

#include <string.h>

void light_band_cells(const LightTrack *f, int time, const unsigned char *made, unsigned nodes, unsigned char *out, unsigned char *marks)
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
    enum { SEEN = 0x80 };   /* on a node's first mark: its paint line is taken */
    const int painted = light_track_count(f, time, LT_PAINT);
    for (int i = 0; i < painted; i++) {   /* a later line of a node replaces the earlier: from the last, a node painted once */
        LightTrackPaint p;
        if (!light_track_get_paint(f, time, painted - 1 - i, &p) || p.node >= nodes || (marks[(size_t)p.node * LT_POINTS] & SEEN) != 0) continue;
        marks[(size_t)p.node * LT_POINTS] |= SEEN;
        for (int k = 0; k < LT_POINTS; k++) {
            const size_t at = (size_t)p.node * LT_POINTS + (size_t)k;
            if (p.value[k] == 0) continue;
            const int v = out[at] + p.value[k];
            out[at] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
            marks[at] |= LIGHT_BAND_PAINT;
        }
    }
    for (unsigned n = 0; painted > 0 && n < nodes; n++) marks[(size_t)n * LT_POINTS] &= (unsigned char)~SEEN;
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
