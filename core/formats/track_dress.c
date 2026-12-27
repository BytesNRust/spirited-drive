#include "formats/track_dress.h"

#include "formats/tri.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OTHER_MARKS (1L << 24)   /* more than any two colours are apart */
enum { ROAD_USE = 3, STRIPS = 10, SIDE = 5, BARE = -1, SEGMENT_TEXTURES = 0x0e, SEGMENT_FENCE = 0x0d, FENCE_POINT = 1,
       SIDE_HITS_LEAST = 2,     /* a side's fence stands on its second point (track_gen.c) and takes a wall at two of the segment's rows */
       ROW_POINTS = 0x18, ROW_BYTES = 66, POINT_BYTES = 6, WALL_STRIP = FENCE_POINT + 1 };

#define FENCE_TALL_M 1.4   /* a face higher than this takes the game's tall fence (2 m), a lower one the low (0.9 m) */
#define WALL_RAISE_M 3.0   /* past this a fence falls short: the ground beyond the fence's point stands up as the wall */
#define WALL_MOST_M 12.0
#define WALL_FOOT_M 0.25   /* how far behind the fence's point the raised face stands */

enum { WALL_GAP_ROWS = 2,    /* a break this short in a tall wall is closed */
       WALL_RUN_ROWS = 6,    /* a tall wall shorter than this does not stand up: it would be a lone slab (a fence takes its place) */
       WALL_SMOOTH_ROWS = 2 };   /* each raised row takes the mean of its wall's heights this far either way: no saw-tooth top */

#define POINT_UNITS 128.0   /* a row point's step per unit of the node positions (track_gen.c) */

typedef struct {
    unsigned picture;
    int uses, strips;   /* what ranks it for a slot, and the strips that show it */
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
    double found[2][TRI_NODES_PER_SEGMENT];  /* right, left: the height of the face by the row's side, 0 with none */
    long face[2][TRI_NODES_PER_SEGMENT];     /* that face's picture */
    double wall[2][TRI_NODES_PER_SEGMENT];   /* the height the row's ground stands up to, 0 where it does not */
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

/* the faces standing where the game stands a fence, beside every row */
static int find_faces(const Tri *tri, const TrackDressGround *ground, Fence *fence, uint32_t segments)
{
    for (uint32_t s = 0; s < segments; ++s) {
        TriSegment seg;
        if (tri_segment(tri, s, &seg) != TRI_OK) return 0;
        memset(fence[s].found, 0, sizeof fence[s].found);
        for (int row = 0; ground->wall != NULL && row < TRI_NODES_PER_SEGMENT; ++row) {
            TriNode node;
            if (tri_node(tri, s * TRI_NODES_PER_SEGMENT + (uint32_t)row, &node) != TRI_OK) return 0;
            const At middle = step((At){ node.position.x / 65536.0, node.position.y / 65536.0, node.position.z / 65536.0 }, seg.rows[row].middle);
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side == 0 ? seg.rows[row].right : seg.rows[row].left;
                At to = middle;
                for (int i = 0; i <= FENCE_POINT; ++i) to = step(to, points[i]);
                unsigned picture = 0;
                double height = 0;
                if (ground->wall(ground->context, to.x, to.z, to.y, &picture, &height))
                    fence[s].found[side][row] = height, fence[s].face[side][row] = (long)picture;
            }
        }
    }
    return 1;
}

static double *found_at(Fence *fence, int side, long row) { return &fence[row / TRI_NODES_PER_SEGMENT].found[side][row % TRI_NODES_PER_SEGMENT]; }

