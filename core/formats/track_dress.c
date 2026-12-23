#include "formats/track_dress.h"

#include "formats/tri.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { STRIPS = 10, SIDE = 5, BARE = -1, SEGMENT_TEXTURES = 0x0e, SEGMENT_FENCE = 0x0d, FENCE_POINT = 1,
       SIDE_HITS_LEAST = 2,     /* a side's fence stands on its second point (track_gen.c) and takes a wall at two of the segment's rows */
       ROW_POINTS = 0x18, ROW_BYTES = 66, POINT_BYTES = 6, WALL_STRIP = FENCE_POINT + 1 };

#define FENCE_TALL_M 1.4   /* a face higher than this takes the game's tall fence (2 m), a lower one the low (0.9 m) */
#define WALL_RAISE_M 3.0   /* past this a fence falls short: the ground beyond the fence's point stands up as the wall */
#define WALL_MOST_M 12.0
#define WALL_FOOT_M 0.25   /* how far behind the fence's point the raised face stands */

#define POINT_UNITS 128.0   /* a row point's step per unit of the node positions (track_gen.c) */

typedef struct {
    unsigned picture;
    int uses;
} Used;

typedef struct {
    double x, y, z;
} At;

static At step(At at, TriPoint p) { return (At){ at.x + p.x / POINT_UNITS, at.y + p.y / POINT_UNITS, at.z + p.z / POINT_UNITS }; }

/* the value most of the `n` carry (the first of equals); BARE when all are */
static long most(const long *v, int n)
{
    long best = BARE;
    int best_votes = 0;
    for (int i = 0; i < n; ++i) {
        int votes = 0;
        for (int k = 0; k < n; ++k) votes += v[k] == v[i];
        if (v[i] != BARE && votes > best_votes) best = v[i], best_votes = votes;
    }
    return best;
}

/* the faces standing by one segment's two sides */
typedef struct {
    unsigned char bits;   /* TRI_FENCE_*, 0: no fence */
    long picture;         /* the faces' most common; BARE with no bits */
    double wall[2][TRI_NODES_PER_SEGMENT];   /* right, left: the height the row's ground stands up to, 0 where it does not */
} Fence;

static int get_i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

static void put_step(uint8_t *p, long v)
{
    const long held = v < INT16_MIN ? INT16_MIN : v > INT16_MAX ? INT16_MAX : v;
    p[0] = (uint8_t)held, p[1] = (uint8_t)((unsigned long)held >> 8);
}

/* stands one row's side up `height_m` metres behind its fence point: the next point right over it, the ones beyond no lower than that */
static void raise_side(uint8_t *points, double height_m)
{
    long at[SIDE][3], now[3] = { 0, 0, 0 };   /* from the road's middle; each point is stored as a step from the one before */
    for (int i = 0; i < SIDE; ++i)
        for (int k = 0; k < 3; ++k) at[i][k] = now[k] += get_i16(points + POINT_BYTES * i + 2 * k);
    const long *foot = at[FENCE_POINT];
    long *top = at[WALL_STRIP];
    const double dx = (double)(top[0] - foot[0]), dz = (double)(top[2] - foot[2]), far = sqrt(dx * dx + dz * dz), near = WALL_FOOT_M * POINT_UNITS;
    if (far > near) top[0] = foot[0] + lround(dx * near / far), top[2] = foot[2] + lround(dz * near / far);
    const long high = foot[1] + lround(height_m * POINT_UNITS);
    for (int i = WALL_STRIP; i < SIDE; ++i)
        if (at[i][1] < high) at[i][1] = high;
    for (int i = WALL_STRIP; i < SIDE; ++i)
        for (int k = 0; k < 3; ++k) put_step(points + POINT_BYTES * i + 2 * k, at[i][k] - at[i - 1][k]);
}

static void raise_walls(uint8_t *terrain, const Fence *fence, uint32_t segments)
{
    for (uint32_t s = 0; s < segments; ++s)
        for (int side = 0; side < 2; ++side)
            for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
                if (fence[s].wall[side][row] <= 0) continue;
                uint8_t *middle = terrain + (size_t)s * TRI_SEGMENT_SIZE + ROW_POINTS + (size_t)ROW_BYTES * (size_t)row;
                raise_side(middle + POINT_BYTES * (1 + side * SIDE), fence[s].wall[side][row]);
            }
}

