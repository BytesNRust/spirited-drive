#include "formats/nfs2_road.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 16, BLOCK_HEADER = 8, BLOCK_VROAD = 15, VERSION = 11, RECORD = 36, MIN_POINTS = 4, SMOOTH = 5, LANE_LEAST = 3 };
enum { CROSSING_METRES = 30, CROSSING_NODES = 40, TAME_PASSES = 100000 };
enum { AT_NORMAL = 12, AT_FORWARD = 15, AT_RIGHT = 18, AT_WALL_LEFT = 26, AT_WALL_RIGHT = 28, AT_LANES = 31, AT_LANE_LEFT = 32, AT_LANE_RIGHT = 33 };

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static double fixed(const uint8_t *p) { return (int32_t)u32(p) / 65536.0; }
static double wall(const uint8_t *p) { return (p[0] | p[1] << 8) / 256.0; }

/* a side's half road: its lanes times their width in half metres */
static double half_left(const uint8_t *r) { return (r[AT_LANES] >> 4) * r[AT_LANE_LEFT] * 0.5; }
static double half_right(const uint8_t *r) { return (r[AT_LANES] & 15) * r[AT_LANE_RIGHT] * 0.5; }

static int unit(const uint8_t *p, double v[3])
{
    double length = 0;
    for (int i = 0; i < 3; ++i) v[i] = (int8_t)p[i] / 127.0, length += v[i] * v[i];
    return length > 0.81 && length < 1.21;
}

/* the virtual road's block: its records in *records, their number; 0 when the file has none that fits */
static int find_road(const uint8_t *data, size_t size, const uint8_t **records)
{
    if (size < FILE_HEADER || memcmp(data, "COLL", 4) != 0 || u32(data + 4) != VERSION) return 0;
    const uint32_t blocks = u32(data + 12);
    if (blocks > (size - FILE_HEADER) / 4) return 0;
    for (uint32_t b = 0; b < blocks; ++b) {
        const size_t at = (size_t)FILE_HEADER + u32(data + FILE_HEADER + 4 * b);
        if (at > size || size - at < BLOCK_HEADER || data[at + 4] != BLOCK_VROAD) continue;
        const int count = data[at + 6] | data[at + 7] << 8;
        if (size - at - BLOCK_HEADER < (size_t)count * RECORD) return 0;
        *records = data + at + BLOCK_HEADER;
        return count;
    }
    return 0;
}

/* the point of record `i`, on the road's middle: the half width and how far the middle is to the right are the means of the records round it */
static int read_point(const uint8_t *records, int n, int i, Nfs3RoadPoint *p)
{
    const uint8_t *r = records + (size_t)i * RECORD;
    double normal[3], half = 0, shift = 0;
    if (!unit(r + AT_NORMAL, normal) || !unit(r + AT_FORWARD, p->forward) || !unit(r + AT_RIGHT, p->right)) return 0;
    if (half_left(r) + half_right(r) <= 0) return 0;
    for (int k = -SMOOTH / 2; k <= SMOOTH / 2; ++k) {
        const uint8_t *near = records + (size_t)((i + k + n) % n) * RECORD;
        half += (half_left(near) + half_right(near)) / 2 / SMOOTH;
        shift += (half_right(near) - half_left(near)) / 2 / SMOOTH;
    }
    for (int k = 0; k < 3; ++k) p->position[k] = fixed(r + 4 * k) + shift * p->right[k];
    p->wall_left = fmax(0, wall(r + AT_WALL_LEFT) + shift);
    p->wall_right = fmax(0, wall(r + AT_WALL_RIGHT) - shift);
    p->half = fmin(half, fmax(LANE_LEAST, fmin(p->wall_left, p->wall_right)));   /* never drawn past a wall */
    return 1;
}

/* the axis as the mean of the records round each point: the file's own, and the middle's move with a change of lanes, turn too sharply for the generator */
static int ease_axis(Nfs3RoadPoint *points, int n)
{
    double (*was)[3] = malloc((size_t)n * sizeof *was);
    if (was == NULL) return 0;
    for (int i = 0; i < n; ++i) memcpy(was[i], points[i].position, sizeof was[i]);
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 3; ++c) {
            double sum = 0;
            for (int k = -SMOOTH / 2; k <= SMOOTH / 2; ++k) sum += was[(i + k + n) % n][c];
            points[i].position[c] = sum / SMOOTH;
        }
    free(was);
    return 1;
}

int nfs2_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err)
{
    static const char NOT_ONE[] = "not the .COL of a Need for Speed II track: it has no virtual road";
    const uint8_t *records = NULL;
    const int n = find_road(data, size, &records);
    if (n < MIN_POINTS) {
        exchange_fail(err, "%s", NOT_ONE);
        return 0;
    }
    Nfs3RoadPoint *out = malloc((size_t)n * sizeof *out);
    if (out == NULL) {
        exchange_fail(err, "out of memory");
        return 0;
    }
    for (int i = 0; i < n; ++i) {
        if (read_point(records, n, i, &out[i])) continue;
        free(out);
        exchange_fail(err, "%s (record %d)", NOT_ONE, i);
        return 0;
    }
    if (!ease_axis(out, n)) {
        free(out);
        exchange_fail(err, "out of memory");
        return 0;
    }
    *points = out;
    *count = n;
    return 1;
}

/* one pass over the ring: each step steeper than `most` is brought to it, half from each end; the number of steps that were */
static int tame_pass(Nfs3RoadPoint *points, int n, double most)
{
    int steep = 0;
    for (int i = 0; i < n; ++i) {
        double *a = points[i].position, *b = points[(i + 1) % n].position;
        const double rise = b[1] - a[1], limit = most / 100 * hypot(b[0] - a[0], b[2] - a[2]);
        if (fabs(rise) <= limit + 1e-6) continue;
        const double half = (fabs(rise) - limit) / 2 * (rise > 0 ? 1 : -1);
        a[1] += half, b[1] -= half;
        ++steep;
    }
    return steep;
}

int nfs2_road_tame_grades(Nfs3RoadPoint *points, int count, double most)
{
    const int steep = tame_pass(points, count, most);
    for (int pass = 1; steep > 0 && pass < TAME_PASSES; ++pass)
        if (tame_pass(points, count, most) == 0) break;
    return steep;
}

int nfs2_road_crossing(const TrackGenNode *nodes, int count, int *a, int *b)
{
    const int ring = count - 1;
    const double near = CROSSING_METRES * 65536.0;
    for (int i = 0; i < ring; ++i)
        for (int j = i + CROSSING_NODES + 1; j < ring && ring - (j - i) > CROSSING_NODES; ++j) {
            const double dx = (double)nodes[j].position[0] - nodes[i].position[0], dz = (double)nodes[j].position[2] - nodes[i].position[2];
            if (dx * dx + dz * dz >= near * near) continue;
            *a = i, *b = j;
            return 1;
        }
    return 0;
}
