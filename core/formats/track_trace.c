#include "formats/track_trace.h"
#include "formats/track_trace_bank.h"
#include "formats/track_trace_lanes.h"
#include "formats/track_trace_fence.h"
#include "formats/track_trace_sides.h"

#include "formats/race_stage.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum {
    SAMPLES_PER_SPAN = 64,   /* the arc-length table: its samples map a length to the curve's parameter */
    ANGLE_TURN = 0x4000,     /* 14-bit headings: one full turn */
    ANGLE_HALF = 0x2000,
    POSITION_ONE = 65536,    /* 16.16 */
    MIN_SPACING_UNITS = 1,   /* the generator's smallest distance between nodes */
    NODES_PER_SEGMENT = 4    /* one TRKD chunk: 4 road nodes */
};

#define NODE_SPACING ((double)TRACK_GEN_NODE_LENGTH / POSITION_ONE)

/* The curve: point i to i+1 is span i, the parameter u runs from 0 at the first point to count-1 at the last. */
typedef struct {
    const TracePoint *p;
    int count;
    double *s;               /* arc length at each sample, malloc'd */
    double *u;               /* the curve's parameter at each sample */
    int n;                   /* samples */
    double length;
} Curve;

static double cr(double p0, double p1, double p2, double p3, double t)
{
    const double t2 = t * t, t3 = t2 * t;
    return 0.5 * (2 * p1 + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3);
}

static double cr_d(double p0, double p1, double p2, double p3, double t)
{
    const double t2 = t * t;
    return 0.5 * ((-p0 + p2) + 2 * (2 * p0 - 5 * p1 + 4 * p2 - p3) * t + 3 * (-p0 + 3 * p1 - 3 * p2 + p3) * t2);
}

/* the point (or, with `deriv`, the derivative) of the curve at parameter u, span i = floor(u) (the last span at the end) */
static void eval(const Curve *c, double u, int deriv, double *x, double *z)
{
    int i = (int)floor(u);
    if (i > c->count - 2) i = c->count - 2;
    if (i < 0) i = 0;
    const double t = u - i;
    const TracePoint *p0 = &c->p[i > 0 ? i - 1 : 0], *p1 = &c->p[i], *p2 = &c->p[i + 1];
    const TracePoint *p3 = &c->p[i + 2 < c->count ? i + 2 : c->count - 1];
    *x = deriv ? cr_d(p0->x, p1->x, p2->x, p3->x, t) : cr(p0->x, p1->x, p2->x, p3->x, t);
    *z = deriv ? cr_d(p0->z, p1->z, p2->z, p3->z, t) : cr(p0->z, p1->z, p2->z, p3->z, t);
}

static void curve_free(Curve *c)
{
    free(c->s);
    free(c->u);
    c->s = NULL;
    c->u = NULL;
}

/* the arc-length table of the curve through `p`; 1 on success (curve_free frees it) */
static int curve_make(const TracePoint *p, int count, Curve *c)
{
    const int spans = count - 1, n = spans * SAMPLES_PER_SPAN + 1;
    c->p = p;
    c->count = count;
    c->n = n;
    c->s = malloc(sizeof *c->s * (size_t)n);
    c->u = malloc(sizeof *c->u * (size_t)n);
    if (c->s == NULL || c->u == NULL) {
        curve_free(c);
        return 0;
    }
    for (int k = 0; k < n; ++k) c->u[k] = (double)k / SAMPLES_PER_SPAN;
    c->s[0] = 0;
    double px, pz;
    eval(c, 0, 0, &px, &pz);
    for (int k = 1; k < n; ++k) {
        double x, z;
        eval(c, c->u[k], 0, &x, &z);
        c->s[k] = c->s[k - 1] + hypot(x - px, z - pz);
        px = x;
        pz = z;
    }
    c->length = c->s[n - 1];
    return 1;
}

/* the curve's parameter at arc length `at` (clamped to the curve), by the table */
static double param_at(const Curve *c, double at)
{
    if (at <= c->s[0]) return c->u[0];   /* 0 but for a ring's table, whose arc lengths count from node 0 */
    if (at >= c->length) return c->u[c->n - 1];
    int lo = 0, hi = c->n - 1;
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (c->s[mid] <= at) lo = mid; else hi = mid;
    }
    const double span = c->s[hi] - c->s[lo];
    const double f = span > 0 ? (at - c->s[lo]) / span : 0;
    return c->u[lo] + (c->u[hi] - c->u[lo]) * f;
}

static int check_points(const TracePoint *points, int count, ExchangeError *err)
{
    if (points == NULL || count < TRACE_POINTS_MIN) return exchange_fail(err, "a trace has %d points or more, not %d", TRACE_POINTS_MIN, count), 0;
    for (int i = 0; i < count; ++i) {
        if (!isfinite(points[i].x) || !isfinite(points[i].z)) return exchange_fail(err, "point %d is not a number", i), 0;
        if (fabs(points[i].x) > TRACE_COORD_MAX || fabs(points[i].z) > TRACE_COORD_MAX)
            return exchange_fail(err, "point %d is more than %g m from the origin", i, TRACE_METRES(TRACE_COORD_MAX)), 0;
        if (i > 0 && hypot(points[i].x - points[i - 1].x, points[i].z - points[i - 1].z) < TRACE_STEP_MIN)
            return exchange_fail(err, "point %d is on top of point %d", i, i - 1), 0;
    }
    return 1;
}

double track_trace_length(const TracePoint *points, int count)
{
    if (points == NULL || count < TRACE_POINTS_MIN) return 0;
    Curve c;
    if (!curve_make(points, count, &c)) return 0;
    const double length = c.length;
    curve_free(&c);
    return length;
}

int track_trace_segments(double length)
{
    const int segments = (int)lround(length / (NODES_PER_SEGMENT * NODE_SPACING));
    return segments < TRACK_GEN_MIN_SEGMENTS ? TRACK_GEN_MIN_SEGMENTS : segments;
}