/* which rows stand up: the runs of tall faces along each side, short breaks closed, short runs left to the fences, the heights evened out */
static void settle_walls(Fence *fence, uint32_t segments)
{
    const long rows = (long)segments * TRI_NODES_PER_SEGMENT;
    for (uint32_t s = 0; s < segments; ++s) memset(fence[s].wall, 0, sizeof fence[s].wall);
    for (int side = 0; side < 2; ++side) {
        long first = 0;
        while (first < rows) {
            if (*found_at(fence, side, first) <= WALL_RAISE_M) {
                ++first;
                continue;
            }
            long end = first + 1;   /* one past the run's last tall row */
            for (long i = end; i < rows && i <= end + WALL_GAP_ROWS; ++i)
                if (*found_at(fence, side, i) > WALL_RAISE_M) end = i + 1;
            long shown = BARE;   /* a closed break shows the wall's picture before it */
            for (long i = first; end - first >= WALL_RUN_ROWS && i < end; ++i) {
                long *face = &fence[i / TRI_NODES_PER_SEGMENT].face[side][i % TRI_NODES_PER_SEGMENT];
                if (*found_at(fence, side, i) > WALL_RAISE_M) shown = *face;
                else *face = shown;
                double sum = 0;
                int n = 0;
                for (long k = i - WALL_SMOOTH_ROWS; k <= i + WALL_SMOOTH_ROWS; ++k) {
                    const double h = k >= first && k < end ? *found_at(fence, side, k) : 0;
                    if (h > WALL_RAISE_M) sum += h < WALL_MOST_M ? h : WALL_MOST_M, ++n;
                }
                if (n > 0) fence[i / TRI_NODES_PER_SEGMENT].wall[side][i % TRI_NODES_PER_SEGMENT] = sum / n;
            }
            first = end;
        }
    }
}

enum { MARK_STRIPS = 3, MARK_ROWS = 2, MARK_NEAR = 2 };   /* marks: the three strips a side by the middle (a wide road's kerb is about 15 m out); painted when this many of the rows have them */

/* one row's lane marks across the strip from -> to: the kind at the middle of each place; 1 with any */
static int mark_row(const TrackDressGround *ground, At from, At to, uint8_t kinds[TRACK_DRESS_ACROSS])
{
    int any = 0;
    for (int c = 0; c < TRACK_DRESS_ACROSS; ++c) {
        const double t = (c + 0.5) / TRACK_DRESS_ACROSS;
        any |= kinds[c] = (uint8_t)ground->mark(ground->context, from.x + (to.x - from.x) * t, from.z + (to.z - from.z) * t, from.y + (to.y - from.y) * t);
    }
    return any != 0;
}

static int covered(const uint8_t a[TRACK_DRESS_ACROSS], const uint8_t b[TRACK_DRESS_ACROSS])
{
    for (int c = 0; c < TRACK_DRESS_ACROSS; ++c) {
        if (a[c] == 0) continue;
        int near = 0;
        for (int k = c - MARK_NEAR; k <= c + MARK_NEAR; ++k) near |= k >= 0 && k < TRACK_DRESS_ACROSS && b[k] == a[c];
        if (!near) return 0;
    }
    return 1;
}

int track_dress_alike(const uint8_t a[TRACK_DRESS_ACROSS], const uint8_t b[TRACK_DRESS_ACROSS]) { return covered(a, b) && covered(b, a); }

enum { PATTERN_BLOCKS = 8, PATTERN_SLACK = 8 };   /* a picture's pattern: blocks a side, and how far two blocks' brightness may differ */

/* each of PATTERN_BLOCKS x PATTERN_BLOCKS blocks' brightness over the whole picture's: what is left of a picture without its tone and its grain */
static void pattern_of(const uint8_t *rgba, int w, int h, int out[PATTERN_BLOCKS * PATTERN_BLOCKS])
{
    long long sum[PATTERN_BLOCKS * PATTERN_BLOCKS] = { 0 }, seen[PATTERN_BLOCKS * PATTERN_BLOCKS] = { 0 }, all = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint8_t *px = rgba + 4 * ((size_t)y * (size_t)w + (size_t)x);
            const int block = y * PATTERN_BLOCKS / h * PATTERN_BLOCKS + x * PATTERN_BLOCKS / w, v = (px[0] + px[1] + px[2]) / 3;
            sum[block] += v, ++seen[block], all += v;
        }
    const int mean = w > 0 && h > 0 ? (int)(all / ((long long)w * h)) : 0;
    for (int i = 0; i < PATTERN_BLOCKS * PATTERN_BLOCKS; ++i) out[i] = seen[i] != 0 ? (int)(sum[i] / seen[i]) - mean : 0;
}

int track_dress_looks_alike(const uint8_t *a, int aw, int ah, const uint8_t *b, int bw, int bh)
{
    int of_a[PATTERN_BLOCKS * PATTERN_BLOCKS], of_b[PATTERN_BLOCKS * PATTERN_BLOCKS];
    pattern_of(a, aw, ah, of_a), pattern_of(b, bw, bh, of_b);
    for (int i = 0; i < PATTERN_BLOCKS * PATTERN_BLOCKS; ++i)
        if (abs(of_a[i] - of_b[i]) > PATTERN_SLACK) return 0;
    return 1;
}

