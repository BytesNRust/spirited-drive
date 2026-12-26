#include "formats/nfs3_road.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define CD_SPACING 6.03   /* m between the road nodes of the CD's tracks */
#define TURN_MOST 16.0    /* degrees a node: within what the generator takes (TRACK_GEN_TURN_MAX_DEGREES), with room for its rounding */
#define EASE_PASSES 2000
#define SEGMENTS_MOST 512
#define BEND_WINDOW 24.0    /* m: the stretch a bend is measured over (4 of the CD's nodes) */
#define BEND_AHEAD 145.0    /* m: how far a segment looks for it */

enum { FILE_HEADER = 16, BLOCK_HEADER = 8, BLOCK_VROAD = 15, VERSION = 11, RECORD = 36, MIN_POINTS = 4 };

#define HALF_WIDTH_MIN 3.0      /* m */
#define HALF_WIDTH_MAX 6.0
#define HALF_WIDTH_GEN 31.875   /* a node's width (0..255) in metres: the most a file's own half road can be */
#define WALL_CLEARANCE 0.5      /* the road's edge stays this far inside the nearer wall */
#define WALL_TAPER_M 1.0        /* the most a High Stakes barrier steps in or out between two points (nfs3_road_walls_to) */
#define WALL_FAR_MOST 30.0      /* m from the centre: a node holds 31.875, and a template's uneven verges take some of it */

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static double fixed(const uint8_t *p) { return (int32_t)u32(p) / 65536.0; }
static void unit(const uint8_t *p, double v[3]) { for (int i = 0; i < 3; ++i) v[i] = (int8_t)p[i] / 127.0; }

/* the virtual road's block: its records in *records, their number; 0 when the file has none that fits */
static int find_road(const uint8_t *data, size_t size, const uint8_t **records)
{
    if (size < FILE_HEADER || memcmp(data, "COLL", 4) != 0 || u32(data + 4) != VERSION) return 0;
    const uint32_t blocks = u32(data + 12);
    if (blocks > (size - FILE_HEADER) / 4) return 0;
    for (uint32_t b = 0; b < blocks; ++b) {
        const size_t at = (size_t)FILE_HEADER + u32(data + FILE_HEADER + 4 * b);
        if (at > size || size - at < BLOCK_HEADER || data[at + 4] != BLOCK_VROAD) continue;
        const int records_count = data[at + 6] | data[at + 7] << 8;
        if (size - at - BLOCK_HEADER < (size_t)records_count * RECORD) return 0;
        *records = data + at + BLOCK_HEADER;
        return records_count;
    }
    return 0;
}

int nfs3_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err)
{
    const uint8_t *records = NULL;
    const int n = find_road(data, size, &records);
    if (n < MIN_POINTS) {
        exchange_fail(err, "not the .COL of a Need for Speed III track: it has no virtual road");
        return 0;
    }
    Nfs3RoadPoint *out = malloc((size_t)n * sizeof *out);
    if (out == NULL) {
        exchange_fail(err, "out of memory");
        return 0;
    }
    for (int i = 0; i < n; ++i) {
        const uint8_t *r = records + (size_t)i * RECORD;
        for (int k = 0; k < 3; ++k) out[i].position[k] = fixed(r + 4 * k);
        out[i].half = 0;
        unit(r + 20, out[i].forward);
        unit(r + 24, out[i].right);
        out[i].wall_left = fixed(r + 28);
        out[i].wall_right = fixed(r + 32);
    }
    *points = out;
    *count = n;
    return 1;
}

static double mix(double a, double b, double t) { return a + (b - a) * t; }

/* the road at `s` metres round the loop; `from[i]` is the distance to point i, from[n] the whole length */
static Nfs3RoadPoint road_at(const Nfs3RoadPoint *points, const double *from, int n, double s)
{
    int low = 0, high = n;
    while (high - low > 1) {
        const int middle = (low + high) / 2;
        if (from[middle] <= s) low = middle;
        else high = middle;
    }
    const Nfs3RoadPoint *a = &points[low], *b = &points[(low + 1) % n];
    const double span = from[low + 1] - from[low], t = span > 0 ? (s - from[low]) / span : 0;
    Nfs3RoadPoint at = *a;
    for (int k = 0; k < 3; ++k) at.position[k] = mix(a->position[k], b->position[k], t);
    at.right[1] = mix(a->right[1], b->right[1], t);
    at.wall_left = mix(a->wall_left, b->wall_left, t);
    at.wall_right = mix(a->wall_right, b->wall_right, t);
    at.half = mix(a->half, b->half, t);
    return at;
}