/* the heading (14-bit, 0 along +z, positive to the right) of the curve at parameter u: the direction of its derivative */
static double heading_of(const Curve *c, double u)
{
    double dx, dz;
    eval(c, u, 1, &dx, &dz);
    return atan2(dx, dz) * ANGLE_TURN / (2 * M_PI);
}

/* ---- the road's width: the project's at the start, a key's at its point, a smoothstep between ---- */

typedef struct {
    int point;
    double d;   /* arc length along the curve at the point, units */
    double w;   /* the width there, the verge byte */
} WidthStop;

static double smoothstep(double t)
{
    return t * t * (3 - 2 * t);
}

/* The stops of the width, ascending by point: the start (point 0 with the project's width, unless a key is on it) and every key that sets a width.
 * Fills stops[0..*n) (room for key_count + 1); 0 with err when a key is off the points, off the road's range, or twice on a point. */
static int width_stops(const Curve *c, double width, const TraceKey *keys, int key_count, WidthStop *stops, int *n, ExchangeError *err)
{
    int used = 0;
    for (int k = 0; k < key_count; ++k) {
        if (!(keys[k].has & TRACE_KEY_WIDTH)) continue;
        const int point = keys[k].point;
        if (point < 0 || point >= c->count) return exchange_fail(err, "a road key is on point %d, and the trace has points 0..%d", point, c->count - 1), 0;
        if (!(keys[k].width_m >= TRACE_ROAD_MIN_M && keys[k].width_m <= TRACE_ROAD_MAX_M))
            return exchange_fail(err, "the road key on point %d has width %g m, outside %g..%g m", point, keys[k].width_m, TRACE_ROAD_MIN_M, TRACE_ROAD_MAX_M), 0;
        int at = used;
        while (at > 0 && stops[at - 1].point > point) --at;
        if (at > 0 && stops[at - 1].point == point) return exchange_fail(err, "point %d has a road key twice", point), 0;
        for (int j = used; j > at; --j) stops[j] = stops[j - 1];
        stops[at].point = point;
        stops[at].d = c->s[point * SAMPLES_PER_SPAN];
        stops[at].w = keys[k].width_m * TRACE_WIDTH_PER_METRE;
        ++used;
    }
    if (used == 0 || stops[0].point != 0) {   // the start is a stop too: the project's width, from the first point
        for (int j = used; j > 0; --j) stops[j] = stops[j - 1];
        stops[0].point = 0;
        stops[0].d = 0;
        stops[0].w = width;
        ++used;
    }
    *n = used;
    return 1;
}

/* the width (byte) at arc length `at`: the stop before's, to the stop after's by a smoothstep; the last one's after the last stop */
static double width_at(const WidthStop *stops, int n, double at)
{
    if (at >= stops[n - 1].d) return stops[n - 1].w;
    for (int j = 0; j + 1 < n; ++j) {
        if (at >= stops[j + 1].d) continue;
        const double span = stops[j + 1].d - stops[j].d;
        const double t = span > 0 ? (at - stops[j].d) / span : 1;
        return stops[j].w + (stops[j + 1].w - stops[j].w) * smoothstep(t < 0 ? 0 : t);
    }
    return stops[n - 1].w;
}

/* a side's surface of a key (TRACK_GEN_LEFT / _RIGHT); INHERIT when the key does not set it */
static TraceSurface key_surface(const TraceKey *key, int side)
{
    if (!(key->has & TRACE_KEY_SHOULDER_SURFACE)) return TRACE_SURFACE_INHERIT;
    return side == TRACK_GEN_LEFT ? key->shoulder_l_surface : key->shoulder_r_surface;
}

static int surface_known(TraceSurface s)
{
    return s == TRACE_SURFACE_INHERIT || s == TRACE_SURFACE_VERGE || s == TRACE_SURFACE_TARMAC;
}

/* the keys that set a surface: on the points, a surface each side knows, and one a point; 0 with err naming the point */
static int check_surface_keys(int point_count, const TraceKey *keys, int key_count, ExchangeError *err)
{
    for (int k = 0; k < key_count; ++k) {
        if (!(keys[k].has & TRACE_KEY_SHOULDER_SURFACE)) continue;
        const int point = keys[k].point;
        if (point < 0 || point >= point_count) return exchange_fail(err, "a road key is on point %d, and the trace has points 0..%d", point, point_count - 1), 0;
        if (!surface_known(keys[k].shoulder_l_surface) || !surface_known(keys[k].shoulder_r_surface))
            return exchange_fail(err, "the road key on point %d has a shoulder surface that is not inherit, verge or tarmac", point), 0;
        for (int j = 0; j < k; ++j)
            if ((keys[j].has & TRACE_KEY_SHOULDER_SURFACE) && keys[j].point == point) return exchange_fail(err, "point %d has a road key twice", point), 0;
    }
    return 1;
}

/* the surface of `side` from point `point` on: that of the key with the greatest point not after it that sets the side; the verge before any */
static TraceSurface surface_from(const TraceKey *keys, int key_count, int point, int side)
{
    int best = -1;
    TraceSurface at = TRACE_SURFACE_VERGE;
    for (int k = 0; k < key_count; ++k) {
        const TraceSurface s = key_surface(&keys[k], side);
        if (s == TRACE_SURFACE_INHERIT || keys[k].point > point || keys[k].point <= best) continue;
        best = keys[k].point, at = s;
    }
    return at;
}

/* each node's sides: a tarmac shoulder where the keys make one, from the key's point along the arc to the next key of that side; the verge is left zero (the
 * template's, as before). A node takes what its segment's first node has: the shoulder's picture goes by segment (track_gen strip_side_slots), so the grip
 * changes where the picture does, at the first segment start at or after the key */