/* the picture at (x, y), texels from the first one's middle, between the four around it: a disc's small picture drawn out without blocks */
static void sample(const uint8_t *src, int sw, int sh, double x, double y, uint8_t out[4])
{
    const double cx = x <= 0 ? 0 : x >= sw - 1 ? sw - 1 : x, cy = y <= 0 ? 0 : y >= sh - 1 ? sh - 1 : y;
    const int x0 = (int)cx, y0 = (int)cy, x1 = x0 < sw - 1 ? x0 + 1 : x0, y1 = y0 < sh - 1 ? y0 + 1 : y0;
    const double fx = cx - x0, fy = cy - y0;
    for (int k = 0; k < 4; ++k) {
        const double top = (1 - fx) * src[4 * ((size_t)y0 * sw + x0) + k] + fx * src[4 * ((size_t)y0 * sw + x1) + k];
        const double low = (1 - fx) * src[4 * ((size_t)y1 * sw + x0) + k] + fx * src[4 * ((size_t)y1 * sw + x1) + k];
        out[k] = (uint8_t)((1 - fy) * top + fy * low + 0.5);
    }
}

void track_dress_lay(const uint8_t *src, int sw, int sh, const float uv[8], int repeats, int inward, uint8_t *out, int w, int h)
{
    static const float WHOLE[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    if (uv == NULL) uv = WHOLE;
    for (int x = 0; x < w; ++x) {
        const double along = (x + 0.5) * repeats / w;
        const double v = 1 - (along - (int)along);
        for (int y = 0; y < h; ++y) {
            const double a = (h - y - 0.5) / h, s = inward ? 1 - a : a;
            double at[2];
            for (int k = 0; k < 2; ++k)
                at[k] = (1 - v) * ((1 - s) * uv[k] + s * uv[2 + k]) + v * ((1 - s) * uv[6 + k] + s * uv[4 + k]);
            sample(src, sw, sh, at[0] * sw - 0.5, at[1] * sh - 0.5, out + 4 * ((size_t)y * w + x));
        }
    }
}

void track_dress_stand(const uint8_t *src, uint32_t sw, uint32_t sh, const float uv[8], const double y[4], uint8_t *out, uint32_t *w, uint32_t *h)
{
    static const float WHOLE[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    if (uv == NULL) uv = WHOLE;
    const double middle = (y[0] + y[1] + y[2] + y[3]) / 4;
    double up[2] = { 0, 0 };   /* which way the face's up runs in the picture: towards the places of its higher corners */
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 2; ++k) up[k] += (y[c] - middle) * uv[2 * c + k];
    const int side = fabs(up[0]) > fabs(up[1]);
    const int back = side ? up[0] > 0 : up[1] > 0;   /* lying: its right is up; standing: it hangs head down */
    *w = side ? sh : sw, *h = side ? sw : sh;
    for (uint32_t oy = 0; oy < *h; ++oy)
        for (uint32_t ox = 0; ox < *w; ++ox) {
            const uint32_t x = !side ? (back ? sw - 1 - ox : ox) : back ? sw - 1 - oy : oy;
            const uint32_t yy = !side ? (back ? sh - 1 - oy : oy) : back ? ox : sh - 1 - ox;
            memcpy(out + 4 * ((size_t)oy * *w + ox), src + 4 * ((size_t)yy * sw + x), 4);
        }
}

/* what the ground under each of the segment's strips shows, and the faces standing by its sides */
static int segment_under(const Tri *tri, uint32_t s, const TrackDressGround *ground, long under[STRIPS], Fence *fence)
{
    TriSegment seg;
    if (tri_segment(tri, s, &seg) != TRI_OK) return 0;
    long rows[STRIPS][TRI_NODES_PER_SEGMENT], faces[2 * TRI_NODES_PER_SEGMENT];
    int hits[2] = { 0, 0 }, tall = 0;
    uint8_t kinds[STRIPS][TRI_NODES_PER_SEGMENT][TRACK_DRESS_ACROSS];
    int marked_rows[STRIPS][TRI_NODES_PER_SEGMENT], marked[STRIPS] = { 0 };
    for (int i = 0; i < 2 * TRI_NODES_PER_SEGMENT; ++i) faces[i] = BARE;
    for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
        TriNode node;
        if (tri_node(tri, s * TRI_NODES_PER_SEGMENT + (uint32_t)row, &node) != TRI_OK) return 0;
        const At middle = step((At){ node.position.x / 65536.0, node.position.y / 65536.0, node.position.z / 65536.0 }, seg.rows[row].middle);
        for (int side = 0; side < 2; ++side) {
            const TriPoint *points = side == 0 ? seg.rows[row].right : seg.rows[row].left;
            At from = middle;
            for (int i = 0; i < SIDE; ++i) {
                const At to = step(from, points[i]);
                unsigned picture = 0;
                const int found = ground->picture(ground->context, (from.x + to.x) / 2, (from.z + to.z) / 2, (from.y + to.y) / 2, to.x - from.x, to.z - from.z, &picture);
                rows[side * SIDE + i][row] = found ? (long)picture : BARE;
                const int k = side * SIDE + i;
                if (ground->mark != NULL && i < MARK_STRIPS && mark_row(ground, from, to, kinds[k][row])) marked_rows[k][marked[k]++] = row;
                from = to;
            }
            if (fence->wall[side][row] > 0) {
                rows[side * SIDE + WALL_STRIP][row] = fence->face[side][row];
            } else if (fence->found[side][row] > 0) {
                faces[side * TRI_NODES_PER_SEGMENT + row] = fence->face[side][row];
                ++hits[side];
                tall += fence->found[side][row] > FENCE_TALL_M ? 1 : -1;
            }
        }
    }
    for (int k = 0; k < STRIPS; ++k) {
        under[k] = most(rows[k], TRI_NODES_PER_SEGMENT);
        if (under[k] == BARE && k % SIDE != 0) under[k] = under[k - 1];   /* past the ground's edge the land goes on as at the edge */
    }
    for (int k = 0; k < STRIPS; ++k)   /* the middle marked row's: a row's own places keep the lines' widths */
        if (marked[k] >= MARK_ROWS && under[k] != BARE)
            under[k] = ground->marked(ground->context, (unsigned)under[k], kinds[k][marked_rows[k][marked[k] / 2]]);
    fence->bits = (unsigned char)((hits[0] >= SIDE_HITS_LEAST ? TRI_FENCE_RIGHT : 0) | (hits[1] >= SIDE_HITS_LEAST ? TRI_FENCE_LEFT : 0));
    if (fence->bits != 0 && tall <= 0) fence->bits |= TRI_FENCE_LOW;
    fence->picture = fence->bits != 0 ? most(faces, 2 * TRI_NODES_PER_SEGMENT) : BARE;
    return 1;
}

