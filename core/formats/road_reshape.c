#include "formats/road_reshape.h"
#include "formats/track_gen.h"
#include "formats/tri.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ROW_BASE = 0x18, ROW_SIZE = 66, ROW_POINTS = 11, SIDE_POINTS = 5, ROAD_POINTS = 2 };   /* a row: middle, 5 right, 5 left; of a side, edge and shoulder */
enum { ANGLE_TURN = 0x4000 };

#define PI 3.14159265358979323846
#define SPACING_MIN 4.0
#define SPACING_MAX 10.0
#define TURN_MAX_DEGREES 16.5
#define RADIUS_MIN 20.9
#define ROAD_REACH 0.5       /* of the radius: the road's edge and shoulder, inside a curve */
#define TERRAIN_REACH 0.4    /* of the radius: the terrain past them */
#define TIGHTER_RADIUS 500.0 /* a gentler curve is flat out: its speed does not matter */
#define POINT_UNITS 128.0    /* a row's raw units in a metre */
#define VERGE_PER_METRE 4.0  /* verge bytes a side for a metre of the road's width (track_trace.h) */
enum { VERGE_MIN = 8, VERGE_MAX = 120, VERGE_UNITS = 16 };   /* the generator's narrowest and widest, and a row's raw units in a verge unit */
enum { OBJECT_VERGE_UNITS = 32 };   /* and an object's offset's, which are 1/256 m (track_scenery.c) */
static const char HEADER[] = "first\tat\tlast\tdx\tdz";