static void node_surfaces(const Curve *c, const TraceKey *keys, int key_count, double step, TrackGenNode *out, int count_nodes)
{
    int point = 0;   /* the last control point at or before the node's segment start */
    for (int k = 0; k < count_nodes; ++k) {
        const double at = (k - k % NODES_PER_SEGMENT) * step;
        while (point + 1 < c->count && c->s[(point + 1) * SAMPLES_PER_SPAN] <= at + 1e-9) ++point;
        for (int side = TRACK_GEN_LEFT; side <= TRACK_GEN_RIGHT; ++side) {
            const int tarmac = surface_from(keys, key_count, point, side) == TRACE_SURFACE_TARMAC;
            out[k].side[side].has = tarmac ? (unsigned)TRACK_GEN_SIDE_TARMAC : 0u;
            out[k].side[side].tarmac = tarmac;
        }
    }
}

/* the profile's height in metres at spline parameter u: the monotone curve over the span's chord (track_trace_height_at), the same function a point put in takes its height from */
static double node_height(const Curve *c, const TracePoint *points, int count, double u)
{
    int i = (int)floor(u);
    if (i > c->count - 2) i = c->count - 2;
    if (i < 0) i = 0;
    return track_trace_height_at(points, count, i, u - i);
}

/* each node's grade, percent: the rise over the run to the next node as the integer positions have them (the last node takes the one before it), so the TRI's pitch and its
 * heights agree; a flat road has exactly 0 everywhere */
static void node_grades(TrackGenNode *nodes, int count)
{
    for (int k = 0; k + 1 < count; ++k) {
        const double dx = (double)(nodes[k + 1].position[0] - nodes[k].position[0]) / POSITION_ONE, dz = (double)(nodes[k + 1].position[2] - nodes[k].position[2]) / POSITION_ONE;
        const double rise = (double)(nodes[k + 1].position[1] - nodes[k].position[1]) / POSITION_ONE, run = hypot(dx, dz);
        nodes[k].grade = run > 0 ? 100.0 * rise / run : 0.0;
    }
    if (count > 1) nodes[count - 1].grade = nodes[count - 2].grade;
}

/* the stops of the width, after every key was checked: *width_keys is the keys the widths go by (a width key in a lane stretch is ignored). Both malloc'd. */
static int stops_of_keys(const Curve *c, double width, const TraceKey *keys, int key_count, WidthStop **stops, int *stop_count, ExchangeError *err)
{
    *stops = malloc(sizeof **stops * (size_t)(key_count > 0 ? key_count + 1 : 1));
    TraceKey *width_keys = trace_lanes_width_keys(keys, key_count, c->count);   /* step 4 */
    int ok = 0;
    if (*stops == NULL || width_keys == NULL)
        exchange_fail(err, "out of memory");
    else
        ok = width_stops(c, width, width_keys, key_count, *stops, stop_count, err) && check_surface_keys(c->count, keys, key_count, err) &&
             trace_sides_check(c->count, keys, key_count, err) && trace_bank_check(c->count, keys, key_count, err) && trace_lanes_check(keys, key_count, err) &&
             trace_fence_check(keys, key_count, err);
    free(width_keys);
    return ok;
}

/* `count_nodes` nodes `step` apart along the curve from its arc length 0, the keys' values on them; malloc'd, NULL with err */
static TrackGenNode *build_nodes(const Curve *c, const WidthStop *stops, int stop_count, const TraceKey *keys, int key_count, double step, int count_nodes,
                                 ExchangeError *err)
{
    TrackGenNode *out = calloc((size_t)count_nodes, sizeof *out);   // zero sides: the template's (the keys set them below)
    if (out == NULL) return exchange_fail(err, "out of memory"), NULL;
    for (int k = 0; k < count_nodes; ++k) {
        const double u = param_at(c, k * step);
        double x, z;
        eval(c, u, 0, &x, &z);
        out[k].heading = heading_of(c, u);
        out[k].bank = 0;
        out[k].width = stop_count == 1 ? stops[0].w : width_at(stops, stop_count, k * step);   // one stop: that width as it is (the project's with no key), not a computed one
        out[k].position[0] = (int32_t)lround(x * POSITION_ONE);
        out[k].position[1] = (int32_t)lround(node_height(c, c->p, c->count, u) * POSITION_ONE);   /* the profile's height there (0 for a flat road) */
        out[k].position[2] = (int32_t)lround(z * POSITION_ONE);
    }
    node_grades(out, count_nodes);
    node_surfaces(c, keys, key_count, step, out, count_nodes);
    double *point_s = malloc(sizeof *point_s * (size_t)c->count);   // the sides (step 3) along the arc length, from the keys
    for (int i = 0; point_s != NULL && i < c->count; ++i) point_s[i] = c->s[i * SAMPLES_PER_SPAN];
    if (point_s == NULL || !trace_sides_apply(point_s, keys, key_count, step, out, count_nodes, err) ||
        !trace_fence_apply(point_s, keys, key_count, step, out, count_nodes) ||   /* after the sides: the barrier follows the shoulder */
        !trace_bank_apply(point_s, keys, key_count, step, out, count_nodes, err) ||
        !trace_lanes_apply(point_s, c->count, keys, key_count, step, out, count_nodes)) {
        if (point_s == NULL || err->message[0] == '\0') exchange_fail(err, "out of memory");
        free(out);
        out = NULL;
    }
    free(point_s);
    return out;
}

int track_trace_nodes_keyed(const TracePoint *points, int count, double width, const TraceKey *keys, int key_count, TrackGenNode **nodes,
                            int *node_count, ExchangeError *err)
{
    *nodes = NULL;
    *node_count = 0;
    if (!check_points(points, count, err)) return 0;
    Curve c;
    if (!curve_make(points, count, &c)) return exchange_fail(err, "out of memory"), 0;
    const double length = c.length;
    const int segments = track_trace_segments(length);
    const int count_nodes = NODES_PER_SEGMENT * segments + 1;
    int ok = 0;
    WidthStop *stops = NULL;
    int stop_count = 0;
    if (!stops_of_keys(&c, width, keys, key_count, &stops, &stop_count, err)) {
        // err names the key
    } else if (segments > TRACK_GEN_MAX_SEGMENTS) {
        exchange_fail(err, "the road is %d segments; the most is %d (about %g m)", segments, TRACK_GEN_MAX_SEGMENTS,
                      TRACE_METRES((double)TRACK_GEN_MAX_SEGMENTS * NODES_PER_SEGMENT * NODE_SPACING));
    } else if (length / (NODES_PER_SEGMENT * segments) < MIN_SPACING_UNITS) {
        exchange_fail(err, "the road is too short: %g m for %d points", TRACE_METRES(length), count_nodes);
    } else {
        *nodes = build_nodes(&c, stops, stop_count, keys, key_count, length / (NODES_PER_SEGMENT * segments), count_nodes, err);
        if (*nodes != NULL) {
            *node_count = count_nodes;
            ok = 1;
        }
    }
    free(stops);
    curve_free(&c);
    return ok;
}