static double barrier(double wall, double half) { return 8 * fmax(0, fmin(TRACK_GEN_SIDE_MAX / 8, fmin(wall, WALL_FAR_MOST) - half)); }

/* A closed line of n points with every turn brought within TURN_MOST: a point where the line turns more moves part of the way to the middle of its two
 * neighbours, in plan, until none does; the heights stay. A line already within it is left as it was. */
static void ease_turns(Nfs3RoadPoint *p, int n)
{
    for (int pass = 0; pass < EASE_PASSES; ++pass) {
        int sharp = 0;
        for (int i = 0; i < n; ++i) {
            const double *a = p[(i + n - 1) % n].position, *c = p[(i + 1) % n].position;
            double *b = p[i].position;
            const double turn = remainder(atan2(c[0] - b[0], c[2] - b[2]) - atan2(b[0] - a[0], b[2] - a[2]), 2 * M_PI);
            if (fabs(turn) <= TURN_MOST * M_PI / 180) continue;
            b[0] += ((a[0] + c[0]) / 2 - b[0]) / 2, b[2] += ((a[2] + c[2]) / 2 - b[2]) / 2;
            ++sharp;
        }
        if (sharp == 0) return;
    }
}

static double half_from_walls(const Nfs3RoadPoint *p)
{
    return fmax(HALF_WIDTH_MIN, fmin(HALF_WIDTH_MAX, fmin(p->wall_left, p->wall_right) - WALL_CLEARANCE));
}

/* The barrier on one side closes in and opens a metre a point at most, round the circuit: behind a sudden step a car on the wide side stays outside it */
static void taper_walls(Nfs3RoadPoint *points, int count, size_t side)
{
    for (int way = 0; way < 2; ++way)
        for (int n = 1; n < 2 * count; ++n) {
            const int at = way == 0 ? n % count : (2 * count - 1 - n) % count;
            const int from = way == 0 ? (n - 1) % count : (2 * count - n) % count;
            double *wall = (double *)((char *)&points[at] + side);
            const double *before = (const double *)((const char *)&points[from] + side);
            *wall = fmin(*wall, *before + WALL_TAPER_M);
        }
}

void nfs3_road_walls_to(Nfs3RoadPoint *points, int count, const double (*feet)[2])
{
    for (int i = 0; i < count; ++i) {
        if (!(points[i].half > 0)) points[i].half = half_from_walls(&points[i]);
        /* and the points beside it: the road's nodes fall between points, and an interpolated barrier would stand looser than the foot */
        for (int k = i + count - 1; k <= i + count + 1; ++k) {
            points[i].wall_left = fmin(points[i].wall_left, feet[k % count][0]);
            points[i].wall_right = fmin(points[i].wall_right, feet[k % count][1]);
        }
    }
    taper_walls(points, count, offsetof(Nfs3RoadPoint, wall_left));
    taper_walls(points, count, offsetof(Nfs3RoadPoint, wall_right));
}

static void shape_node(TrackGenNode *node, const Nfs3RoadPoint *here, const Nfs3RoadPoint *next, const double start[3])
{
    const double dx = next->position[0] - here->position[0], dy = next->position[1] - here->position[1], dz = next->position[2] - here->position[2];
    const double across = hypot(dx, dz);
    const double half = here->half > 0 ? fmax(HALF_WIDTH_MIN, fmin(HALF_WIDTH_GEN, here->half)) : half_from_walls(here);
    node->heading = fmod(atan2(dx, dz) / (2 * M_PI) * 0x4000 + 0x4000, 0x4000);
    node->grade = across > 0 ? dy / across * 100 : 0;
    node->bank = -asin(fmax(-1, fmin(1, here->right[1]))) * 180 / M_PI;   /* a positive bank lowers the right side (track_frame) */
    node->width = 8 * half;
    for (int k = 0; k < 3; ++k) node->position[k] = (int32_t)lround((here->position[k] - start[k]) * 65536);
    node->side[TRACK_GEN_LEFT] = (TrackGenSide){ .has = TRACK_GEN_SIDE_BARRIER, .barrier = barrier(here->wall_left, half) };
    node->side[TRACK_GEN_RIGHT] = (TrackGenSide){ .has = TRACK_GEN_SIDE_BARRIER, .barrier = barrier(here->wall_right, half) };
}