static int get_i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static void put_i16(uint8_t *p, int v)
{
    const int c = v < -32768 ? -32768 : v > 32767 ? 32767 : v;
    p[0] = (uint8_t)c;
    p[1] = (uint8_t)((uint16_t)c >> 8);
}
static int32_t get_i32(const uint8_t *p) { return (int32_t)(p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static void put_i32(uint8_t *p, int32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)((uint32_t)v >> (8 * i)); }

/* "<node>\t<nodes>" of a cut or an insert line, added to the list's splices; 0 when it does not read or there is no room */
static int parse_splice(const char *rest, int cut, RoadReshapeList *list)
{
    int at = 0, nodes = 0, used = 0;
    if (list->splice_count == ROAD_SPLICE_MAX || sscanf(rest, "%d\t%d%n", &at, &nodes, &used) != 2 || rest[used] != '\0' || at < 0 || nodes <= 0 ||
        nodes > TRI_NODE_CAPACITY)
        return 0;
    list->splice[list->splice_count++] = (RoadSplice){ at, cut ? -nodes : nodes };
    return 1;
}

static int parse_width(const char *rest, RoadReshapeList *list)
{
    RoadWidth w = { 0, 0, 0 };
    int used = 0;
    if (list->width_count == ROAD_WIDTH_MAX || sscanf(rest, "%d\t%d\t%lf%n", &w.first, &w.last, &w.metres, &used) != 3 || rest[used] != '\0' || w.first < 0 ||
        w.last < w.first || !(w.metres >= 2 && w.metres <= 30))
        return 0;
    list->width[list->width_count++] = w;
    return 1;
}

static int nodes_outside(const RoadWidth *w, int node) { return node < w->first ? w->first - node : node > w->last ? node - w->last : 0; }

/* how far node `node` takes the width set: 1 within its stretch, easing to 0 past ROAD_WIDTH_RAMP nodes; `ring` the nodes of a circuit, whose last is
 * next to its first, 0 on a stage */
static double width_weight(const RoadWidth *w, int node, int ring)
{
    int off = nodes_outside(w, node);
    if (ring > 0) {   /* the shorter way round */
        const int back = nodes_outside(w, node - ring), on = nodes_outside(w, node + ring);
        off = off < back ? off : back;
        off = off < on ? off : on;
    }
    if (off > ROAD_WIDTH_RAMP) return 0;
    const double t = 1 - (double)off / (ROAD_WIDTH_RAMP + 1);
    return t * t * t * (10 - 15 * t + 6 * t * t);
}

int road_reshape_parse(const char *text, size_t len, RoadReshapeList *list, ExchangeError *err)
{
    list->count = 0;
    list->splice_count = 0;
    list->width_count = 0;
    int headed = 0, line = 0;
    for (size_t at = 0; at < len;) {
        ++line;
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        size_t n = end - at;
        if (n > 0 && text[at + n - 1] == '\r') --n;
        char one[160];
        if (n >= sizeof one) { exchange_fail(err, "%s line %d: too long", KIT_RESHAPE_FILE, line); return 0; }
        memcpy(one, text + at, n);
        one[n] = '\0';
        at = end + 1;
        if (n == 0 || one[0] == '#') continue;
        if (!headed) {
            if (strcmp(one, HEADER) != 0) { exchange_fail(err, "%s line %d: the columns are first, at, last, dx, dz", KIT_RESHAPE_FILE, line); return 0; }
            headed = 1;
            continue;
        }
        if (strncmp(one, "width\t", 6) == 0) {
            if (!parse_width(one + 6, list)) {
                exchange_fail(err, "%s line %d: width, first and last node and metres (2 to 30), %d at most", KIT_RESHAPE_FILE, line, ROAD_WIDTH_MAX);
                return 0;
            }
            continue;
        }
        const int cut = strncmp(one, "cut\t", 4) == 0;
        if (cut || strncmp(one, "insert\t", 7) == 0) {
            if (!parse_splice(one + (cut ? 4 : 7), cut, list)) {
                exchange_fail(err, "%s line %d: %s, a node and a number of nodes, %d at most", KIT_RESHAPE_FILE, line, cut ? "cut" : "insert", ROAD_SPLICE_MAX);
                return 0;
            }
            continue;
        }
        if (list->count == ROAD_RESHAPE_MAX) { exchange_fail(err, "%s line %d: %d edits at most", KIT_RESHAPE_FILE, line, ROAD_RESHAPE_MAX); return 0; }
        RoadReshape *e = &list->edit[list->count];
        int used = 0, more = 0;
        e->dy = e->bank = e->width = 0;
        int ok = sscanf(one, "%d\t%d\t%d\t%lf\t%lf%n", &e->first, &e->at, &e->last, &e->dx, &e->dz, &used) == 5;
        if (ok && (size_t)used != n) ok = sscanf(one + used, "\t%lf\t%lf\t%lf%n", &e->dy, &e->bank, &e->width, &more) == 3 && (size_t)(used + more) == n;
        if (!ok) {
            exchange_fail(err, "%s line %d: first, at, last (nodes), dx, dz (metres), and then, or not, height (m), bank (degrees), width (m)", KIT_RESHAPE_FILE, line);
            return 0;
        }
        ++list->count;
    }
    return 1;
}

size_t road_reshape_format(const RoadReshapeList *list, char *out, size_t cap)
{
    int used = snprintf(out, cap, "%s\n", HEADER);
    size_t at = 0;
    for (int i = 0; used >= 0 && (size_t)used < cap - at; ++i) {
        at += (size_t)used;
        if (i == list->count + list->width_count + list->splice_count) return at;
        if (i < list->count) {
            const RoadReshape *e = &list->edit[i];
            char more[96] = "";
            if (e->dy != 0 || e->bank != 0 || e->width != 0) snprintf(more, sizeof more, "\t%.9g\t%.9g\t%.9g", e->dy, e->bank, e->width);
            used = snprintf(out + at, cap - at, "%d\t%d\t%d\t%.9g\t%.9g%s\n", e->first, e->at, e->last, e->dx, e->dz, more);
        } else if (i < list->count + list->width_count) {
            const RoadWidth *w = &list->width[i - list->count];
            used = snprintf(out + at, cap - at, "width\t%d\t%d\t%.9g\n", w->first, w->last, w->metres);
        } else {
            const RoadSplice *c = &list->splice[i - list->count - list->width_count];
            used = snprintf(out + at, cap - at, "%s\t%d\t%d\n", c->nodes < 0 ? "cut" : "insert", c->at, abs(c->nodes));
        }
    }
    return 0;
}

double road_reshape_weight(const RoadReshape *edit, int node)
{
    if (node <= edit->first || node >= edit->last) return 0;
    const double t = node <= edit->at ? (double)(node - edit->first) / (edit->at - edit->first) : (double)(edit->last - node) / (edit->last - edit->at);
    return t * t * t * (10 - 15 * t + 6 * t * t);
}

int road_reshape_built_index(const RoadReshapeList *list, int node)
{
    int by = 0;
    for (int i = 0; i < list->splice_count; ++i) {
        const RoadSplice *c = &list->splice[i];
        if (c->nodes < 0 && node >= c->at && node < c->at - c->nodes) return -1;
        if (node >= c->at) by += c->nodes;
    }
    return node + by;
}

/* A node before and after: its place in metres, its heading in 14-bit units. */
typedef struct {
    double x[2], z[2];   /* [0] the input's, [1] the result's */
    int heading[2];
    int turned;          /* heading[1] - heading[0], 14-bit, -0x2000..0x2000 */
    int moved;
    double banked;       /* radians more bank, the right side down */
    int wider;           /* verge units more a side */
} Node;

static double radians(int angle) { return (double)angle / ANGLE_TURN * 2 * PI; }

static int wrapped(int angle)
{
    angle &= ANGLE_TURN - 1;
    return angle > ANGLE_TURN / 2 ? angle - ANGLE_TURN : angle;
}

static double spacing(const Node *a, int which) { return hypot(a[1].x[which] - a[0].x[which], a[1].z[which] - a[0].z[which]); }

/* The radius of the curve at node i (the sharper of the turns into and out of it), INFINITY on a straight; *turn that turn in radians, + to the right. */
static double radius_at(const Node *n, int i, int count, int which, double *turn)
{
    double radius = INFINITY;
    if (turn != NULL) *turn = 0;
    for (int at = i - 1; at <= i; ++at) {
        if (at < 0 || at + 1 > count) continue;
        const double t = radians(wrapped(n[at + 1].heading[which] - n[at].heading[which]));
        if (t == 0) continue;
        const double r = spacing(&n[at], which) / fabs(t);
        if (r < radius) {
            radius = r;
            if (turn != NULL) *turn = t;
        }
    }
    return radius;
}

/* how far across the road (metres) the side's points 0..points-1 reach, the farthest of them, at heading `heading` */
static double reach(const uint8_t *row, int side, int points, int heading)
{
    const double c = cos(radians(heading)), s = sin(radians(heading));
    double across = 0, far = 0;
    for (int p = 0; p < points; ++p) {
        const uint8_t *point = row + 6 * (1 + SIDE_POINTS * side + p);
        across += (get_i16(point) * c - get_i16(point + 4) * s) / POINT_UNITS;
        if (fabs(across) > far) far = fabs(across);
    }
    return far;
}

static void rotate(uint8_t *x, uint8_t *z, int angle)
{
    const double c = cos(radians(angle)), s = sin(radians(angle));
    const int vx = get_i16(x), vz = get_i16(z);
    put_i16(x, (int)lround(vx * c + vz * s));
    put_i16(z, (int)lround(vz * c - vx * s));
}

/* the terrain past the shoulder of one side held within `cap` metres across; no point is pulled back past the one before it */
static void hold_side(uint8_t *row, int side, int heading, double cap)
{
    const double c = cos(radians(heading)), s = sin(radians(heading));
    double across = 0;
    for (int p = 0; p < SIDE_POINTS; ++p) {
        uint8_t *point = row + 6 * (1 + SIDE_POINTS * side + p);
        const double x = get_i16(point) / POINT_UNITS, z = get_i16(point + 4) / POINT_UNITS;
        double lateral = x * c - z * s;
        const double along = x * s + z * c;
        if (p >= ROAD_POINTS && fabs(across + lateral) > cap) {
            double held = across + lateral < 0 ? -cap : cap;
            if (fabs(held) < fabs(across)) held = across;
            lateral = held - across;
            put_i16(point, (int)lround((lateral * c + along * s) * POINT_UNITS));
            put_i16(point + 4, (int)lround((along * c - lateral * s) * POINT_UNITS));
        }
        across += lateral;
    }
}

static int edit_ok(const RoadReshape *e, int count)
{
    return e->first >= 0 && e->at >= e->first + 2 && e->last >= e->at + 2 && e->last < count && isfinite(e->dx) && isfinite(e->dz) &&
           fabs(e->dx) <= 10000 && fabs(e->dz) <= 10000 && isfinite(e->dy) && isfinite(e->bank) && isfinite(e->width) && fabs(e->dy) <= 10000 &&
           fabs(e->bank) <= 360 && fabs(e->width) <= 1000;
}

/* why node `node` is past a limit, for the caller to say by its own names; 0, the caller's answer */
static int refused(RoadReshapeReport *report, int node, const char *plain)
{
    report->refused_node = node;
    report->refused = plain;
    return 0;
}

/* 1 when the height, bank and width of the changed nodes are within the generator's limits, or no worse than the input's */
static int profile_within(const Node *n, int count, const uint8_t *was, const uint8_t *now, RoadReshapeReport *report, ExchangeError *err)
{
    const double steepest = atan(TRACK_GEN_GRADE_MAX_PERCENT / 100.0) / (2 * PI) * ANGLE_TURN, banked = TRACK_GEN_BANK_MAX_DEGREES / 360 * ANGLE_TURN;
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved) continue;
        const uint8_t *a = was + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, *b = now + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        const int slope = abs(wrapped(get_i16(b + 0x14))), slant = abs(wrapped(get_i16(b + 0x16)));
        if (slope > steepest && slope > abs(wrapped(get_i16(a + 0x14))) + 1) {
            exchange_fail(err, "reshape.tsv: node %d would climb or fall more than %g%%", i, (double)TRACK_GEN_GRADE_MAX_PERCENT);
            return refused(report, i, "the road would climb or fall too steeply here");
        }
        if (slant > banked && slant > abs(wrapped(get_i16(a + 0x16))) + 1) {
            exchange_fail(err, "reshape.tsv: node %d: the bank would be over %g degrees", i, (double)TRACK_GEN_BANK_MAX_DEGREES);
            return refused(report, i, "the road would tilt too much here");
        }
        for (int side = 0; side < 2; ++side) {
            const int verge = a[side] + n[i].wider;
            if (n[i].wider > 0 && (verge > VERGE_MAX || a[2 + side] + n[i].wider > 255)) {
                exchange_fail(err, "reshape.tsv: node %d: the road would be too wide", i);
                return refused(report, i, "the road would be too wide here");
            }
            if (n[i].wider < 0 && verge < VERGE_MIN) {
                exchange_fail(err, "reshape.tsv: node %d: the road would be too narrow", i);
                return refused(report, i, "the road would be too narrow here");
            }
        }
    }
    return 1;
}

