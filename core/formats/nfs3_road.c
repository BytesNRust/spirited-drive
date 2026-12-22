#include "formats/nfs3_road.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CD_SPACING 6.03   /* m between the road nodes of the CD's tracks */
#define SEGMENTS_MOST 512

enum { FILE_HEADER = 16, BLOCK_HEADER = 8, BLOCK_VROAD = 15, VERSION = 11, RECORD = 36, MIN_POINTS = 4 };

#define HALF_WIDTH_MIN 3.0      /* m */
#define HALF_WIDTH_MAX 6.0
#define WALL_CLEARANCE 0.5      /* the road's edge stays this far inside the nearer wall */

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
    return at;
}

static double barrier(double wall, double half) { return 8 * fmin(TRACK_GEN_SIDE_MAX / 8, fmax(0, wall - half)); }

static void shape_node(TrackGenNode *node, const Nfs3RoadPoint *here, const Nfs3RoadPoint *next, const double start[3])
{
    const double dx = next->position[0] - here->position[0], dy = next->position[1] - here->position[1], dz = next->position[2] - here->position[2];
    const double across = hypot(dx, dz), half = fmax(HALF_WIDTH_MIN, fmin(HALF_WIDTH_MAX, fmin(here->wall_left, here->wall_right) - WALL_CLEARANCE));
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
    for (int i = 0; i < n; ++i) {
        const Nfs3RoadPoint here = road_at(points, from, point_count, length * i / n);
        const Nfs3RoadPoint next = road_at(points, from, point_count, i + 1 < n ? length * (i + 1) / n : 0);
        shape_node(&out[i], &here, &next, points[0].position);
    }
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