int nfs3_road_nodes(const Nfs3RoadPoint *points, int point_count, int segments, TrackGenNode **nodes, int *count, ExchangeError *err)
{
    if (point_count < MIN_POINTS || segments < TRACK_GEN_MIN_SEGMENTS || segments > TRACK_GEN_MAX_SEGMENTS) {
        exchange_fail(err, "a road of %d points in %d segments cannot be built", point_count, segments);
        return 0;
    }
    const int n = segments * 4;
    double *from = malloc((size_t)(point_count + 1) * sizeof *from);
    TrackGenNode *out = calloc((size_t)n + 1, sizeof *out);
    if (from == NULL || out == NULL) {
        free(from), free(out);
        exchange_fail(err, "out of memory");
        return 0;
    }
    from[0] = 0;
    for (int i = 0; i < point_count; ++i) {
        const double *a = points[i].position, *b = points[(i + 1) % point_count].position;
        from[i + 1] = from[i] + sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
    }
    const double length = from[point_count];
    Nfs3RoadPoint *at = malloc((size_t)n * sizeof *at);
    if (at == NULL) {
        free(from), free(out);
        exchange_fail(err, "out of memory");
        return 0;
    }
    for (int i = 0; i < n; ++i) at[i] = road_at(points, from, point_count, length * i / n);
    ease_turns(at, n);
    for (int i = 0; i < n; ++i) shape_node(&out[i], &at[i], &at[(i + 1) % n], points[0].position);
    free(at);
    out[n] = out[0];
    free(from);
    *nodes = out;
    *count = n + 1;
    return 1;
}

int nfs3_road_segments(const Nfs3RoadPoint *points, int point_count)
{
    double length = 0;
    for (int i = 0; i < point_count; ++i) {
        const double *a = points[i].position, *b = points[(i + 1) % point_count].position;
        length += sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
    }
    int segments = 8;
    while (segments < SEGMENTS_MOST && length / (4 * segments) > CD_SPACING) segments *= 2;
    return segments;
}

/* The CD's own speed entries by bend: the medians over its nine stages, one row for each 3 degrees of the sharpest turn of 24 m within 145 m. */
static const uint8_t BEND_SPEEDS[][3] = { { 67, 27, 44 }, { 56, 27, 36 }, { 52, 27, 32 }, { 46, 27, 30 }, { 43, 27, 28 }, { 42, 27, 28 },
                                          { 41, 27, 28 }, { 41, 27, 27 }, { 41, 27, 27 }, { 36, 27, 27 }, { 33, 27, 20 } };

void nfs3_road_speeds(const TrackGenNode *nodes, int count, uint8_t *speeds)
{
    const int ring = count - 1, rows = (int)(sizeof BEND_SPEEDS / sizeof BEND_SPEEDS[0]);
    double length = 0;
    for (int i = 0; i < ring; ++i) {
        const double dx = (nodes[i + 1].position[0] - nodes[i].position[0]) / 65536.0, dy = (nodes[i + 1].position[1] - nodes[i].position[1]) / 65536.0,
                     dz = (nodes[i + 1].position[2] - nodes[i].position[2]) / 65536.0;
        length += sqrt(dx * dx + dy * dy + dz * dz);
    }
    const double spacing = length > 0 ? length / ring : CD_SPACING;
    int window = (int)(BEND_WINDOW / spacing + 0.5), ahead = (int)(BEND_AHEAD / spacing + 0.5);
    if (window < 1) window = 1;
    for (int s = 0; s < ring / 4; ++s) {
        double most = 0;
        for (int j = 0; j + window <= ahead; ++j) {
            double turn = fabs(nodes[(4 * s + j + window) % ring].heading - nodes[(4 * s + j) % ring].heading);
            if (turn > 0x2000) turn = 0x4000 - turn;
            if (turn > most) most = turn;
        }
        int row = (int)(most * 360 / 0x4000 / 3);
        if (row >= rows) row = rows - 1;
        memcpy(speeds + 3 * s, BEND_SPEEDS[row], 3);
    }
}