static uint8_t *row_at(uint8_t *rows, int i) { return rows + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (i % TRI_NODES_PER_SEGMENT); }

/* each side's road edge `wider` verge units further out, along the node's own right; the points past it, deltas, go with it */
static void widen_rows(uint8_t *rows, const uint8_t *tri, const Node *n, int count)
{
    for (int i = 0; i < count; ++i) {
        if (n[i].wider == 0) continue;
        const uint8_t *node = tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        double r[3] = { get_i16(node + 0x1c), get_i16(node + 0x1e), get_i16(node + 0x20) };
        const double length = sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
        if (length == 0) continue;
        for (int side = 0; side < 2; ++side) {
            uint8_t *edge = row_at(rows, i) + 6 * (1 + SIDE_POINTS * side);
            const double by = (side == 0 ? 1 : -1) * VERGE_UNITS * n[i].wider / length;
            for (int k = 0; k < 3; ++k) put_i16(edge + 2 * k, get_i16(edge + 2 * k) + (int)lround(by * r[k]));
        }
    }
}

/* a point `across` to the right and `up` of the road's middle, tilted by `banked` radians about the road, at heading `heading` */
static void tilt(uint8_t *point, int heading, double banked)
{
    const double c = cos(radians(heading)), s = sin(radians(heading));
    const double x = get_i16(point), y = get_i16(point + 2), z = get_i16(point + 4);
    const double across = x * c - z * s, along = x * s + z * c;
    const double out = across * cos(banked) + y * sin(banked), up = y * cos(banked) - across * sin(banked);
    put_i16(point, (int)lround(out * c + along * s));
    put_i16(point + 2, (int)lround(up));
    put_i16(point + 4, (int)lround(along * c - out * s));
}

static void bank_rows(uint8_t *rows, const Node *n, int count)
{
    for (int i = 0; i < count; ++i) {
        if (n[i].banked == 0) continue;
        uint8_t *row = row_at(rows, i);
        for (int p = 0; p < 1 + 2 * SIDE_POINTS; ++p) tilt(row + 6 * p, n[i].heading[1], n[i].banked);
    }
}

/* An object beside a changed node: out with the road's edge when it stood past it, and on the tilted ground */
static void place_beside(uint8_t *s, const Node *node, const uint8_t *was)
{
    const double c = cos(radians(node->heading[1])), sn = sin(radians(node->heading[1]));
    double x = get_i16(s + 10), z = get_i16(s + 14);
    double across = x * c - z * sn;
    const double along = x * sn + z * c;
    if (node->wider != 0 && fabs(across) > OBJECT_VERGE_UNITS * was[across > 0]) {   /* the left verge byte, the right one */
        across += (across > 0 ? 1 : -1) * OBJECT_VERGE_UNITS * node->wider;
        put_i16(s + 10, (int)lround(across * c + along * sn));
        put_i16(s + 14, (int)lround(along * c - across * sn));
    }
    if (node->banked != 0) put_i16(s + 12, get_i16(s + 12) - (int)lround(across * sin(node->banked)));
}

/* 1 when the moved parts of the road are within the limits, or no worse than the input's */
static int within_limits(const Node *n, int count, const uint8_t *rows, const uint8_t *made, RoadReshapeReport *report, ExchangeError *err)
{
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved && !n[i + 1].moved) continue;
        const double apart = spacing(&n[i], 1), before = spacing(&n[i], 0);
        if ((apart < SPACING_MIN && apart < before - 0.001) || (apart > SPACING_MAX && apart > before + 0.001)) {
            exchange_fail(err, "reshape.tsv: node %d to the next would be %.1f m apart (%g to %g)", i, apart, SPACING_MIN, SPACING_MAX);
            return refused(report, i, "the road would be squeezed or stretched too much here");
        }
        const double turn = fabs(wrapped(n[i + 1].heading[1] - n[i].heading[1]) * 360.0 / ANGLE_TURN);
        const double was = fabs(wrapped(n[i + 1].heading[0] - n[i].heading[0]) * 360.0 / ANGLE_TURN);
        if (turn > TURN_MAX_DEGREES && turn > was + 0.1) {
            exchange_fail(err, "reshape.tsv: node %d would turn %.1f degrees to the next (%g at most)", i, turn, TURN_MAX_DEGREES);
            return refused(report, i, "the road would bend too sharply here");
        }
    }
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved) continue;
        const double radius = radius_at(n, i, count, 1, NULL), was = radius_at(n, i, count, 0, NULL);
        if (radius < RADIUS_MIN && radius < was - 0.1) {
            exchange_fail(err, "reshape.tsv: node %d would be on a curve of %.0f m radius (%g at least)", i, radius, RADIUS_MIN);
            return refused(report, i, "the road would bend too sharply here");
        }
        const uint8_t *row = rows + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (i % TRI_NODES_PER_SEGMENT);
        for (int side = 0; side < 2; ++side) {
            const uint8_t *widened = made + (row - rows);
            const double share = reach(widened, side, ROAD_POINTS, n[i].heading[0]) / radius, shared = reach(row, side, ROAD_POINTS, n[i].heading[0]) / was;
            if (share > ROAD_REACH && share > shared + 0.01) {
                exchange_fail(err, "reshape.tsv: node %d: the road's shoulder would reach past half the curve's radius (%.0f m)", i, radius);
                return refused(report, i, "the road would bend too sharply here for its width");
            }
        }
    }
    return 1;
}

/* the rows of the moved nodes turned with the road, the terrain inside a curve held */
static void turn_rows(uint8_t *rows, const Node *n, int count)
{
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved) continue;
        uint8_t *row = rows + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (i % TRI_NODES_PER_SEGMENT);
        double turn = 0;
        const double radius = radius_at(n, i, count, 1, &turn), was = radius_at(n, i, count, 0, NULL);
        const int inner = turn > 0 ? 0 : 1;
        const double own = reach(row, inner, SIDE_POINTS, n[i].heading[0]) / was;   /* 0 on an input straight */
        for (int point = 0; point < ROW_POINTS; ++point)
            if (n[i].turned != 0) rotate(row + 6 * point, row + 6 * point + 4, n[i].turned);
        if (radius < INFINITY) hold_side(row, inner, n[i].heading[1], radius * (own > TERRAIN_REACH ? own : TERRAIN_REACH));
    }
}

