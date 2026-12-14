#include "formats/road_reshape.h"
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

int road_reshape_parse(const char *text, size_t len, RoadReshapeList *list, ExchangeError *err)
{
    list->count = 0;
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
        if (list->count == ROAD_RESHAPE_MAX) { exchange_fail(err, "%s line %d: %d edits at most", KIT_RESHAPE_FILE, line, ROAD_RESHAPE_MAX); return 0; }
        RoadReshape *e = &list->edit[list->count];
        int used = 0;
        if (sscanf(one, "%d\t%d\t%d\t%lf\t%lf%n", &e->first, &e->at, &e->last, &e->dx, &e->dz, &used) != 5 || (size_t)used != n) {
            exchange_fail(err, "%s line %d: five numbers: first, at, last (nodes), dx, dz (metres)", KIT_RESHAPE_FILE, line);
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
        if (i == list->count) return at;
        const RoadReshape *e = &list->edit[i];
        used = snprintf(out + at, cap - at, "%d\t%d\t%d\t%.9g\t%.9g\n", e->first, e->at, e->last, e->dx, e->dz);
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
    (void)list;
    return node;
}

/* A node before and after: its place in metres, its heading in 14-bit units. */
typedef struct {
    double x[2], z[2];   /* [0] the input's, [1] the result's */
    int heading[2];
    int turned;          /* heading[1] - heading[0], 14-bit, -0x2000..0x2000 */
    int moved;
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
           fabs(e->dx) <= 10000 && fabs(e->dz) <= 10000;
}

/* 1 when the moved parts of the road are within the limits, or no worse than the input's */
static int within_limits(const Node *n, int count, const uint8_t *rows, ExchangeError *err)
{
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved && !n[i + 1].moved) continue;
        const double apart = spacing(&n[i], 1), before = spacing(&n[i], 0);
        if ((apart < SPACING_MIN && apart < before - 0.001) || (apart > SPACING_MAX && apart > before + 0.001)) {
            exchange_fail(err, "reshape.tsv: node %d to the next would be %.1f m apart (%g to %g)", i, apart, SPACING_MIN, SPACING_MAX);
            return 0;
        }
        const double turn = fabs(wrapped(n[i + 1].heading[1] - n[i].heading[1]) * 360.0 / ANGLE_TURN);
        const double was = fabs(wrapped(n[i + 1].heading[0] - n[i].heading[0]) * 360.0 / ANGLE_TURN);
        if (turn > TURN_MAX_DEGREES && turn > was + 0.1) {
            exchange_fail(err, "reshape.tsv: node %d would turn %.1f degrees to the next (%g at most)", i, turn, TURN_MAX_DEGREES);
            return 0;
        }
    }
    for (int i = 0; i < count; ++i) {
        if (!n[i].moved) continue;
        const double radius = radius_at(n, i, count, 1, NULL), was = radius_at(n, i, count, 0, NULL);
        if (radius < RADIUS_MIN && radius < was - 0.1) {
            exchange_fail(err, "reshape.tsv: node %d would be on a curve of %.0f m radius (%g at least)", i, radius, RADIUS_MIN);
            return 0;
        }
        const uint8_t *row = rows + (size_t)(i / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (i % TRI_NODES_PER_SEGMENT);
        for (int side = 0; side < 2; ++side) {
            const double share = reach(row, side, ROAD_POINTS, n[i].heading[0]) / radius, shared = reach(row, side, ROAD_POINTS, n[i].heading[0]) / was;
            if (share > ROAD_REACH && share > shared + 0.01) {
                exchange_fail(err, "reshape.tsv: node %d: the road's shoulder would reach past half the curve's radius (%.0f m)", i, radius);
                return 0;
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

/* The speed the CD's tracks give a curve of `radius` metres, m/s: between the medians of their segments' first byte by radius. */
static double curve_pace(double radius)
{
    static const double at[][2] = { { RADIUS_MIN, 30 }, { 50, 36 }, { 100, 42 }, { 150, 45 }, { 250, 48 }, { TIGHTER_RADIUS, 57 } };
    enum { POINTS = sizeof at / sizeof at[0] };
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
        const int pace = (int)lround(curve_pace(radius)), old = speeds[3 * segment];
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
    if (list->count == 0) return 1;
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) { exchange_fail(err, "reshape.tsv: the road is not a TRI"); return 0; }
    const int count = (int)t.node_count;   /* and the closing node, count, which never moves */
    for (int e = 0; e < list->count; ++e)
        if (!edit_ok(&list->edit[e], count)) {
            exchange_fail(err, "reshape.tsv edit %d: nodes first < at < last, 2 apart at least, within 0 to %d", e + 1, count - 1);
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
    for (int i = 0; i <= count; ++i) {
        const uint8_t *node = tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        double dx = 0, dz = 0;
        for (int e = 0; e < list->count; ++e) {
            const double w = road_reshape_weight(&list->edit[e], i);
            dx += w * list->edit[e].dx, dz += w * list->edit[e].dz;
        }
        const int32_t x = get_i32(node + 8), z = get_i32(node + 16);
        const int32_t by_x = (int32_t)lround(dx * 65536), by_z = (int32_t)lround(dz * 65536);
        n[i].moved = i < count && (by_x != 0 || by_z != 0);
        n[i].x[0] = x / 65536.0, n[i].z[0] = z / 65536.0;
        n[i].x[1] = (x + (double)by_x) / 65536.0, n[i].z[1] = (z + (double)by_z) / 65536.0;
        n[i].heading[0] = n[i].heading[1] = get_i16(node + 0x18) & (ANGLE_TURN - 1);
        if (n[i].moved) {
            put_i32(made + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE + 8, x + by_x);
            put_i32(made + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE + 16, z + by_z);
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
        const double climb = (get_i32(node + TRI_NODE_SIZE + 12) - (double)get_i32(node - TRI_NODE_SIZE + 12)) / 65536.0;
        const int pitch = (int)lround((atan2(climb, hypot(now_x, now_z)) - atan2(climb, hypot(was_x, was_z))) / (2 * PI) * ANGLE_TURN);
        if (pitch != 0) put_i16(node + 0x14, (get_i16(node + 0x14) + pitch) & (ANGLE_TURN - 1));
        if (n[i].turned != 0) {
            put_i16(node + 0x18, n[i].heading[1]);
            rotate(node + 0x1c, node + 0x20, n[i].turned);   /* (z_orientation, x_orientation) is the road's right in world x, z */
        }
    }
    const uint8_t *rows = tri + t.terrain_offset;
    const int ok = within_limits(n, count, rows, err);
    if (ok) {
        for (int i = 0; i < count; ++i) {
            if (!n[i].moved || report->tighter_node >= 0) continue;
            if (closed_radius(n, i, count) < INFINITY) report->tighter_node = i;
        }
        slow_curves(made + TRI_SPEEDS_OFFSET, n, count, base_speeds, report);
        turn_rows(made + t.terrain_offset, n, count);
        for (uint32_t i = 0; i < t.scenery_count; ++i) {
            uint8_t *s = made + t.scenery_offset + (size_t)i * TRI_SCENERY_SIZE;
            const int32_t node = get_i32(s);
            if (node >= 0 && node < count && n[node].turned != 0) rotate(s + 10, s + 14, n[node].turned);
        }
        memcpy(tri, made, size);
    } else {
        report->moved = 0;
    }
    free(made);
    free(n);
    return ok;
}