int track_trace_ring_segments(double length)
{
    const double segments = length / (NODES_PER_SEGMENT * NODE_SPACING);
    if (!(segments >= TRACE_RING_MIN_SEGMENTS / sqrt(2) && segments <= TRACE_RING_MAX_SEGMENTS * sqrt(2))) return 0;
    int best = TRACE_RING_MIN_SEGMENTS;
    while (best < TRACE_RING_MAX_SEGMENTS && segments > best * sqrt(2)) best *= 2;
    return best;
}

/* A ring is the middle lap of the loop driven three times round: the curve, the widths, the banks and what a key holds are then periodic, so nothing jumps
 * at node 0. The road is made from a lap before node 0, which brings what eases node by node (the lanes) to its value there. */
enum { RING_LAPS = 3 };

int track_trace_ring_nodes_keyed(const TracePoint *points, int count, double width, const TraceKey *keys, int key_count, TrackGenNode **nodes,
                                 int *node_count, ExchangeError *err)
{
    *nodes = NULL;
    *node_count = 0;
    if (!check_points(points, count, err)) return 0;
    if (count < 3) return exchange_fail(err, "a circuit has 3 points or more, not %d", count), 0;
    if (hypot(points[count - 1].x - points[0].x, points[count - 1].z - points[0].z) < TRACE_STEP_MIN)
        return exchange_fail(err, "point %d is on top of point 0: a circuit closes by itself, take the last point out", count - 1), 0;
    for (int k = 0; k < key_count; ++k)
        if (keys[k].point < 0 || keys[k].point >= count)
            return exchange_fail(err, "a road key is on point %d, and the trace has points 0..%d", keys[k].point, count - 1), 0;

    TracePoint *loop = malloc(sizeof *loop * (size_t)(RING_LAPS * count));
    TraceKey *loop_keys = malloc(sizeof *loop_keys * (size_t)(key_count > 0 ? RING_LAPS * key_count : 1));
    if (loop == NULL || loop_keys == NULL) {
        free(loop);
        free(loop_keys);
        return exchange_fail(err, "out of memory"), 0;
    }
    for (int lap = 0; lap < RING_LAPS; ++lap) {
        memcpy(loop + lap * count, points, sizeof *points * (size_t)count);
        for (int k = 0; k < key_count; ++k) {
            loop_keys[lap * key_count + k] = keys[k];
            loop_keys[lap * key_count + k].point += lap * count;
        }
    }
    int ok = 0;
    Curve c;
    if (!curve_make(loop, RING_LAPS * count, &c)) {
        exchange_fail(err, "out of memory");
    } else {
        const double start = c.s[count * SAMPLES_PER_SPAN];
        const double length = c.s[2 * count * SAMPLES_PER_SPAN] - start;
        const int segments = track_trace_ring_segments(length);
        const int ring = NODES_PER_SEGMENT * segments, lead = ring, total = lead + ring + 2;   /* + 2: the closing node and the one its grade is taken to */
        const double step = segments > 0 ? length / ring : 0;
        const double origin = start - lead * step;
        for (int i = 0; i < c.n; ++i) c.s[i] -= origin;
        c.length = c.s[c.n - 1];
        WidthStop *stops = NULL;
        int stop_count = 0;
        TrackGenNode *road = NULL;
        if (segments == 0) {
            exchange_fail(err, "a circuit of %.0f m: it must be %.0f..%.0f m round", TRACE_METRES(length),
                          TRACE_METRES(TRACE_RING_MIN_SEGMENTS / sqrt(2) * NODES_PER_SEGMENT * NODE_SPACING),
                          TRACE_METRES(TRACE_RING_MAX_SEGMENTS * sqrt(2) * NODES_PER_SEGMENT * NODE_SPACING));
        } else if (stops_of_keys(&c, width, loop_keys, RING_LAPS * key_count, &stops, &stop_count, err) &&
                   (road = build_nodes(&c, stops, stop_count, loop_keys, RING_LAPS * key_count, step, total, err)) != NULL) {
            *nodes = malloc(sizeof **nodes * (size_t)(ring + 1));
            if (*nodes == NULL) {
                exchange_fail(err, "out of memory");
            } else {
                memcpy(*nodes, road + lead, sizeof **nodes * (size_t)(ring + 1));
                (*nodes)[ring] = (*nodes)[0];   /* the closing node is node 0 again, to the bit */
                *node_count = ring + 1;
                ok = 1;
            }
        }
        free(road);
        free(stops);
        curve_free(&c);
    }
    free(loop);
    free(loop_keys);
    return ok;
}

int track_trace_nodes(const TracePoint *points, int count, double width, TrackGenNode **nodes, int *node_count, ExchangeError *err)
{
    return track_trace_nodes_keyed(points, count, width, NULL, 0, nodes, node_count, err);
}

void track_trace_point_widths(const TracePoint *points, int count, double width, const TraceKey *keys, int key_count, double *metres)
{
    for (int i = 0; i < count; ++i) metres[i] = 0;
    Curve c;
    ExchangeError err;
    if (points == NULL || count < TRACE_POINTS_MIN || !curve_make(points, count, &c)) return;
    WidthStop *stops = malloc(sizeof *stops * (size_t)(key_count > 0 ? key_count + 1 : 1));
    int n = 0;
    if (stops != NULL && width_stops(&c, width, keys, key_count, stops, &n, &err)) {
        for (int i = 0; i < count; ++i) metres[i] = width_at(stops, n, c.s[i * SAMPLES_PER_SPAN]) / TRACE_WIDTH_PER_METRE;
    }
    free(stops);
    curve_free(&c);
}