/* the pictures under the strips, the most used first (the first seen of equals); their number. With `road_first`, `under` is STRIPS a segment and a use on the
 * road (each side's innermost strip) counts ROAD_USE: it is what the player sees most, so it is the last to give way past the limit */
static size_t count_uses(const long *under, size_t strips, Used *used, int road_first)
{
    size_t n = 0;
    for (size_t i = 0; i < strips; ++i) {
        if (under[i] == BARE) continue;
        size_t k = 0;
        while (k < n && used[k].picture != (unsigned)under[i]) ++k;
        if (k == n) used[n++] = (Used){ (unsigned)under[i], 0, 0 };
        used[k].uses += road_first && i % SIDE == 0 ? ROAD_USE : 1;
        used[k].strips++;
    }
    for (size_t i = 1; i < n; ++i)
        for (size_t k = i; k > 0 && used[k].uses > used[k - 1].uses; --k) {
            const Used u = used[k];
            used[k] = used[k - 1], used[k - 1] = u;
        }
    return n;
}

/* the slot of `picture` among the first `kept`: its own, else the nearest in colour of those with its lane marks (of all, with none such) */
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
        if (ground->same_marks != NULL && !ground->same_marks(ground->context, picture, pictures[i])) distance += OTHER_MARKS;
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
    int most_shown = 0;   /* the slot a side with no ground takes: the most shown, road or land */
    for (int i = 1; i < kept; ++i)
        if (used[i].strips > used[most_shown].strips) most_shown = i;
    for (uint32_t s = 0; s < segments; ++s) {
        uint8_t *seg = terrain + (size_t)s * TRI_SEGMENT_SIZE;
        seg[SEGMENT_FENCE] = 0;
        for (int k = 0; k < STRIPS; ++k) {
            const long u = under[(size_t)s * STRIPS + k];
            seg[SEGMENT_TEXTURES + k] = u == BARE ? (uint8_t)most_shown : slot_of(ground, pictures, kept, (unsigned)u);
        }
    }
    *count = total;
    return 1;
}