double road_curve_pace(double radius)
{
    static const double at[][2] = { { RADIUS_MIN, 30 }, { 50, 36 }, { 100, 42 }, { 150, 45 }, { 250, 48 }, { TIGHTER_RADIUS, 57 } };
    enum { POINTS = sizeof at / sizeof at[0] };
    if (radius >= TIGHTER_RADIUS) return INFINITY;
    if (radius <= at[0][0]) return at[0][1];
    for (int i = 1; i < POINTS; ++i)
        if (radius < at[i][0]) return at[i - 1][1] + (at[i][1] - at[i - 1][1]) * (radius - at[i - 1][0]) / (at[i][0] - at[i - 1][0]);
    return at[POINTS - 1][1];
}

/* the radius of the curve at node i when the edit closed it, INFINITY otherwise */
static double closed_radius(const Node *n, int i, int count)
{
    const double radius = radius_at(n, i, count, 1, NULL);
    return radius < TIGHTER_RADIUS && radius < 0.9 * radius_at(n, i, count, 0, NULL) ? radius : INFINITY;
}

/* the segments on closed curves take the curve's pace, those with a speed set by hand keep it */
static void slow_curves(uint8_t *speeds, const Node *n, int count, const uint8_t *base_speeds, RoadReshapeReport *report)
{
    for (int first = 0; first < count; first += TRI_NODES_PER_SEGMENT) {
        const int segment = first / TRI_NODES_PER_SEGMENT;
        double radius = INFINITY;
        int node = -1;
        for (int i = first; i < first + TRI_NODES_PER_SEGMENT && i < count; ++i) {
            const double r = closed_radius(n, i, count);
            if (r >= radius) continue;
            radius = r;
            if (node < 0) node = i;
        }
        if (node < 0) continue;
        const int pace = (int)lround(road_curve_pace(radius)), old = speeds[3 * segment];
        if (pace >= old) continue;
        if (base_speeds != NULL && base_speeds[3 * segment] != old) {
            if (report->kept_node < 0) report->kept_node = node;
            continue;
        }
        speeds[3 * segment] = (uint8_t)pace;
        ++report->slowed;
    }
}

int road_reshape_apply(uint8_t *tri, size_t size, const RoadReshapeList *list, const uint8_t *base_speeds, RoadReshapeReport *report, ExchangeError *err)
{
    report->moved = 0;
    report->tighter_node = -1;
    report->slowed = 0;
    report->kept_node = -1;
    report->refused_node = -1;
    report->refused = NULL;
    if (list->count == 0 && list->width_count == 0) return 1;
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) { exchange_fail(err, "reshape.tsv: the road is not a TRI"); return 0; }
    const int count = (int)t.node_count;   /* and the closing node, count, which never moves */
    for (int e = 0; e < list->count; ++e)
        if (!edit_ok(&list->edit[e], count)) {
            exchange_fail(err, "reshape.tsv edit %d: nodes first < at < last, 2 apart at least, within 0 to %d", e + 1, count - 1);
            return 0;
        }
    for (int e = 0; e < list->width_count; ++e)
        if (list->width[e].last >= count) {
            exchange_fail(err, "reshape.tsv width %d: nodes within 0 to %d", e + 1, count - 1);
            return 0;
        }
    Node *n = calloc((size_t)count + 1, sizeof *n);
    uint8_t *made = malloc(size);
    if (n == NULL || made == NULL) {
        free(n);
        free(made);
        exchange_fail(err, "out of memory");
        return 0;
    }
    memcpy(made, tri, size);
    const int ring = tri_is_circuit(&t) ? count : 0;
    for (int i = 0; i <= count; ++i) {
        const uint8_t *node = tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        double dx = 0, dz = 0, dy = 0, bank = 0, width = 0;
        for (int e = 0; e < list->count; ++e) {
            const double w = road_reshape_weight(&list->edit[e], i);
            dx += w * list->edit[e].dx, dz += w * list->edit[e].dz;
            dy += w * list->edit[e].dy, bank += w * list->edit[e].bank, width += w * list->edit[e].width;
        }
        double set = 0;   /* the widths typed, over the base road's own; the edits' widenings are added after */
        for (int e = 0; i < count && e < list->width_count; ++e) {
            const double w = width_weight(&list->width[e], i, ring);
            set += w * (list->width[e].metres - (node[0] + node[1]) / 8.0 - set);
        }
        width += set;
        const int32_t x = get_i32(node + 8), z = get_i32(node + 16);
        const int32_t by_x = (int32_t)lround(dx * 65536), by_z = (int32_t)lround(dz * 65536);
        const int32_t by_y = (int32_t)lround(dy * 65536);
        const int banked = (int)lround(bank / 360 * ANGLE_TURN);
        n[i].banked = i < count ? radians(banked) : 0;
        n[i].wider = i < count ? (int)lround(width * VERGE_PER_METRE) : 0;
        n[i].moved = i < count && (by_x != 0 || by_z != 0 || by_y != 0 || banked != 0 || n[i].wider != 0);
        n[i].x[0] = x / 65536.0, n[i].z[0] = z / 65536.0;
        n[i].x[1] = (x + (double)by_x) / 65536.0, n[i].z[1] = (z + (double)by_z) / 65536.0;
        n[i].heading[0] = n[i].heading[1] = get_i16(node + 0x18) & (ANGLE_TURN - 1);
        if (n[i].moved) {
            uint8_t *to = made + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
            put_i32(to + 8, x + by_x);
            put_i32(to + 12, get_i32(node + 12) + by_y);
            put_i32(to + 16, z + by_z);
            if (banked != 0) {   /* the bank, and the road's right (0x1c, 0x1e its fall, 0x20) */
                const double length = sqrt((double)get_i16(node + 0x1c) * get_i16(node + 0x1c) + (double)get_i16(node + 0x1e) * get_i16(node + 0x1e) +
                                           (double)get_i16(node + 0x20) * get_i16(node + 0x20));
                if (length > 0) {
                    const double was = asin(-get_i16(node + 0x1e) / length), now = was + radians(banked), by = cos(now) / cos(was);
                    put_i16(to + 0x1c, (int)lround(get_i16(node + 0x1c) * by));
                    put_i16(to + 0x1e, -(int)lround(sin(now) * length));
                    put_i16(to + 0x20, (int)lround(get_i16(node + 0x20) * by));
                }
                put_i16(to + 0x16, (get_i16(node + 0x16) + banked) & (ANGLE_TURN - 1));
            }
            if (n[i].wider != 0)
                for (int k = 0; k < 4; ++k) {
                    const int v = node[k] + n[i].wider;
                    to[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
                }
            ++report->moved;
        }
    }
    /* each moved node turns as the line through its two neighbours does; its climb follows the new length */
    for (int i = 1; i < count; ++i) {
        if (!n[i].moved) continue;
        uint8_t *node = made + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        const double was_x = n[i + 1].x[0] - n[i - 1].x[0], was_z = n[i + 1].z[0] - n[i - 1].z[0];
        const double now_x = n[i + 1].x[1] - n[i - 1].x[1], now_z = n[i + 1].z[1] - n[i - 1].z[1];
        const double by = atan2(now_x, now_z) - atan2(was_x, was_z);
        n[i].turned = wrapped((int)lround(atan2(sin(by), cos(by)) / (2 * PI) * ANGLE_TURN));
        n[i].heading[1] = (n[i].heading[0] + n[i].turned) & (ANGLE_TURN - 1);
        const uint8_t *from = tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        const double was_climb = (get_i32(from + TRI_NODE_SIZE + 12) - (double)get_i32(from - TRI_NODE_SIZE + 12)) / 65536.0;
        const double now_climb = (get_i32(node + TRI_NODE_SIZE + 12) - (double)get_i32(node - TRI_NODE_SIZE + 12)) / 65536.0;
        const int pitch = (int)lround((atan2(now_climb, hypot(now_x, now_z)) - atan2(was_climb, hypot(was_x, was_z))) / (2 * PI) * ANGLE_TURN);
        if (pitch != 0) put_i16(node + 0x14, (get_i16(node + 0x14) + pitch) & (ANGLE_TURN - 1));
        if (n[i].turned != 0) {
            put_i16(node + 0x18, n[i].heading[1]);
            rotate(node + 0x1c, node + 0x20, n[i].turned);   /* (z_orientation, x_orientation) is the road's right in world x, z */
        }
    }
    const uint8_t *rows = tri + t.terrain_offset;
    widen_rows(made + t.terrain_offset, tri, n, count);
    const int ok = profile_within(n, count, tri, made, report, err) && within_limits(n, count, rows, made + t.terrain_offset, report, err);
    if (ok) {
        for (int i = 0; i < count; ++i) {
            if (!n[i].moved || report->tighter_node >= 0) continue;
            if (closed_radius(n, i, count) < INFINITY) report->tighter_node = i;
        }
        slow_curves(made + TRI_SPEEDS_OFFSET, n, count, base_speeds, report);
        turn_rows(made + t.terrain_offset, n, count);
        bank_rows(made + t.terrain_offset, n, count);
        for (uint32_t i = 0; i < t.scenery_count; ++i) {
            uint8_t *s = made + t.scenery_offset + (size_t)i * TRI_SCENERY_SIZE;
            const int32_t node = get_i32(s);
            if (node < 0 || node >= count) continue;
            if (n[node].turned != 0) rotate(s + 10, s + 14, n[node].turned);
            place_beside(s, &n[node], tri + TRI_NODES_OFFSET + (size_t)node * TRI_NODE_SIZE);
        }
        memcpy(tri, made, size);
    } else {
        report->moved = 0;
    }
    free(made);
    free(n);
    return ok;
}