void track_trace_point_surfaces(const TraceKey *keys, int key_count, int count, TraceSurface *left, TraceSurface *right)
{
    for (int i = 0; i < count; ++i) {
        left[i] = surface_from(keys, key_count, i, TRACK_GEN_LEFT);
        right[i] = surface_from(keys, key_count, i, TRACK_GEN_RIGHT);
    }
}

void track_trace_point_sides(const TracePoint *points, int count, const TraceKey *keys, int key_count, double (*values)[TRACE_SIDE_FIELDS][2])
{
    Curve c;
    ExchangeError err;
    double *point_s = NULL;
    const int made = points != NULL && count >= 2 && curve_make(points, count, &c);
    if (made && trace_sides_check(count, keys, key_count, &err) && (point_s = malloc(sizeof *point_s * (size_t)count)) != NULL)
        for (int i = 0; i < count; ++i) point_s[i] = c.s[i * SAMPLES_PER_SPAN];
    trace_sides_at_points(point_s, count, keys, key_count, values);   // NULL: the template's for all
    free(point_s);
    if (made) curve_free(&c);
}

void track_trace_point_banks(const TracePoint *points, int count, const TraceKey *keys, int key_count, double *degrees)
{
    Curve c;
    ExchangeError err;
    double *point_s = NULL;
    const int made = points != NULL && count >= 2 && curve_make(points, count, &c);
    if (made && trace_sides_check(count, keys, key_count, &err) && trace_bank_check(count, keys, key_count, &err) &&
        (point_s = malloc(sizeof *point_s * (size_t)count)) != NULL)
        for (int i = 0; i < count; ++i) point_s[i] = c.s[i * SAMPLES_PER_SPAN];
    trace_bank_at_points(point_s, count, keys, key_count, degrees);   // NULL: level for all
    free(point_s);
    if (made) curve_free(&c);
}

/* ---- the key list's edits ---- */

int track_trace_key_find(const TraceKey *keys, int count, int point)
{
    for (int i = 0; i < count; ++i)
        if (keys[i].point == point) return i;
    return -1;
}

/* the index of the key on `point`, a new empty one (the list kept ascending) when there is none; -1 when out of memory */
static int key_slot(TraceKey **keys, int *count, int *cap, int point)
{
    int at = track_trace_key_find(*keys, *count, point);
    if (at < 0) {
        if (*count == *cap) {
            const int grown = *cap == 0 ? 8 : *cap * 2;
            TraceKey *more = realloc(*keys, sizeof *more * (size_t)grown);
            if (more == NULL) return -1;
            *keys = more;
            *cap = grown;
        }
        at = *count;
        while (at > 0 && (*keys)[at - 1].point > point) {
            (*keys)[at] = (*keys)[at - 1];
            --at;
        }
        memset(&(*keys)[at], 0, sizeof **keys);   // every value of a new key unset, the sides too
        (*keys)[at].point = point;
        ++*count;
    }
    return at;
}

int track_trace_key_set_width(TraceKey **keys, int *count, int *cap, int point, double metres)
{
    const int at = key_slot(keys, count, cap, point);
    if (at < 0) return 0;
    (*keys)[at].has |= TRACE_KEY_WIDTH;
    (*keys)[at].width_m = metres;
    return 1;
}

static void key_remove_at(TraceKey *keys, int *count, int at)
{
    for (int i = at; i + 1 < *count; ++i) keys[i] = keys[i + 1];
    --*count;
}

void track_trace_key_clear_width(TraceKey *keys, int *count, int point)
{
    const int at = track_trace_key_find(keys, *count, point);
    if (at < 0) return;
    keys[at].has &= ~(unsigned)TRACE_KEY_WIDTH;
    keys[at].width_m = 0;
    if (keys[at].has == 0) key_remove_at(keys, count, at);   // no other value set (the next steps' bits will say): the key is nothing
}

int track_trace_key_set_surface(TraceKey **keys, int *count, int *cap, int point, int side, TraceSurface surface)
{
    if ((side != TRACK_GEN_LEFT && side != TRACK_GEN_RIGHT) || !surface_known(surface)) return 0;
    int at = track_trace_key_find(*keys, *count, point);
    if (at < 0 && surface == TRACE_SURFACE_INHERIT) return 1;   // inheriting where no key is: nothing to do
    if (at < 0 && (at = key_slot(keys, count, cap, point)) < 0) return 0;
    TraceKey *k = &(*keys)[at];
    *(side == TRACK_GEN_LEFT ? &k->shoulder_l_surface : &k->shoulder_r_surface) = surface;
    if (k->shoulder_l_surface == TRACE_SURFACE_INHERIT && k->shoulder_r_surface == TRACE_SURFACE_INHERIT) k->has &= ~(unsigned)TRACE_KEY_SHOULDER_SURFACE;
    else k->has |= TRACE_KEY_SHOULDER_SURFACE;
    if (k->has == 0) key_remove_at(*keys, count, at);   // it sets nothing any more
    return 1;
}

void track_trace_keys_insert_point(TraceKey *keys, int count, int index)
{
    for (int i = 0; i < count; ++i)
        if (keys[i].point >= index) ++keys[i].point;
}

void track_trace_keys_remove_point(TraceKey *keys, int *count, int index)
{
    const int at = track_trace_key_find(keys, *count, index);
    if (at >= 0) key_remove_at(keys, count, at);
    for (int i = 0; i < *count; ++i)
        if (keys[i].point > index) --keys[i].point;
}

double track_trace_turn_degrees(double from, double to)
{
    double d = fmod(to - from, ANGLE_TURN);
    if (d > ANGLE_HALF) d -= ANGLE_TURN;
    if (d < -ANGLE_HALF) d += ANGLE_TURN;
    return d * 360.0 / ANGLE_TURN;
}

