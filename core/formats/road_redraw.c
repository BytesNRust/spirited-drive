#include "formats/road_redraw.h"

#include "formats/track_gen.h"
#include "formats/tri.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { PER = TRI_NODES_PER_SEGMENT, ANGLE_TURN = 0x4000, AT_POSITION = 8, AT_SLOPE = 0x14, AT_BANK = 0x16, AT_HEADING = 0x18 };

static int32_t get_i32(const uint8_t *p) { return (int32_t)(p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static void put_i32(uint8_t *p, int32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)((uint32_t)v >> (8 * i)); }

static const uint8_t *node_at(const uint8_t *tri, int i) { return tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE; }

/* a node's 14-bit angle, signed */
static int angle_at(const uint8_t *node, int at)
{
    const int v = (node[at] | node[at + 1] << 8) & (ANGLE_TURN - 1);
    return v >= ANGLE_TURN / 2 ? v - ANGLE_TURN : v;
}

static double metres(const uint8_t *node, int axis) { return get_i32(node + AT_POSITION + 4 * axis) / 65536.0; }
static double ground_step(const uint8_t *a, const uint8_t *b) { return hypot(metres(b, 0) - metres(a, 0), metres(b, 2) - metres(a, 2)); }
static double grade_of(const uint8_t *node) { return tan(angle_at(node, AT_SLOPE) * 2 * M_PI / ANGLE_TURN); }
static double between(double a, double b, double t) { return a + (b - a) * t; }

static int check(const Tri *t, const RoadRedraw *by, ExchangeError *err)
{
    const int count = (int)t->node_count;
    if (tri_is_circuit(t)) return exchange_fail(err, "a circuit's road cannot be drawn anew (its ring is a power of two segments)"), 0;
    if (by->first < 0 || by->last >= count || by->first % PER != 0 || by->last % PER != 0)
        return exchange_fail(err, "a stretch drawn anew starts and ends at a segment's first node, inside the road"), 0;
    if (by->last - by->first < ROAD_REDRAW_MIN_SEGMENTS * PER)
        return exchange_fail(err, "a stretch drawn anew has %d segments or more", ROAD_REDRAW_MIN_SEGMENTS), 0;
    if (by->mirror < 0 || by->mirror > (ROAD_MIRROR_LEFT_RIGHT | ROAD_MIRROR_FRONT_BACK) || (by->mirror != 0 && by->count != 0))
        return exchange_fail(err, "a stretch is mirrored left/right or front/back, or drawn through points"), 0;
    if (by->count < 0 || by->count > ROAD_REDRAW_POINTS_MAX) return exchange_fail(err, "a stretch takes %d points at most", ROAD_REDRAW_POINTS_MAX), 0;
    return 1;
}

/* a copy of the road to make the stretch from: the generator takes its cross-section from segment TRACK_GEN_MODEL_SEGMENT and node 1, so those are
 * the stretch's own first ones (malloc'd; NULL out of memory) */
static uint8_t *template_cut(const uint8_t *tri, size_t size, const Tri *t, int first)
{
    uint8_t *cut = malloc(size);
    if (cut == NULL) return NULL;
    memcpy(cut, tri, size);
    const int model = t->segment_count > TRACK_GEN_MODEL_SEGMENT ? TRACK_GEN_MODEL_SEGMENT : (int)t->segment_count - 1;
    memcpy(cut + t->terrain_offset + (size_t)model * TRI_SEGMENT_SIZE, tri + t->terrain_offset + (size_t)(first / PER) * TRI_SEGMENT_SIZE, TRI_SEGMENT_SIZE);
    memcpy(cut + TRI_NODES_OFFSET + (size_t)(model * PER) * TRI_NODE_SIZE, node_at(tri, first), (size_t)PER * TRI_NODE_SIZE);
    memcpy(cut + TRI_NODES_OFFSET + TRI_NODE_SIZE, node_at(tri, first), TRI_NODE_SIZE);
    return cut;
}

/* the new stretch's nodes into `out` (TRI_NODE_CAPACITY), the first where node `first` is and the last where node `last` is; their count, 0 with err */
static int stretch_nodes(const uint8_t *tri, const RoadRedraw *by, TrackGenNode *out, ExchangeError *err)
{
    const uint8_t *a = node_at(tri, by->first), *b = node_at(tri, by->last);
    double length = 0;
    for (int i = by->first; i < by->last; ++i) length += ground_step(node_at(tri, i), node_at(tri, i + 1));
    const RoadPathNode from = { metres(a, 0), metres(a, 2), angle_at(a, AT_HEADING) * 2 * M_PI / ANGLE_TURN };
    const RoadPathNode to = { metres(b, 0), metres(b, 2), angle_at(b, AT_HEADING) * 2 * M_PI / ANGLE_TURN };
    RoadPathNode *line = malloc(TRI_NODE_CAPACITY * sizeof *line);
    if (line == NULL) return exchange_fail(err, "out of memory"), 0;
    int n = 0;
    if (!road_path_fit(&from, &to, by->through, by->count, length / (by->last - by->first), line, TRI_NODE_CAPACITY, &n, err)) n = 0;
    double run = 0, whole = 0;
    for (int i = 1; i < n; ++i) whole += hypot(line[i].x - line[i - 1].x, line[i].z - line[i - 1].z);
    /* heights: a cubic that leaves and arrives at the two nodes' height and grade */
    const double ya = metres(a, 1), yb = metres(b, 1), ga = grade_of(a) * whole, gb = grade_of(b) * whole;
    for (int i = 0; i < n; ++i) {
        if (i > 0) run += hypot(line[i].x - line[i - 1].x, line[i].z - line[i - 1].z);
        const double t = whole > 0 ? run / whole : 0, t2 = t * t, t3 = t2 * t;
        const double y = ya * (2 * t3 - 3 * t2 + 1) + ga * (t3 - 2 * t2 + t) + yb * (3 * t2 - 2 * t3) + gb * (t3 - t2);
        const double slope = ya * (6 * t2 - 6 * t) + ga * (3 * t2 - 4 * t + 1) + yb * (6 * t - 6 * t2) + gb * (3 * t2 - 2 * t);
        out[i] = (TrackGenNode){ .heading = line[i].heading / (2 * M_PI) * ANGLE_TURN,
                                 .grade = whole > 0 ? 100 * slope / whole : 0,
                                 .bank = between(angle_at(a, AT_BANK), angle_at(b, AT_BANK), t) * 360.0 / ANGLE_TURN,
                                 .width = between(a[0], b[0], t),
                                 .width_r = between(a[1], b[1], t) - (a[1] - a[0]),   /* the strip is the first node's: only what the half changes by */
                                 .position = { (int32_t)lround(line[i].x * 65536), (int32_t)lround(y * 65536), (int32_t)lround(line[i].z * 65536) } };
    }
    free(line);
    return n;
}

/* `a`, in radians, within half a turn */
static double wrapped_angle(double a) { return remainder(a, 2 * M_PI); }
static double heading_of(const uint8_t *node) { return angle_at(node, AT_HEADING) * 2 * M_PI / ANGLE_TURN; }

/* the stretch's own nodes mirrored into `out`, the first where it is: their steps' lengths and headings from the first node's, negated (left/right)
 * or taken from the far end (front/back). Heights stay by node. */
static int mirrored_nodes(const uint8_t *tri, const RoadRedraw *by, TrackGenNode *out)
{
    const int n = by->last - by->first + 1;
    const int back = (by->mirror & ROAD_MIRROR_FRONT_BACK) != 0;
    const double side = (by->mirror & ROAD_MIRROR_LEFT_RIGHT) != 0 ? -1 : 1;
    const uint8_t *a = node_at(tri, by->first), *b = node_at(tri, by->last);
    const double h0 = heading_of(a), end = wrapped_angle(heading_of(b) - h0);
    double x = metres(a, 0), z = metres(a, 2);
    for (int i = 0; i < n; ++i) {
        const int from = by->first + (back ? n - 1 - i : i);
        if (i > 0) {
            const int step = back ? by->first + n - i : by->first + i;   /* the chord into node `step` */
            const uint8_t *p = node_at(tri, step - 1), *q = node_at(tri, step);
            const double chord = wrapped_angle(atan2(metres(q, 0) - metres(p, 0), metres(q, 2) - metres(p, 2)) - h0);
            const double to = h0 + side * (back ? end - chord : chord), length = ground_step(p, q);
            x += length * sin(to), z += length * cos(to);
        }
        const double turned = wrapped_angle(heading_of(node_at(tri, from)) - h0);
        const double bank = side * angle_at(node_at(tri, from), AT_BANK) * 360.0 / ANGLE_TURN;
        out[i] = (TrackGenNode){ .heading = (h0 + side * (back ? end - turned : turned)) / (2 * M_PI) * ANGLE_TURN,
                                 .grade = 100 * grade_of(node_at(tri, by->first + i)),
                                 .bank = bank,
                                 .width = between(a[0], b[0], (double)i / (n - 1)),
                                 .width_r = between(a[1], b[1], (double)i / (n - 1)) - (a[1] - a[0]),
                                 .position = { (int32_t)lround(x * 65536), get_i32(node_at(tri, by->first + i) + AT_POSITION + 4), (int32_t)lround(z * 65536) } };
    }
    return n;
}

/* the objects outside the stretch, those after it `delta` nodes on; the -1 after them */
static void move_scenery(uint8_t *out, const uint8_t *in, const Tri *t, const RoadRedraw *by, int delta)
{
    size_t kept = 0;
    for (uint32_t i = 0; i < t->scenery_count; ++i) {
        const uint8_t *r = in + (size_t)i * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(r);
        if (node >= by->first && node < by->last) continue;
        uint8_t *to = out + kept++ * TRI_SCENERY_SIZE;
        memcpy(to, r, TRI_SCENERY_SIZE);
        if (node >= by->last && node <= (int32_t)t->node_count) put_i32(to, node + delta);
    }
    if (kept < t->scenery_area) memset(out + kept * TRI_SCENERY_SIZE, 0xff, 4);
}

typedef struct {
    const uint8_t *tri, *terrain;   /* the road as it was */
    const uint8_t *made, *made_terrain;   /* the stretch, generated */
    int added;                      /* its segments */
} Join;

/* the computer drivers take the new bends at their own pace: a segment's first speed byte comes down to what its sharpest turn takes */
static void slow_bends(uint8_t *header, int first_segment, int segments)
{
    uint8_t *speeds = header + TRI_SPEEDS_OFFSET;
    for (int s = first_segment; s < first_segment + segments; ++s) {
        double radius = INFINITY;
        for (int i = s * PER - 1; i < (s + 1) * PER; ++i) {   /* and the turn into the segment */
            if (i < 0) continue;
            const uint8_t *a = node_at(header, i), *b = node_at(header, i + 1);
            const int turn = (angle_at(b, AT_HEADING) - angle_at(a, AT_HEADING)) & (ANGLE_TURN - 1);
            const int by = turn > ANGLE_TURN / 2 ? ANGLE_TURN - turn : turn;
            if (by != 0) radius = fmin(radius, ground_step(a, b) / (by * 2 * M_PI / ANGLE_TURN));
        }
        const double pace = road_curve_pace(radius);
        if (pace < speeds[3 * s]) speeds[3 * s] = (uint8_t)lround(pace);
    }
}

/* the nodes, speeds and terrain of the road with the stretch in it, into a header of zeroed node and speed tables */
static void join(const Join *j, const Tri *t, const RoadRedraw *by, uint8_t *header, uint8_t *terrain)
{
    const int count = (int)t->node_count, inside = j->added * PER, delta = inside - (by->last - by->first);
    uint8_t *nodes = header + TRI_NODES_OFFSET;
    memcpy(nodes, node_at(j->tri, 0), (size_t)(by->first + 1) * TRI_NODE_SIZE);
    const uint8_t *a = node_at(j->tri, by->first), *b = node_at(j->tri, by->last);
    for (int i = 1; i < inside; ++i) {
        uint8_t *node = nodes + (size_t)(by->first + i) * TRI_NODE_SIZE;
        memcpy(node, node_at(j->made, i), TRI_NODE_SIZE);
        for (int k = 0; k < 4; ++k) node[k] = (uint8_t)lround(between(a[k], b[k], (double)i / inside));   /* verges and walls */
        memcpy(node + 4, a + 4, 4);                                                                        /* lanes, surface, road property */
    }
    memcpy(nodes + (size_t)(by->last + delta) * TRI_NODE_SIZE, b, (size_t)(count - by->last + 1) * TRI_NODE_SIZE);

    const int s0 = by->first / PER, s1 = by->last / PER, total = (int)t->segment_count - (s1 - s0) + j->added;
    for (int s = 0; s < total; ++s) {
        int was = s < s0 ? s : s < s0 + j->added ? s0 + (s - s0) * (s1 - s0) / j->added : s - delta / PER;
        if (by->mirror & ROAD_MIRROR_FRONT_BACK && s >= s0 && s < s1) was = s1 - 1 - (s - s0);   /* the drivers' paces go with the bends */
        memcpy(header + TRI_SPEEDS_OFFSET + 3 * s, j->tri + TRI_SPEEDS_OFFSET + 3 * was, 3);
        uint8_t *segment = terrain + (size_t)s * TRI_SEGMENT_SIZE;
        if (s >= s0 && s < s0 + j->added) {
            memcpy(segment, j->made_terrain + (size_t)(s - s0) * TRI_SEGMENT_SIZE, TRI_SEGMENT_SIZE);
        } else {
            memcpy(segment, j->terrain + (size_t)was * TRI_SEGMENT_SIZE, TRI_SEGMENT_SIZE);
        }
    }
}

int road_redraw(const uint8_t *tri, size_t size, const RoadRedraw *by, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    *out = NULL;
    *out_size = 0;
    Tri t, made_tri;
    TriParts parts, made_parts;
    if (tri_open(&t, tri, size) != TRI_OK || tri_parts(&t, &parts) != TRI_OK) return exchange_fail(err, "the road is not a TRI"), 0;
    if (!check(&t, by, err)) return 0;

    TrackGenNode *shapes = malloc(TRI_NODE_CAPACITY * sizeof *shapes);
    uint8_t *cut = NULL, *made = NULL, *header = malloc(TRI_HEADER_SIZE), *scenery = malloc((size_t)t.scenery_area * TRI_SCENERY_SIZE);
    uint8_t *terrain = malloc((size_t)TRI_SEGMENT_CAPACITY * TRI_SEGMENT_SIZE);
    size_t made_size = 0;
    int ok = 0;
    if (shapes == NULL || header == NULL || scenery == NULL || terrain == NULL) {
        exchange_fail(err, "out of memory");
        goto done;
    }
    const int n = by->mirror != 0 ? mirrored_nodes(tri, by, shapes) : stretch_nodes(tri, by, shapes, err);
    if (n == 0) goto done;
    const int added = (n - 1) / PER, total = (int)t.segment_count - (by->last - by->first) / PER + added;
    if (total > TRACK_GEN_MAX_SEGMENTS) {
        exchange_fail(err, "the road would have %d segments, more than %d", total, TRACK_GEN_MAX_SEGMENTS);
        goto done;
    }
    if ((cut = template_cut(tri, size, &t, by->first)) == NULL) {
        exchange_fail(err, "out of memory");
        goto done;
    }
    if (!track_generate_nodes_turned(shapes, n, cut, size, &made, &made_size, err)) goto done;
    if (tri_open(&made_tri, made, made_size) != TRI_OK || tri_parts(&made_tri, &made_parts) != TRI_OK) {
        exchange_fail(err, "cannot make the stretch");
        goto done;
    }
    memcpy(header, parts.header, TRI_HEADER_SIZE);
    memset(header + TRI_NODES_OFFSET, 0, (size_t)TRI_NODE_CAPACITY * TRI_NODE_SIZE);
    memset(header + TRI_SPEEDS_OFFSET, 0, 3 * TRI_SEGMENT_CAPACITY);
    const Join j = { tri, parts.terrain, made, made_parts.terrain, added };
    join(&j, &t, by, header, terrain);
    slow_bends(header, by->first / PER, added);
    memcpy(scenery, parts.scenery, (size_t)t.scenery_area * TRI_SCENERY_SIZE);
    move_scenery(scenery, parts.scenery, &t, by, added * PER - (by->last - by->first));
    if (by->mirror != 0) {   /* the road after goes with the mirrored end */
        const int turn = (int)lround(shapes[n - 1].heading) - angle_at(node_at(tri, by->last), AT_HEADING);
        road_reshape_carry(header, terrain, scenery, t.scenery_count, by->last, (int)t.node_count, turn, shapes[n - 1].position);
    }
    parts.header = header;
    parts.scenery = scenery;
    parts.terrain = terrain;
    parts.segment_count = (uint32_t)total;
    const size_t cap = tri_write_size(&parts);
    *out = malloc(cap);
    ok = *out != NULL && tri_write(&parts, *out, cap, out_size) == TRI_OK;
    if (!ok) {
        free(*out);
        *out = NULL;
        exchange_fail(err, "cannot write the road");
    }
done:
    free(shapes), free(cut), free(made), free(header), free(scenery), free(terrain);
    return ok;
}

/* "redraw FIRST LAST [X Z ...]"; 0 when it is not one */
static int parse_line(const char *line, RoadRedraw *r)
{
    int used = 0;
    r->count = 0, r->mirror = 0;
    if (sscanf(line, "mirror %d %d%n", &r->first, &r->last, &used) == 2) {
        const char *at = line + used;
        for (;;) {
            while (*at == ' ' || *at == '\t') ++at;
            const int how = strncmp(at, "lr", 2) == 0 ? ROAD_MIRROR_LEFT_RIGHT : strncmp(at, "fb", 2) == 0 ? ROAD_MIRROR_FRONT_BACK : 0;
            if (how == 0) return *at == '\0' && r->mirror != 0 && r->first >= 0 && r->last > r->first;
            r->mirror |= how, at += 2;
        }
    }
    if (sscanf(line, "redraw %d %d%n", &r->first, &r->last, &used) != 2 || r->first < 0 || r->last <= r->first) return 0;
    const char *at = line + used;
    for (r->count = 0;; ++r->count) {
        while (*at == ' ' || *at == '\t') ++at;
        if (*at == '\0') return 1;
        char *x_end, *z_end;
        const double x = strtod(at, &x_end), z = strtod(x_end, &z_end);
        if (x_end == at || z_end == x_end || r->count == ROAD_REDRAW_POINTS_MAX) return 0;
        r->through[r->count] = (RoadPathPoint){ x, z };
        at = z_end;
    }
}

int road_redraw_parse(const char *text, size_t len, RoadRedrawList *list, ExchangeError *err)
{
    list->count = 0;
    int line = 0;
    for (size_t at = 0; at < len;) {
        ++line;
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        size_t n = end - at;
        if (n > 0 && text[at + n - 1] == '\r') --n;
        char one[1024];
        const size_t start = at;
        at = end + 1;
        if (n == 0 || text[start] == '#') continue;
        if (n >= sizeof one || list->count == ROAD_REDRAWS_MAX) return exchange_fail(err, "line %d: too long, or more than %d stretches", line, ROAD_REDRAWS_MAX), 0;
        memcpy(one, text + start, n);
        one[n] = '\0';
        RoadRedraw *r = &list->redraw[list->count];
        if (!parse_line(one, r)) return exchange_fail(err, "line %d: redraw, the first and last node, and points as x z (metres), %d at most", line, ROAD_REDRAW_POINTS_MAX), 0;
        for (int i = 0; i < list->count; ++i)
            if (r->first < list->redraw[i].last && r->last > list->redraw[i].first) return exchange_fail(err, "line %d: this stretch overlaps another", line), 0;
        ++list->count;
    }
    return 1;
}

size_t road_redraw_format(const RoadRedrawList *list, char *out, size_t cap)
{
    size_t used = 0;
    for (int i = 0; i < list->count; ++i) {
        const RoadRedraw *r = &list->redraw[i];
        if (r->mirror != 0) {
            const int m = snprintf(out + used, cap - used, "mirror %d %d%s%s\n", r->first, r->last, r->mirror & ROAD_MIRROR_LEFT_RIGHT ? " lr" : "",
                                   r->mirror & ROAD_MIRROR_FRONT_BACK ? " fb" : "");
            if (m < 0 || (size_t)m >= cap - used) return 0;
            used += (size_t)m;
            continue;
        }
        int n = snprintf(out + used, cap - used, "redraw %d %d", r->first, r->last);
        for (int k = 0; n >= 0 && (size_t)n < cap - used; ++k) {
            used += (size_t)n;
            n = k < r->count ? snprintf(out + used, cap - used, " %.2f %.2f", r->through[k].x, r->through[k].z) : snprintf(out + used, cap - used, "\n");
            if (k >= r->count) break;
        }
        if (n < 0 || (size_t)n >= cap - used) return 0;
        used += (size_t)n;
    }
    return used;
}

/* a cut's or a repeat's nodes [from, to) */
static void splice_nodes(const RoadSplice *c, int *from, int *to)
{
    *from = c->nodes < 0 ? c->at : c->at - c->nodes;
    *to = *from + abs(c->nodes);
}

int road_redraw_apply(uint8_t **tri, size_t *size, const RoadRedrawList *list, RoadReshapeList *splices, int *added, ExchangeError *err)
{
    for (int e = 0; splices != NULL && e < splices->splice_count; ++e) {
        int from, to;
        splice_nodes(&splices->splice[e], &from, &to);
        for (int i = 0; i < list->count; ++i)
            if (from < list->redraw[i].last && to > list->redraw[i].first)
                return exchange_fail(err, "a stretch drawn anew cannot be cut or repeated"), 0;
    }
    uint8_t *now = NULL;
    size_t now_size = *size;
    int done[ROAD_REDRAWS_MAX] = { 0 };
    for (int step = 0; step < list->count; ++step) {
        int next = -1;
        for (int i = 0; i < list->count; ++i)
            if (!done[i] && (next < 0 || list->redraw[i].first > list->redraw[next].first)) next = i;
        done[next] = 1;
        uint8_t *made = NULL;
        size_t made_size = 0;
        Tri was, is;
        if (!road_redraw(now != NULL ? now : *tri, now_size, &list->redraw[next], &made, &made_size, err) || tri_open(&is, made, made_size) != TRI_OK ||
            tri_open(&was, now != NULL ? now : *tri, now_size) != TRI_OK) {
            free(made), free(now);
            return 0;
        }
        added[next] = (int)is.node_count - (int)was.node_count;
        free(now);
        now = made, now_size = made_size;
    }
    if (now == NULL) return 1;
    for (int e = 0; splices != NULL && e < splices->splice_count; ++e) {
        int from, to, shift = 0;
        splice_nodes(&splices->splice[e], &from, &to);
        for (int i = 0; i < list->count; ++i)
            if (list->redraw[i].last <= from) shift += added[i];
        splices->splice[e].at += shift;
    }
    free(*tri);
    *tri = now, *size = now_size;
    return 1;
}