/* A rigid move of the road: turned by `turn` (14-bit) about the world's origin, then shifted (16.16 units). */
typedef struct {
    int turn;
    double x, y, z;
} Move;

static void turned_about(int turn, double *x, double *z)
{
    const double c = cos(radians(turn)), s = sin(radians(turn)), vx = *x, vz = *z;
    *x = vx * c + vz * s;
    *z = vz * c - vx * s;
}

/* the move that takes node `from` onto node `to`'s place and heading; `to` == `count`, the road's end, is one more step on from the last node: the closing
 * node is not read, the CD's stages leave it all zeros */
static Move onto(const uint8_t *tri, int from, int to, int count)
{
    const int real = to < count ? to : count - 1;
    const uint8_t *a = tri + TRI_NODES_OFFSET + (size_t)from * TRI_NODE_SIZE, *b = tri + TRI_NODES_OFFSET + (size_t)real * TRI_NODE_SIZE;
    const uint8_t *before = real < to ? b - TRI_NODE_SIZE : b;
    double target[3];
    for (int k = 0; k < 3; ++k) target[k] = get_i32(b + 8 + 4 * k) + ((double)get_i32(b + 8 + 4 * k) - get_i32(before + 8 + 4 * k));
    const int turn = wrapped(get_i16(b + 0x18) - get_i16(a + 0x18));
    double x = get_i32(a + 8), z = get_i32(a + 16);
    turned_about(turn, &x, &z);
    return (Move){ turn, target[0] - x, target[1] - get_i32(a + 12), target[2] - z };
}

/* `outer` after `inner` */
static Move composed(Move outer, Move inner)
{
    double x = inner.x, z = inner.z;
    turned_about(outer.turn, &x, &z);
    return (Move){ wrapped(outer.turn + inner.turn), x + outer.x, inner.y + outer.y, z + outer.z };
}

/* the spliced road being written: its nodes, speeds and terrain, from the input's */
typedef struct {
    const uint8_t *tri, *terrain_in;
    uint8_t *header, *terrain;
    int count;   /* the input's nodes, and its closing node */
} Splicing;

static void move_node(uint8_t *node, Move move)
{
    double x = get_i32(node + 8), z = get_i32(node + 16);
    turned_about(move.turn, &x, &z);
    put_i32(node + 8, (int32_t)llround(x + move.x));
    put_i32(node + 12, (int32_t)llround(get_i32(node + 12) + move.y));
    put_i32(node + 16, (int32_t)llround(z + move.z));
    if (move.turn != 0) {
        put_i16(node + 0x18, (get_i16(node + 0x18) + move.turn) & (ANGLE_TURN - 1));
        rotate(node + 0x1c, node + 0x20, move.turn);
    }
}