/* what the ground under each of the segment's strips shows, and the faces standing by its sides */
static int segment_under(const Tri *tri, uint32_t s, const TrackDressGround *ground, long under[STRIPS], Fence *fence)
{
    TriSegment seg;
    if (tri_segment(tri, s, &seg) != TRI_OK) return 0;
    long rows[STRIPS][TRI_NODES_PER_SEGMENT], faces[2 * TRI_NODES_PER_SEGMENT];
    int hits[2] = { 0, 0 }, tall = 0;
    for (int i = 0; i < 2 * TRI_NODES_PER_SEGMENT; ++i) faces[i] = BARE;
    memset(fence->wall, 0, sizeof fence->wall);
    for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
        TriNode node;
        if (tri_node(tri, s * TRI_NODES_PER_SEGMENT + (uint32_t)row, &node) != TRI_OK) return 0;
        const At middle = step((At){ node.position.x / 65536.0, node.position.y / 65536.0, node.position.z / 65536.0 }, seg.rows[row].middle);
        for (int side = 0; side < 2; ++side) {
            const TriPoint *points = side == 0 ? seg.rows[row].right : seg.rows[row].left;
            At from = middle;
            long face = BARE;   /* a tall wall's picture */
            for (int i = 0; i < SIDE; ++i) {
                const At to = step(from, points[i]);
                unsigned picture = 0;
                const int found = ground->picture(ground->context, (from.x + to.x) / 2, (from.z + to.z) / 2, (from.y + to.y) / 2, &picture);
                rows[side * SIDE + i][row] = found ? (long)picture : BARE;
                double height = 0;
                if (i == FENCE_POINT && ground->wall != NULL && ground->wall(ground->context, to.x, to.z, to.y, &picture, &height)) {
                    if (height > WALL_RAISE_M) {
                        fence->wall[side][row] = height < WALL_MOST_M ? height : WALL_MOST_M;
                        face = (long)picture;
                    } else {
                        faces[side * TRI_NODES_PER_SEGMENT + row] = (long)picture;
                        ++hits[side];
                        tall += height > FENCE_TALL_M ? 1 : -1;
                    }
                }
                from = to;
            }
            if (face != BARE) rows[side * SIDE + WALL_STRIP][row] = face;
        }
    }
    for (int k = 0; k < STRIPS; ++k) {
        under[k] = most(rows[k], TRI_NODES_PER_SEGMENT);
        if (under[k] == BARE && k % SIDE != 0) under[k] = under[k - 1];   /* past the ground's edge the land goes on as at the edge */
    }
    fence->bits = (unsigned char)((hits[0] >= SIDE_HITS_LEAST ? TRI_FENCE_RIGHT : 0) | (hits[1] >= SIDE_HITS_LEAST ? TRI_FENCE_LEFT : 0));
    if (fence->bits != 0 && tall <= 0) fence->bits |= TRI_FENCE_LOW;
    fence->picture = fence->bits != 0 ? most(faces, 2 * TRI_NODES_PER_SEGMENT) : BARE;
    return 1;
}

/* the pictures under the strips, the most used first (the first seen of equals); their number */
static size_t count_uses(const long *under, size_t strips, Used *used)
{
    size_t n = 0;
    for (size_t i = 0; i < strips; ++i) {
        if (under[i] == BARE) continue;
        size_t k = 0;
        while (k < n && used[k].picture != (unsigned)under[i]) ++k;
        if (k == n) used[n++] = (Used){ (unsigned)under[i], 0 };
        used[k].uses++;
    }
    for (size_t i = 1; i < n; ++i)
        for (size_t k = i; k > 0 && used[k].uses > used[k - 1].uses; --k) {
            const Used u = used[k];
            used[k] = used[k - 1], used[k - 1] = u;
        }
    return n;
}

/* the slot of `picture` among the first `kept`: its own, else the nearest in colour */
static uint8_t slot_of(const TrackDressGround *ground, const unsigned *pictures, int kept, unsigned picture)
{
    for (int i = 0; i < kept; ++i)
        if (pictures[i] == picture) return (uint8_t)i;
    int want[3], best = 0;
    long best_distance = LONG_MAX;
    ground->colour(ground->context, picture, want);
    for (int i = 0; i < kept; ++i) {
        int have[3];
        ground->colour(ground->context, pictures[i], have);
        long distance = 0;
        for (int c = 0; c < 3; ++c) distance += (long)(want[c] - have[c]) * (want[c] - have[c]);
        if (distance < best_distance) best = i, best_distance = distance;
    }
    return (uint8_t)best;
}