/* the fence bytes, their pictures the most used (the rest take the nearest in colour) */
static void write_fences(uint8_t *terrain, const Fence *fence, uint32_t segments, const TrackDressGround *ground, long *scratch, Used *used, TrackDressFences *out)
{
    for (uint32_t s = 0; s < segments; ++s) scratch[s] = fence[s].picture;
    const size_t distinct = count_uses(scratch, segments, used, 0);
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
    if (ok && !find_faces(&tri, ground, fence, parts.segment_count)) ok = 0, exchange_fail(err, "the generated track cannot be dressed: it is not a usable TRI");
    if (ok) settle_walls(fence, parts.segment_count);
    for (uint32_t s = 0; ok && s < parts.segment_count; ++s)
        if (!segment_under(&tri, s, ground, under + (size_t)s * STRIPS, &fence[s])) ok = 0, exchange_fail(err, "the generated track cannot be dressed: it is not a usable TRI");
    if (ok) {
        const size_t distinct = count_uses(under, strips, used, 1);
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

enum { FENCE_SLOTS_FROM = 30, FENCE_SLOTS = 6 };   /* FAM banks 10 and 11 */

void track_dress_leave_fences(uint8_t *tri_data, size_t size)
{
    Tri tri;
    TriParts parts;
    if (tri_open(&tri, tri_data, size) != TRI_OK || tri_parts(&tri, &parts) != TRI_OK) return;
    uint8_t *terrain = tri_data + (parts.terrain - tri_data);
    for (uint32_t s = 0; s < parts.segment_count; ++s)
        for (int k = 0; k < STRIPS; ++k) {
            uint8_t *slot = terrain + (size_t)s * TRI_SEGMENT_SIZE + SEGMENT_TEXTURES + k;
            if (*slot >= FENCE_SLOTS_FROM) *slot = (uint8_t)(*slot + FENCE_SLOTS);
        }
}

/* node `n`'s `paint` line into `line`; 0 when the TRI cannot be read, else its length (nothing when no point of the row is shaded) */
static int paint_line(const Tri *t, uint32_t n, int (*light)(void *, double, double, double), void *context, char *line, size_t cap, int *length)
{
    TriSegment seg;
    TriNode node;
    if (tri_segment(t, n / TRI_NODES_PER_SEGMENT, &seg) != TRI_OK || tri_node(t, n, &node) != TRI_OK) return 0;
    const TriRow *const row = &seg.rows[n % TRI_NODES_PER_SEGMENT];
    At point[11] = { step((At){ node.position.x / 65536.0, node.position.y / 65536.0, node.position.z / 65536.0 }, row->middle) };
    for (int i = 0; i < 5; ++i) point[1 + i] = step(point[i ? i : 0], row->right[i]), point[6 + i] = step(point[i ? 5 + i : 0], row->left[i]);
    int offset[11], shaded = 0;
    for (int p = 0; p < 11; ++p) {
        const int value = light(context, point[p].x, point[p].z, point[p].y);
        offset[p] = value < 0 ? 0 : value - 255;
        shaded |= offset[p] != 0;
    }
    *length = shaded ? snprintf(line, cap, "paint %u", (unsigned)n) : 0;
    for (int p = 0; shaded && p < 11; ++p) *length += snprintf(line + *length, cap - (size_t)*length, " %d", offset[p]);
    if (shaded) *length += snprintf(line + *length, cap - (size_t)*length, "\n");
    return 1;
}

char *track_dress_light(const uint8_t *tri, size_t size, const char *stem, int (*light)(void *context, double x, double z, double near_y), void *context)
{
    enum { LINE = 96 };
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return NULL;
    const uint32_t nodes = (uint32_t)t.segment_count * TRI_NODES_PER_SEGMENT;
    char *const paint = malloc((size_t)nodes * LINE + 1);
    size_t painted = 0;
    int ok = paint != NULL;
    for (uint32_t n = 0; ok && n < nodes; ++n) {
        int length = 0;
        ok = paint_line(&t, n, light, context, paint + painted, LINE, &length);
        painted += (size_t)length;
    }
    const size_t cap = 3 * (painted + 16) + 32;
    char *const text = ok && painted > 0 ? malloc(cap) : NULL;
    if (text != NULL) {
        paint[painted] = '\0';
        snprintf(text, cap, "track %s\nover_made\ntime A\n%stime B\n%stime C\n%s", stem, paint, paint, paint);
    }
    free(paint);
    return text;
}