/* the terrain row of node `j`, turned */
static void turn_row(uint8_t *terrain, int j, int turn)
{
    uint8_t *row = terrain + (size_t)(j / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (j % TRI_NODES_PER_SEGMENT);
    for (int p = 0; p < ROW_POINTS; ++p) rotate(row + 6 * p, row + 6 * p + 4, turn);
}

/* the input's node `i`, moved, as node `j`: with the node that starts a segment go the segment's chunk and speeds, each row turned with its node */
static void put_node(const Splicing *s, int i, int j, Move move)
{
    uint8_t *node = s->header + TRI_NODES_OFFSET + (size_t)j * TRI_NODE_SIZE;
    memcpy(node, s->tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, TRI_NODE_SIZE);
    static const uint8_t zeros[TRI_NODE_SIZE];
    if (i == s->count && memcmp(node, zeros, sizeof zeros) == 0) return;   /* an empty closing node stays empty */
    move_node(node, move);
    if (i == s->count) return;
    uint8_t *chunk = s->terrain + (size_t)(j / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE;
    if (j % TRI_NODES_PER_SEGMENT == 0) {
        memcpy(chunk, s->terrain_in + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE, TRI_SEGMENT_SIZE);
        memcpy(s->header + TRI_SPEEDS_OFFSET + 3 * (size_t)(j / TRI_NODES_PER_SEGMENT), s->tri + TRI_SPEEDS_OFFSET + 3 * (size_t)(i / TRI_NODES_PER_SEGMENT), 3);
    }
    if (move.turn != 0) turn_row(s->terrain, j, move.turn);
}

/* 1 when every splice is whole segments within the road, none over another, and the road left keeps a track's length */
static int splices_ok(const RoadReshapeList *list, int count, ExchangeError *err)
{
    int nodes = count;
    for (int i = 0; i < list->splice_count; ++i) {
        const RoadSplice *c = &list->splice[i];
        const int n = abs(c->nodes), low = c->nodes < 0 ? c->at : c->at - n;
        if (n == 0 || n % TRI_NODES_PER_SEGMENT != 0 || c->at % TRI_NODES_PER_SEGMENT != 0)
            return exchange_fail(err, "reshape.tsv: node %d, %d nodes: cuts and inserts are whole segments, multiples of 4", c->at, n), 0;
        if (c->nodes < 0 && c->at < TRI_NODES_PER_SEGMENT) return exchange_fail(err, "reshape.tsv: the first segment cannot be cut"), 0;
        if (c->at > count || (c->nodes < 0 && c->at + n > count)) return exchange_fail(err, "reshape.tsv: node %d: the road ends at node %d", c->at, count), 0;
        if (low < 0) return exchange_fail(err, "reshape.tsv: there are no %d nodes to repeat before node %d", n, c->at), 0;
        for (int e = 0; e < i; ++e) {
            const RoadSplice *o = &list->splice[e];
            const int other = o->nodes < 0 ? o->at : o->at - o->nodes;
            if (c->nodes > 0 && o->at == c->at && o->nodes == c->nodes) continue;   /* the same stretch repeated again: one more copy */
            if (low < other + abs(o->nodes) && other < low + n) return exchange_fail(err, "reshape.tsv: the stretches at nodes %d and %d overlap", o->at, c->at), 0;
        }
        nodes += c->nodes;
    }
    const int segments = nodes / TRI_NODES_PER_SEGMENT;
    if (segments < TRACK_GEN_MIN_SEGMENTS || segments > TRACK_GEN_MAX_SEGMENTS)
        return exchange_fail(err, "reshape.tsv: the road would have %d segments (%d to %d)", segments, TRACK_GEN_MIN_SEGMENTS, TRACK_GEN_MAX_SEGMENTS), 0;
    return 1;
}

/* where the copy an insert splice makes went: its first node, and the turn it got */
typedef struct {
    int first, turn;
} Copy;

/* the nodes of the spliced road in order; moved_to[i] and turned[i] say where the input's node i went (-1: cut), copy[e] where splice e's copy went.
 * The new road's node count. */
static int walk(const Splicing *s, const RoadReshapeList *list, int *moved_to, int *turned, Copy *copy)
{
    Move move = { 0, 0, 0, 0 };
    int j = 0;
    for (int i = 0; i <= s->count; ++i) {
        for (int e = 0; e < list->splice_count; ++e) {   /* a copy goes in before a cut at the same node */
            const RoadSplice *c = &list->splice[e];
            if (c->at != i || c->nodes < 0) continue;
            move = composed(move, onto(s->tri, i - c->nodes, i, s->count));
            copy[e] = (Copy){ j, move.turn };
            for (int from = i - c->nodes; from < i; ++from) put_node(s, from, j++, move);
        }
        int cut = 0;
        for (int e = 0; e < list->splice_count; ++e)
            if (list->splice[e].at == i && list->splice[e].nodes < 0) cut = -list->splice[e].nodes;
        if (cut > 0) {
            move = composed(move, onto(s->tri, i + cut, i, s->count));
            for (int gone = i; gone < i + cut; ++gone) moved_to[gone] = -1;
            i += cut - 1;
            continue;
        }
        moved_to[i] = j;
        turned[i] = move.turn;
        put_node(s, i, j++, move);
    }
    return j - 1;
}

/* the first splice from `from` on that repeats node `node`, -1 none (a stretch repeated twice has two) */
static int repeating(const RoadReshapeList *list, int32_t node, int from)
{
    for (int e = from; e < list->splice_count; ++e) {
        const RoadSplice *c = &list->splice[e];
        if (c->nodes > 0 && node >= c->at - c->nodes && node < c->at) return e;
    }
    return -1;
}

void road_reshape_carry(uint8_t *header, uint8_t *terrain, uint8_t *scenery, uint32_t records, int from, int count, int turn, const int32_t to[3])
{
    const uint8_t *pivot = header + TRI_NODES_OFFSET + (size_t)from * TRI_NODE_SIZE;
    double x = get_i32(pivot + 8), z = get_i32(pivot + 16);
    turned_about(turn, &x, &z);
    const Move move = { wrapped(turn), to[0] - x, (double)to[1] - get_i32(pivot + 12), to[2] - z };
    for (int i = from; i <= count; ++i) {
        uint8_t *node = header + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        static const uint8_t zeros[TRI_NODE_SIZE];
        if (i == count && memcmp(node, zeros, sizeof zeros) == 0) break;   /* an empty closing node stays empty */
        move_node(node, move);
        if (i < count && move.turn != 0) turn_row(terrain, i, move.turn);
    }
    for (uint32_t k = 0; k < records && move.turn != 0; ++k) {
        uint8_t *record = scenery + (size_t)k * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(record);
        if (node >= from && node <= count) rotate(record + 10, record + 14, move.turn);
    }
}

/* a record at node `node`, turned with its node, put where its node's order is among the `kept` ones (the CD's records are in node order) */
static void put_record(uint8_t *out, size_t kept, const uint8_t *record, int node, int turn)
{
    uint8_t r[TRI_SCENERY_SIZE];
    memcpy(r, record, sizeof r);
    put_i32(r, node);
    if (turn != 0) rotate(r + 10, r + 14, turn);
    size_t at = kept;
    while (at > 0 && get_i32(out + (at - 1) * TRI_SCENERY_SIZE) > node) --at;
    memmove(out + (at + 1) * TRI_SCENERY_SIZE, out + at * TRI_SCENERY_SIZE, (kept - at) * TRI_SCENERY_SIZE);
    memcpy(out + at * TRI_SCENERY_SIZE, r, sizeof r);
}

/* the scenery records of the nodes that stay, at their new index, and of the repeated ones in their copy too while there is room, the -1 after
 * them. `in` and `out` hold TRI_SCENERY_MAX records, `out` a copy of `in` on the way in. */
static void splice_scenery(uint8_t *out, const uint8_t *in, uint32_t records, int count, const RoadReshapeList *list, const int *moved_to, const int *turned,
                           const Copy *copy)
{
    size_t kept = 0;
    for (uint32_t i = 0; i < records; ++i) {
        const uint8_t *r = in + (size_t)i * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(r);
        if (node < 0 || node > count) memcpy(out + kept++ * TRI_SCENERY_SIZE, r, TRI_SCENERY_SIZE);
        else if (moved_to[node] >= 0) put_record(out, kept++, r, moved_to[node], turned[node]);
    }
    for (uint32_t i = 0; i < records && kept < TRI_SCENERY_MAX; ++i) {
        const uint8_t *r = in + (size_t)i * TRI_SCENERY_SIZE;
        const int32_t node = get_i32(r);
        for (int e = node >= 0 ? repeating(list, node, 0) : -1; e >= 0 && kept < TRI_SCENERY_MAX; e = repeating(list, node, e + 1))
            put_record(out, kept++, r, copy[e].first + node - (list->splice[e].at - list->splice[e].nodes), copy[e].turn);
    }
    if (kept < TRI_SCENERY_MAX) memset(out + kept * TRI_SCENERY_SIZE, 0xff, 4);
}

/* the records the list would leave: those that stay and their copies */
static long scenery_wanted(const uint8_t *tri, const Tri *t, const RoadReshapeList *list)
{
    long wanted = 0;
    for (uint32_t i = 0; i < t->scenery_count; ++i) {
        const int32_t node = get_i32(tri + t->scenery_offset + (size_t)i * TRI_SCENERY_SIZE);
        if (node < 0 || road_reshape_built_index(list, node) >= 0) ++wanted;
        for (int e = node >= 0 ? repeating(list, node, 0) : -1; e >= 0; e = repeating(list, node, e + 1)) ++wanted;
    }
    return wanted;
}

int road_reshape_scenery_left(const uint8_t *tri, size_t size, const RoadReshapeList *list)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return 0;
    const long wanted = scenery_wanted(tri, &t, list);
    return wanted > TRI_SCENERY_MAX ? (int)(wanted - TRI_SCENERY_MAX) : 0;
}

int road_reshape_splice(const uint8_t *tri, size_t size, const RoadReshapeList *list, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    *out = NULL;
    *out_size = 0;
    if (list->splice_count == 0) {
        if ((*out = malloc(size)) == NULL) return exchange_fail(err, "out of memory"), 0;
        memcpy(*out, tri, size);
        *out_size = size;
        return 1;
    }
    Tri t;
    TriParts parts;
    if (tri_open(&t, tri, size) != TRI_OK || tri_parts(&t, &parts) != TRI_OK) return exchange_fail(err, "reshape.tsv: the road is not a TRI"), 0;
    if (tri_is_circuit(&t)) return exchange_fail(err, "reshape.tsv: a circuit's road cannot be cut or lengthened (its ring is a power of two segments)"), 0;
    const int count = (int)t.node_count;
    if (!splices_ok(list, count, err)) return 0;

    enum { SCENERY_BYTES = TRI_SCENERY_MAX * TRI_SCENERY_SIZE };
    uint8_t *header = malloc(TRI_HEADER_SIZE), *scenery = calloc(1, SCENERY_BYTES);
    uint8_t *terrain = malloc((size_t)TRI_SEGMENT_CAPACITY * TRI_SEGMENT_SIZE);
    int *moved_to = malloc(2 * ((size_t)count + 1) * sizeof *moved_to);
    int ok = header != NULL && scenery != NULL && terrain != NULL && moved_to != NULL;
    if (ok) {
        int *turned = moved_to + count + 1;
        memcpy(header, parts.header, TRI_HEADER_SIZE);
        memset(header + TRI_NODES_OFFSET, 0, (size_t)TRI_NODE_CAPACITY * TRI_NODE_SIZE);
        memset(header + TRI_SPEEDS_OFFSET, 0, 3 * TRI_SEGMENT_CAPACITY);
        const Splicing s = { tri, parts.terrain, header, terrain, count };
        Copy copy[ROAD_SPLICE_MAX] = { { 0, 0 } };
        const int nodes = walk(&s, list, moved_to, turned, copy);
        memcpy(scenery, parts.scenery, (size_t)t.scenery_area * TRI_SCENERY_SIZE);
        splice_scenery(scenery, parts.scenery, t.scenery_count, count, list, moved_to, turned, copy);
        if (scenery_wanted(tri, &t, list) > (long)t.scenery_area)   /* the copies' objects do not fit: a wider list */
            for (int i = 0; i < 4; ++i) header[0x16218 + i] = (uint8_t)((uint32_t)TRI_SCENERY_MAX >> (8 * i));   /* slots: tri.c */
        parts.header = header;
        parts.scenery = scenery;
        parts.terrain = terrain;
        parts.segment_count = (uint32_t)(nodes / TRI_NODES_PER_SEGMENT);
        const size_t cap = tri_write_size(&parts);
        *out = malloc(cap);
        ok = *out != NULL && tri_write(&parts, *out, cap, out_size) == TRI_OK;
    }
    if (!ok) {
        free(*out);
        *out = NULL;
        exchange_fail(err, "reshape.tsv: cannot write the road");
    }
    free(header), free(scenery), free(terrain), free(moved_to);
    return ok;
}

/* the next word of [*at, end): its start and, in *stop, its end; end when the line has no more */
static const char *word_at(const char **at, const char *end, const char **stop)
{
    const char *p = *at;
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r')) ++p;
    const char *q = p;
    while (q < end && *q != ' ' && *q != '\t' && *q != '\r') ++q;
    *at = *stop = q;
    return p;
}

/* 1 for a node number: digits, fewer than the six of a colour */
static int node_word(const char *word, const char *stop, int *node)
{
    if (word == stop || stop - word > 5) return 0;
    *node = 0;
    for (const char *p = word; p < stop; ++p) {
        if (*p < '0' || *p > '9') return 0;
        *node = 10 * *node + (*p - '0');
    }
    return 1;
}

static int is_word(const char *word, const char *stop, const char *name)
{
    return (size_t)(stop - word) == strlen(name) && memcmp(word, name, strlen(name)) == 0;
}

/* One line [line, end) of a light or places file into `out` (`cap` bytes), its nodes moved; the bytes written, 0 for a line that goes */
typedef struct { int from, to; } Span;

/* the built nodes of [a, b], `shift` nodes on (a copy's); the cut ends go, and nothing is added where all is cut */
static void add_span(const RoadReshapeList *list, int a, int b, int shift, Span *span, int *count)
{
    while (a <= b && road_reshape_built_index(list, a) < 0) ++a;
    while (b >= a && road_reshape_built_index(list, b) < 0) --b;
    if (a <= b) span[(*count)++] = (Span){ road_reshape_built_index(list, a) + shift, road_reshape_built_index(list, b) + shift };
}

static int by_from(const void *x, const void *y) { return ((const Span *)x)->from - ((const Span *)y)->from; }

/* the built spans lit as [a, b]: its own nodes (apart where a copy went inside) and the copies of those a repeat takes, joined where they touch */
static int range_spans(const RoadReshapeList *list, int a, int b, int copies, Span *span)
{
    int count = 0;
    if (!copies) {
        add_span(list, a, b, 0, span, &count);
        return count;
    }
    for (int from = a, to; from <= b; from = to + 1) {
        to = b;
        for (int i = 0; i < list->splice_count; ++i)
            if (list->splice[i].nodes > 0 && list->splice[i].at > from && list->splice[i].at - 1 < to) to = list->splice[i].at - 1;
        add_span(list, from, to, 0, span, &count);
    }
    for (int i = 0; i < list->splice_count; ++i) {
        const RoadSplice *c = &list->splice[i];
        const int first = c->at - c->nodes;
        if (c->nodes <= 0 || a >= c->at || b < first) continue;
        /* the copy starts after the stretch's last node, so its nodes are a stretch's length after their own */
        int copy = 1;
        for (int k = 0; k < i; ++k) copy += list->splice[k].at == c->at && list->splice[k].nodes == c->nodes;
        add_span(list, a > first ? a : first, b < c->at - 1 ? b : c->at - 1, c->nodes * copy, span, &count);
    }
    qsort(span, (size_t)count, sizeof *span, by_from);
    int joined = 0;
    for (int i = 0; i < count; ++i) {
        if (joined > 0 && span[i].from <= span[joined - 1].to + 1) {
            if (span[i].to > span[joined - 1].to) span[joined - 1].to = span[i].to;
        } else {
            span[joined++] = span[i];
        }
    }
    return joined;
}

/* a light or places line's node numbers: LINE_ONE (a lamp or a paint line: a), LINE_RANGE (a to b) or LINE_OTHER; where each number is written */
enum { LINE_OTHER, LINE_ONE, LINE_RANGE };
typedef struct {
    const char *first, *first_end, *second, *second_end;
    int a, b;
} NodeLine;

static int node_line(const char *line, const char *end, NodeLine *l)
{
    static const char *const ranged[] = { "tunnel", "canyon", "car_dim", "brightness", "tone", "rows", "tunnel_look", "as_painted" };
    const char *at = line, *stop, *key = word_at(&at, end, &stop), *key_end = stop;
    l->first = word_at(&at, end, &stop), l->first_end = stop;
    l->second = word_at(&at, end, &stop), l->second_end = stop;
    for (size_t i = 0; i < sizeof ranged / sizeof ranged[0]; ++i)
        if (is_word(key, key_end, ranged[i]))
            return node_word(l->first, l->first_end, &l->a) && node_word(l->second, l->second_end, &l->b) && l->a <= l->b ? LINE_RANGE : LINE_OTHER;
    return (is_word(key, key_end, "lamp") || is_word(key, key_end, "paint")) && node_word(l->first, l->first_end, &l->a) ? LINE_ONE : LINE_OTHER;
}

static size_t write_one(const char *line, const char *end, const NodeLine *l, int node, char *out, size_t cap)
{
    return (size_t)snprintf(out, cap, "%.*s%d%.*s", (int)(l->first - line), line, node, (int)(end - l->first_end), l->first_end);
}

static size_t write_range(const char *line, const char *end, const NodeLine *l, int from, int to, char *out, size_t cap)
{
    return (size_t)snprintf(out, cap, "%.*s%d%.*s%d%.*s", (int)(l->first - line), line, from, (int)(l->second - l->first_end), l->first_end, to, (int)(end - l->second_end),
                            l->second_end);
}

static size_t remap_line(const RoadReshapeList *list, const char *line, const char *end, int copies, char *out, size_t cap)
{
    NodeLine l;
    const int kind = node_line(line, end, &l);
    const int a = l.a;
    if (kind == LINE_ONE) {   /* a line of one node: it goes with it */
        const int node = road_reshape_built_index(list, a);
        if (node < 0) return 0;
        size_t wrote = write_one(line, end, &l, node, out, cap);
        int copy = 0;
        for (int e = repeating(list, a, 0); e >= 0; e = repeating(list, a, e + 1)) {   /* the copies start after the repeated stretch's last node */
            const RoadSplice *c = &list->splice[e];
            const int copied = road_reshape_built_index(list, c->at - 1) + 1 + c->nodes * copy++ + a - (c->at - c->nodes);
            out[wrote++] = '\n';
            wrote += write_one(line, end, &l, copied, out + wrote, cap - wrote);
        }
        return wrote;
    }
    if (kind == LINE_OTHER) {
        memcpy(out, line, (size_t)(end - line));
        return (size_t)(end - line);
    }
    Span span[2 * ROAD_SPLICE_MAX + 1];
    const int spans = range_spans(list, a, l.b, copies, span);
    size_t wrote = 0;
    for (int i = 0; i < spans; ++i) {
        if (i > 0) out[wrote++] = '\n';
        wrote += write_range(line, end, &l, span[i].from, span[i].to, out + wrote, cap - wrote);
    }
    return wrote;
}

/* whether the game still takes the range lines (track_light_track.c): 64 of a kind in a time, the track's tunnels counted with each time's looks */
static int ranges_fit(const char *text, size_t len)
{
    static const char *const key[] = { "tunnel", "tunnel_look", "brightness", "tone", "as_painted" };
    int count[5] = { 0 };
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const char *p = text + at, *stop, *word = word_at(&p, text + end, &stop);
        if (is_word(word, stop, "time")) count[1] = count[2] = count[3] = 0;
        for (int i = 0; i < 5; ++i)
            if (is_word(word, stop, key[i])) ++count[i];
        if (count[0] + count[1] > 64 || count[2] > 64 || count[3] > 64 || count[4] > 64) return 0;
        at = end + 1;
    }
    return 1;
}