/* a node's turn from the node before (degrees, unsigned) and the radius of that turn (units; 0 on a straight) */
static void node_turn_radius(const TrackGenNode *nodes, int i, double *turn, double *radius)
{
    *turn = fabs(track_trace_turn_degrees(nodes[i - 1].heading, nodes[i].heading));
    *radius = 0;
    if (*turn > 1e-9) {
        const double dx = ((double)nodes[i].position[0] - nodes[i - 1].position[0]) / POSITION_ONE;
        const double dz = ((double)nodes[i].position[2] - nodes[i - 1].position[2]) / POSITION_ONE;
        *radius = hypot(dx, dz) / (*turn * M_PI / 180);
    }
}

/* a side's value in 1/8 m past the road edge, the template's (TRACE_*_DEFAULT_M) where the node does not say it */
static double side_eighths(const TrackGenSide *s, unsigned bit)
{
    if (!(s->has & bit)) return 8 * (bit == TRACK_GEN_SIDE_SHOULDER ? TRACE_SHOULDER_DEFAULT_M : TRACE_BARRIER_DEFAULT_M);
    return bit == TRACK_GEN_SIDE_SHOULDER ? s->shoulder : s->barrier;
}

/* the most a shoulder or a wall distance moves from node i - 1 to node i, in metres */
static double side_step(const TrackGenNode *nodes, int i)
{
    static const unsigned BITS[2] = { TRACK_GEN_SIDE_SHOULDER, TRACK_GEN_SIDE_BARRIER };
    double most = 0;
    for (int side = 0; side < 2; ++side)
        for (int b = 0; b < 2; ++b)
            most = fmax(most, fabs(side_eighths(&nodes[i].side[side], BITS[b]) - side_eighths(&nodes[i - 1].side[side], BITS[b])) / 8);
    return most;
}

/* the farther wall a node gives from the centre in 1/8 m, as the generator writes its byte: the road edge's plus the wall's distance (0 when it
 * gives none: the template's wall is the generator's own, and track_generate_nodes refuses only a node's) */
/* the half on `side` in 1/8 m: a node's right half is width_r when it has one (a lane stretch, step 4) */
static double half_eighths(const TrackGenNode *n, int side) { return side == TRACK_GEN_RIGHT && n->width_r > 0 ? n->width_r : n->width; }

/* how much the whole road's width changes from node i - 1 to node i, in metres: both halves (a lane stretch's taper moves one at a time) */
static double width_step_m(const TrackGenNode *nodes, int i)
{
    const double now = half_eighths(&nodes[i], TRACK_GEN_LEFT) + half_eighths(&nodes[i], TRACK_GEN_RIGHT);
    const double before = half_eighths(&nodes[i - 1], TRACK_GEN_LEFT) + half_eighths(&nodes[i - 1], TRACK_GEN_RIGHT);
    return fabs(now - before) / (2 * TRACE_WIDTH_PER_METRE);
}

static long wall_eighths(const TrackGenNode *n)
{
    long most = 0;
    for (int side = 0; side < 2; ++side) {
        if (!(n->side[side].has & TRACK_GEN_SIDE_BARRIER)) continue;
        const long at = lround(half_eighths(n, side)) + lround(n->side[side].barrier);
        if (at > most) most = at;
    }
    return most;
}

/* how much the slope's angle changes from node i - 1 to node i, in degrees */
static double grade_change_deg(const TrackGenNode *nodes, int i)
{
    return fabs(atan(nodes[i].grade / 100.0) - atan(nodes[i - 1].grade / 100.0)) * 180.0 / M_PI;
}

void track_trace_flags(const TrackGenNode *nodes, int count, TraceFlags *flags)
{
    for (int i = 0; i < count; ++i) {
        TraceFlags f = wall_eighths(&nodes[i]) > 255 ? TRACE_FLAG_WALL_FAR : 0;
        const double bank = fabs(nodes[i].bank);   /* the node's own, the first's too */
        if (bank > TRACE_BANK_MAX_DEG) f |= TRACE_FLAG_BANK_LIMIT;   /* exactly the generator's test: what is red is what it refuses */
        else if (bank > TRACE_BANK_WARN_DEG) f |= TRACE_FLAG_BANK_WARN;
        if (fabs(nodes[i].grade) > TRACK_GEN_GRADE_MAX_PERCENT) f |= TRACE_FLAG_GRADE_LIMIT;   /* exactly the generator's test */
        if (i > 0 && grade_change_deg(nodes, i) > TRACE_GRADE_CHANGE_WARN_DEG + 1e-6) f |= TRACE_FLAG_GRADE_WARN;
        if (i == 0) {
            flags[i] = f;
            continue;
        }
        double turn, radius;
        node_turn_radius(nodes, i, &turn, &radius);
        if (turn > TRACE_TURN_MAX_DEGREES + 1e-6) f |= TRACE_FLAG_TURN;
        else if (turn > TRACE_TURN_WARN_DEGREES + 1e-6) f |= TRACE_FLAG_TURN_WARN;
        if (turn > 1e-9) {   // a turn with no distance (radius 0) is under every limit
            if (radius < TRACE_RADIUS_MIN) f |= TRACE_FLAG_RADIUS;
            else if (radius < TRACE_RADIUS_WARN) f |= TRACE_FLAG_RADIUS_WARN;
        }
        if (width_step_m(nodes, i) > TRACE_WIDTH_STEP_WARN_M + 1e-6) f |= TRACE_FLAG_WIDTH_WARN;
        if (side_step(nodes, i) > TRACE_SIDE_STEP_WARN_M + 1e-6) f |= TRACE_FLAG_SIDE_WARN;
        flags[i] = f;
    }
}