static int write_slots(uint8_t *terrain, const long *under, uint32_t segments, const Used *used, size_t distinct, const TrackDressGround *ground,
                       int max, unsigned *pictures, int *count)
{
    const int kept = distinct < (size_t)max ? (int)distinct : max;
    for (int i = 0; i < kept; ++i) pictures[i] = used[i].picture;
    int total = kept < TRACK_DRESS_LEAST ? TRACK_DRESS_LEAST : (kept + 2) / 3 * 3;
    for (int i = kept; i < total; ++i) pictures[i] = pictures[i % kept];
    for (uint32_t s = 0; s < segments; ++s) {
        uint8_t *seg = terrain + (size_t)s * TRI_SEGMENT_SIZE;
        seg[SEGMENT_FENCE] = 0;
        for (int k = 0; k < STRIPS; ++k) {
            const long u = under[(size_t)s * STRIPS + k];
            seg[SEGMENT_TEXTURES + k] = u == BARE ? 0 : slot_of(ground, pictures, kept, (unsigned)u);
        }
    }
    *count = total;
    return 1;
}

/* the fence bytes, their pictures the most used (the rest take the nearest in colour) */
static void write_fences(uint8_t *terrain, const Fence *fence, uint32_t segments, const TrackDressGround *ground, long *scratch, Used *used, TrackDressFences *out)
{
    for (uint32_t s = 0; s < segments; ++s) scratch[s] = fence[s].picture;
    const size_t distinct = count_uses(scratch, segments, used);
    out->count = distinct < TRACK_DRESS_FENCES ? (int)distinct : TRACK_DRESS_FENCES;
    for (int i = 0; i < out->count; ++i) out->picture[i] = used[i].picture;
    for (uint32_t s = 0; s < segments; ++s)
        if (fence[s].bits != 0)
            terrain[(size_t)s * TRI_SEGMENT_SIZE + SEGMENT_FENCE] = (uint8_t)(fence[s].bits | slot_of(ground, out->picture, out->count, (unsigned)fence[s].picture));
}

int track_dress(uint8_t *tri_data, size_t size, const TrackDressGround *ground, int max, unsigned *pictures, int *count, TrackDressFences *fences,
                ExchangeError *err)
{
    *count = 0;
    if (fences != NULL) fences->count = 0;
    Tri tri;
    TriParts parts;
    if (max < TRACK_DRESS_LEAST || max % 3 != 0 || tri_open(&tri, tri_data, size) != TRI_OK || tri_parts(&tri, &parts) != TRI_OK
        || parts.segment_count == 0)
        return exchange_fail(err, "the generated track cannot be dressed: it is not a usable TRI"), 0;
    const size_t strips = (size_t)parts.segment_count * STRIPS;
    long *under = malloc(strips * sizeof *under);
    Used *used = malloc(strips * sizeof *used);
    Fence *fence = malloc((size_t)parts.segment_count * sizeof *fence);
    int ok = under != NULL && used != NULL && fence != NULL;
    if (!ok) exchange_fail(err, "out of memory");
    for (uint32_t s = 0; ok && s < parts.segment_count; ++s)
        if (!segment_under(&tri, s, ground, under + (size_t)s * STRIPS, &fence[s])) ok = 0, exchange_fail(err, "the generated track cannot be dressed: it is not a usable TRI");
    if (ok) {
        const size_t distinct = count_uses(under, strips, used);
        if (distinct == 0) ok = 0, exchange_fail(err, "the track's ground shows no pictures");
        else ok = write_slots(tri_data + (parts.terrain - tri_data), under, parts.segment_count, used, distinct, ground, max, pictures, count);
        if (ok) raise_walls(tri_data + (parts.terrain - tri_data), fence, parts.segment_count);
        if (ok && fences != NULL) write_fences(tri_data + (parts.terrain - tri_data), fence, parts.segment_count, ground, under, used, fences);
    }
    free(fence);
    free(under);
    free(used);
    return ok;
}