static size_t remap_text(const RoadReshapeList *list, const char *text, size_t len, int copies, char *out, size_t cap)
{
    size_t used = 0;
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const size_t wrote = remap_line(list, text + at, text + end, copies, out + used, cap - used);
        used += wrote;
        if (end < len && (wrote > 0 || end == at)) out[used++] = '\n';
        at = end + 1;
    }
    return used;
}

char *road_reshape_remap(const RoadReshapeList *list, const char *text, size_t len, size_t *out_len)
{
    *out_len = 0;
    const size_t cap = (2 * ROAD_SPLICE_MAX + 2) * (len + 64);   /* a line is written once a span at most */
    char *out = malloc(cap);
    if (out == NULL) return NULL;
    size_t used = remap_text(list, text, len, 1, out, cap);
    if (!ranges_fit(out, used)) used = remap_text(list, text, len, 0, out, cap);   /* better a copy unlit than a file the game refuses */
    *out_len = used;
    return out;
}

char *road_reshape_renumber(const char *text, size_t len, int first, int last, int delta, size_t *out_len)
{
    *out_len = 0;
    const size_t cap = 2 * len + 64;   /* a number grows by a few digits at most */
    char *out = malloc(cap);
    if (out == NULL) return NULL;
    size_t used = 0;
    for (size_t at = 0; at < len;) {
        size_t end = at;
        while (end < len && text[end] != '\n') ++end;
        const char *line = text + at, *line_end = text + end;
        NodeLine l;
        const int kind = node_line(line, line_end, &l);
        size_t wrote = 0;
        if (kind == LINE_ONE) {
            if (l.a < first || l.a >= last) wrote = write_one(line, line_end, &l, l.a < first ? l.a : l.a + delta, out + used, cap - used);
        } else if (kind == LINE_RANGE) {
            const int a = l.a >= first && l.a < last ? last : l.a, b = l.b >= first && l.b < last ? first - 1 : l.b;
            if (a <= b) wrote = write_range(line, line_end, &l, a < first ? a : a + delta, b < first ? b : b + delta, out + used, cap - used);
        } else {
            memcpy(out + used, line, (size_t)(line_end - line));
            wrote = (size_t)(line_end - line);
        }
        used += wrote;
        if (end < len && (wrote > 0 || end == at)) out[used++] = '\n';
        at = end + 1;
    }
    *out_len = used;
    return out;
}