static void problem_of(const TrackGenNode *nodes, int i, TraceFlags flags, TraceProblem *p)
{
    memset(p, 0, sizeof *p);
    p->node = i;
    p->red = (flags & TRACE_FLAG_RED_BITS) != 0;
    p->flags = flags;
    if (i > 0) node_turn_radius(nodes, i, &p->turn, &p->radius);
    p->width_step = (flags & TRACE_FLAG_WIDTH_WARN) ? width_step_m(nodes, i) : 0;
    p->side_step = (flags & TRACE_FLAG_SIDE_WARN) ? side_step(nodes, i) : 0;
    p->wall_m = (flags & TRACE_FLAG_WALL_FAR) ? (double)wall_eighths(&nodes[i]) / 8.0 : 0;
    p->bank = (flags & (TRACE_FLAG_BANK_WARN | TRACE_FLAG_BANK_LIMIT)) ? nodes[i].bank : 0;
    p->grade = (flags & TRACE_FLAG_GRADE_LIMIT) ? nodes[i].grade : 0;
    p->grade_change = (flags & TRACE_FLAG_GRADE_WARN) && i > 0 ? grade_change_deg(nodes, i) : 0;
}

int track_trace_problems(const TrackGenNode *nodes, int count, const TraceFlags *flags, TraceProblem *out, int cap)
{
    int total = 0;
    for (int pass = 0; pass < 2; ++pass) {   /* the red nodes, then the amber ones */
        for (int i = 0; i < count; ++i) {
            const int red = (flags[i] & TRACE_FLAG_RED_BITS) != 0;
            if (flags[i] == 0 || red != (pass == 0)) continue;
            if (total < cap) problem_of(nodes, i, flags[i], &out[total]);
            ++total;
        }
    }
    return total;
}

#define DEGREE "\xc2\xb0"

int track_trace_stage_min_nodes(void)
{
    return RACE_STAGE_END + RACE_GRID_FRONT + 2;
}

double track_trace_stage_min_length(void)
{
    const int segments = (track_trace_stage_min_nodes() - 1 + NODES_PER_SEGMENT - 1) / NODES_PER_SEGMENT;
    return ceil(TRACE_METRES((segments + 0.25) * NODES_PER_SEGMENT * NODE_SPACING));
}

int track_trace_stage_short(int node_count, char *out, size_t cap) { return track_trace_stage_short_at(node_count, 0, 0, out, cap); }

int track_trace_stage_short_at(int node_count, int start, int run_off, char *out, size_t cap)
{
    const int front = start > 0 ? start : RACE_GRID_FRONT, tail = run_off > 0 ? run_off : RACE_STAGE_END;
    const int least = front + tail + (start > 0 || run_off > 0 ? 4 : 2);   /* a card's own lines: track_piece.c's rule, a point of road between them */
    if (cap > 0) out[0] = '\0';
    if (node_count >= least) return 0;
    const double node_km = TRACE_METRES(TRACK_GEN_NODE_LENGTH / 65536.0) / 1000.0;   /* the spacing, 16.16 */
    const int road = node_count > 0 ? node_count - 1 : 0, needs = least - 1;
    if (cap > 0)   /* a cut text is still the reason: snprintf ends it within cap */
        (void)snprintf(out, cap, "too short for a stage: %.2f km of road (%d points); a stage needs %.2f km (%d points): the race ends %d points (%.2f km) before the "
                                 "road's last point, and the front row starts at point %d", road * node_km, road, needs * node_km, needs, tail,
                       tail * node_km, front);
    return 1;
}

void track_trace_problem_text(const TraceProblem *p, char *out, size_t cap)
{
    const int turn_red = (p->flags & TRACE_FLAG_TURN) != 0, turn = turn_red || (p->flags & TRACE_FLAG_TURN_WARN);
    const int radius_red = (p->flags & TRACE_FLAG_RADIUS) != 0, radius = radius_red || (p->flags & TRACE_FLAG_RADIUS_WARN);
    const int width = (p->flags & TRACE_FLAG_WIDTH_WARN) != 0;
    char clauses[8][64];
    int n = 0;
    if (turn) snprintf(clauses[n++], sizeof clauses[0], "turns %.1f" DEGREE " (more than %g" DEGREE ")", p->turn, turn_red ? TRACE_TURN_MAX_DEGREES : TRACE_TURN_WARN_DEGREES);
    if (radius) snprintf(clauses[n++], sizeof clauses[0], "radius %.0f m (under %g m)", TRACE_METRES(p->radius), TRACE_METRES(radius_red ? TRACE_RADIUS_MIN : TRACE_RADIUS_WARN));
    if (width) snprintf(clauses[n++], sizeof clauses[0], "width changes %.2f m (more than %g m)", p->width_step, TRACE_WIDTH_STEP_WARN_M);
    if (p->flags & TRACE_FLAG_SIDE_WARN)
        snprintf(clauses[n++], sizeof clauses[0], "a shoulder or barrier moves %.2f m (more than %g m)", p->side_step, TRACE_SIDE_STEP_WARN_M);
    if (p->flags & TRACE_FLAG_WALL_FAR) snprintf(clauses[n++], sizeof clauses[0], "a barrier %.1f m from the centre (more than %g m)", p->wall_m, TRACE_WALL_FAR_M);
    if (p->flags & (TRACE_FLAG_BANK_WARN | TRACE_FLAG_BANK_LIMIT))
        snprintf(clauses[n++], sizeof clauses[0], "banks %.1f" DEGREE " (more than %g" DEGREE ")", fabs(p->bank),
                 (p->flags & TRACE_FLAG_BANK_LIMIT) ? TRACE_BANK_MAX_DEG : TRACE_BANK_WARN_DEG);
    if (p->flags & TRACE_FLAG_GRADE_LIMIT)
        snprintf(clauses[n++], sizeof clauses[0], "%s %.0f %% (more than %g %%)", p->grade >= 0 ? "climbs" : "descends", fabs(p->grade), TRACK_GEN_GRADE_MAX_PERCENT);
    if (p->flags & TRACE_FLAG_GRADE_WARN)
        snprintf(clauses[n++], sizeof clauses[0], "the slope changes %.1f" DEGREE " (more than %g" DEGREE ")", p->grade_change, TRACE_GRADE_CHANGE_WARN_DEG);
    snprintf(out, cap, "point %d: ", p->node);
    for (int i = 0; i < n; ++i) {
        const size_t at = strlen(out);
        snprintf(out + at, cap > at ? cap - at : 0, "%s%s", i > 0 ? " and " : "", clauses[i]);
    }
    const size_t at = strlen(out);
    snprintf(out + at, cap > at ? cap - at : 0, ", %s", p->red ? "can't be built" : "may not look right");
}

