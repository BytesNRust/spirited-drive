#include "formats/road_reshape.h"
#include "formats/road_reshape_private.h"
#include "formats/track_gen.h"
#include "formats/tri.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