int track_trace_summary(const TraceFlags *flags, int count, TraceSummaryLine lines[TRACE_SUMMARY_LINES])
{
    enum { RULE_TURN, RULE_RADIUS, RULE_WIDTH, RULE_WALL, RULE_SIDE, RULE_BANK, RULE_GRADE, RULE_SLOPE };
    static const struct { TraceFlags bit; int red, kind; } RULES[TRACE_SUMMARY_LINES] = {
        { TRACE_FLAG_TURN, 1, RULE_TURN }, { TRACE_FLAG_RADIUS, 1, RULE_RADIUS }, { TRACE_FLAG_WALL_FAR, 1, RULE_WALL }, { TRACE_FLAG_BANK_LIMIT, 1, RULE_BANK }, { TRACE_FLAG_GRADE_LIMIT, 1, RULE_GRADE },
        { TRACE_FLAG_TURN_WARN, 0, RULE_TURN }, { TRACE_FLAG_RADIUS_WARN, 0, RULE_RADIUS }, { TRACE_FLAG_WIDTH_WARN, 0, RULE_WIDTH },
        { TRACE_FLAG_SIDE_WARN, 0, RULE_SIDE }, { TRACE_FLAG_BANK_WARN, 0, RULE_BANK }, { TRACE_FLAG_GRADE_WARN, 0, RULE_SLOPE }
    };
    int used = 0;
    for (int r = 0; r < TRACE_SUMMARY_LINES; ++r) {
        int nodes = 0;
        for (int i = 0; i < count; ++i) nodes += (flags[i] & RULES[r].bit) != 0;
        if (nodes == 0) continue;
        const char *plural = nodes == 1 ? "" : "s";
        const char *verdict = RULES[r].red ? "the track can't be built" : (nodes == 1 ? "it may not look right in the game" : "they may not look right in the game");
        lines[used].red = RULES[r].red;
        lines[used].nodes = nodes;
        if (RULES[r].kind == RULE_TURN)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s turn%s more than %g" DEGREE " per point: %s", nodes, plural, nodes == 1 ? "s" : "",
                     RULES[r].red ? TRACE_TURN_MAX_DEGREES : TRACE_TURN_WARN_DEGREES, verdict);
        else if (RULES[r].kind == RULE_RADIUS)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s %s on a curve of radius under %g m: %s", nodes, plural, nodes == 1 ? "is" : "are",
                     TRACE_METRES(RULES[r].red ? TRACE_RADIUS_MIN : TRACE_RADIUS_WARN), verdict);
        else if (RULES[r].kind == RULE_WIDTH)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s change%s width by more than %g m per point: %s", nodes, plural, nodes == 1 ? "s" : "",
                     TRACE_WIDTH_STEP_WARN_M, verdict);
        else if (RULES[r].kind == RULE_WALL)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s %s a barrier more than %g m from the centre: %s", nodes, plural, nodes == 1 ? "has" : "have",
                     TRACE_WALL_FAR_M, verdict);
        else if (RULES[r].kind == RULE_SIDE)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s move%s a shoulder or a barrier by more than %g m: %s", nodes, plural, nodes == 1 ? "s" : "",
                     TRACE_SIDE_STEP_WARN_M, verdict);
        else if (RULES[r].kind == RULE_GRADE)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s climb or descend more than %g %%: %s", nodes, plural, TRACK_GEN_GRADE_MAX_PERCENT, verdict);
        else if (RULES[r].kind == RULE_SLOPE)
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s change%s the slope by more than %g" DEGREE " per point: %s", nodes, plural, nodes == 1 ? "s" : "",
                     TRACE_GRADE_CHANGE_WARN_DEG, verdict);
        else
            snprintf(lines[used].text, TRACE_SUMMARY_TEXT, "%d point%s bank%s more than %g" DEGREE ": %s", nodes, plural, nodes == 1 ? "s" : "",
                     RULES[r].red ? TRACE_BANK_MAX_DEG : TRACE_BANK_WARN_DEG, verdict);
        ++used;
    }
    return used;
}

void track_trace_distances(const TrackGenNode *nodes, int count, double *metres)
{
    double at = 0;
    for (int i = 0; i < count; ++i) {
        at += i > 0 ? track_trace_step(nodes, i) : 0;
        metres[i] = at;
    }
}

double track_trace_signed_turn(const TrackGenNode *nodes, int i)
{
    return i > 0 ? track_trace_turn_degrees(nodes[i - 1].heading, nodes[i].heading) : 0;
}

double track_trace_step(const TrackGenNode *nodes, int i)
{
    if (i <= 0) return 0;
    const double dx = ((double)nodes[i].position[0] - nodes[i - 1].position[0]) / POSITION_ONE;
    const double dy = ((double)nodes[i].position[1] - nodes[i - 1].position[1]) / POSITION_ONE;
    const double dz = ((double)nodes[i].position[2] - nodes[i - 1].position[2]) / POSITION_ONE;
    return TRACE_METRES(sqrt(dx * dx + dy * dy + dz * dz));
}

void track_trace_point_distances(const TracePoint *points, int count, double *metres)
{
    Curve c;
    if (points == NULL || count < TRACE_POINTS_MIN || !curve_make(points, count, &c)) {
        for (int i = 0; i < count; ++i) metres[i] = 0;
        return;
    }
    for (int i = 0; i < count; ++i) metres[i] = TRACE_METRES(c.s[i * SAMPLES_PER_SPAN]);
    curve_free(&c);
}

void track_trace_turn_text(double degrees, char *out, size_t cap)
{
    if (fabs(degrees) < 0.05) snprintf(out, cap, "-");
    else snprintf(out, cap, "%c %.1f" DEGREE, degrees > 0 ? 'R' : 'L', fabs(degrees));
}
