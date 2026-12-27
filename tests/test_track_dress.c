/* A generated track dressed with the ground's pictures (core/formats/track_dress.c), on a TRI made here: every strip takes the picture under it, the fences go,
 * a strip past the ground's edge carries the last ground on its side outward, and past the limit a picture gives way to the nearest colour. No CD files. */
#include "formats/track_dress.h"
#include "formats/tri.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SEGS = 2, SCENERY_AREA = TRI_SCENERY_NARROW * TRI_SCENERY_SIZE, NONE = 0 };

static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void put_i16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* every node at the origin; on each side five points 5 units apart, so strip k's middle is at x = 5k + 2.5 (the left ones negative) */
static uint8_t *made_tri(size_t *size)
{
    uint8_t *header = calloc(1, TRI_HEADER_SIZE), *scenery = calloc(1, SCENERY_AREA), terrain[SEGS * TRI_SEGMENT_SIZE];
    const uint8_t descriptors[TRI_DESCRIPTOR_SIZE] = { 0 };
    header[0] = TRI_VERSION;
    put_i16(header + 4, 16);
    memset(terrain, 0, sizeof terrain);
    for (int s = 0; s < SEGS; ++s) {
        uint8_t *seg = terrain + s * TRI_SEGMENT_SIZE;
        memcpy(seg, "TRKD", 4);
        put_u32(seg + 4, TRI_SEGMENT_SIZE - 12);
        seg[0x0d] = 0xc5;
        memset(seg + 0x0e, 0x21, 10);
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 5; ++k) {
                put_i16(seg + 0x18 + 66 * row + 6 * (1 + k), 5 * 128);
                put_i16(seg + 0x18 + 66 * row + 6 * (6 + k), -5 * 128);
            }
    }
    const TriParts parts = { header, descriptors, 1, scenery, terrain, SEGS, NULL, 0 };
    uint8_t *file = malloc(tri_write_size(&parts));
    tri_write(&parts, file, tri_write_size(&parts), size);
    free(header);
    free(scenery);
    return file;
}

/* what the ground shows under each strip: right 0..4, then left 0..4 */
static int picture(void *context, double x, double z, double near_y, double out_x, double out_z, unsigned *out)
{
    const unsigned *under = context;
    (void)z, (void)near_y, (void)out_x, (void)out_z;
    const int k = (int)(fabs(x) / 5);
    *out = under[(x < 0 ? 5 : 0) + (k < 5 ? k : 4)];
    return *out != NONE;
}

static void colour(void *context, unsigned p, int rgb[3])
{
    (void)context;
    rgb[0] = (int)p, rgb[1] = rgb[2] = 0;
}

/* a wall stands where the side's sign says (context: 1 right, -1 left, 0 none), with the picture and height given */
typedef struct {
    int side;
    unsigned picture;
    double height;
    double rows[SEGS * 4];   /* with by_row, the height at each of the track's rows in turn, 0 for none */
    int by_row, row;
} Walls;

static Walls walls;

static int wall(void *context, double x, double z, double near_y, unsigned *out, double *height)
{
    (void)context, (void)z, (void)near_y;
    if (walls.side == 0 || (x > 0) != (walls.side > 0)) return 0;
    CHECK(fabs(fabs(x) - 10) < 0.01);   /* where the game stands a fence: the side's second point */
    *out = walls.picture, *height = walls.by_row ? walls.rows[walls.row++] : walls.height;
    return *height > 0;
}

static void test_fences(void)
{
    static const unsigned UNDER[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, 12 };
    static const struct { int side; double height; int want; } CASES[] = {
        { 0, 3, 0 }, { 1, 3, TRI_FENCE_RIGHT }, { -1, 3, TRI_FENCE_LEFT }, { 1, 1, TRI_FENCE_RIGHT | TRI_FENCE_LOW },
    };
    for (size_t c = 0; c < sizeof CASES / sizeof CASES[0]; ++c) {
        size_t size = 0;
        uint8_t *file = made_tri(&size);
        unsigned pictures[24] = { 0 };
        int count = 0;
        TrackDressFences fences = { { 0 }, 0 };
        ExchangeError err;
        walls = (Walls){ CASES[c].side, 77, CASES[c].height, { 0 }, 0, 0 };
        const TrackDressGround ground = { picture, colour, (void *)UNDER, wall, NULL, NULL, NULL };
        CHECK(track_dress(file, size, &ground, 24, pictures, &count, &fences, &err));
        Tri tri;
        TriSegment seg;
        CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 1, &seg) == TRI_OK);
        CHECK(seg.fence == CASES[c].want);
        CHECK(fences.count == (CASES[c].side != 0));
        if (fences.count == 1) CHECK(fences.picture[0] == 77);
        free(file);
    }
}

/* where point `k` of a row's side stands from the road's middle, metres (each is a step from the one before) */
static void stands(const TriPoint *points, int k, double out[3])
{
    out[0] = out[1] = out[2] = 0;
    for (int i = 0; i <= k; ++i) out[0] += points[i].x / 128.0, out[1] += points[i].y / 128.0, out[2] += points[i].z / 128.0;
}

/* a wall taller than a fence: the ground past the side's second point stands up as the wall, showing its picture */
static void test_tall_walls(void)
{
    static const unsigned UNDER[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, 12 };
    static const struct { int side; double height, top; } CASES[] = { { 1, 6, 6 }, { -1, 6, 6 }, { 1, 40, 12 } };
    for (size_t c = 0; c < sizeof CASES / sizeof CASES[0]; ++c) {
        size_t size = 0;
        uint8_t *file = made_tri(&size);
        unsigned pictures[24] = { 0 };
        int count = 0;
        TrackDressFences fences = { { 0 }, 0 };
        ExchangeError err;
        const int side = CASES[c].side;
        walls = (Walls){ side, 77, CASES[c].height, { 0 }, 0, 0 };
        const TrackDressGround ground = { picture, colour, (void *)UNDER, wall, NULL, NULL, NULL };
        CHECK(track_dress(file, size, &ground, 24, pictures, &count, &fences, &err));
        Tri tri;
        TriSegment seg;
        CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 1, &seg) == TRI_OK);
        CHECK(seg.fence == 0 && fences.count == 0);   /* the wall is the ground: no fence before it */
        CHECK(pictures[seg.texture[(side > 0 ? 0 : 5) + 2] % 24] == 77);
        for (int row = 0; row < 4; ++row) {
            const TriPoint *raised = side > 0 ? seg.rows[row].right : seg.rows[row].left;
            const TriPoint *other = side > 0 ? seg.rows[row].left : seg.rows[row].right;
            double foot[3], top[3], far[3], flat[3];
            stands(raised, 1, foot), stands(raised, 2, top), stands(raised, 4, far), stands(other, 4, flat);
            CHECK(fabs(foot[0] - side * 10) < 0.01 && fabs(foot[1]) < 0.01);
            CHECK(fabs(top[1] - CASES[c].top) < 0.01 && fabs(top[0] - foot[0]) < 0.5);
            CHECK(fabs(far[0] - side * 25) < 0.02 && fabs(far[1] - CASES[c].top) < 0.01);
            CHECK(fabs(flat[0] + side * 25) < 0.02 && fabs(flat[1]) < 0.01);
        }
        free(file);
    }
}

/* what the sides' third point stands up to on each of the track's rows, for a right-side wall of these heights */
static void raised_to(const double heights[SEGS * 4], double out[SEGS * 4], int *fence_bits, unsigned *last_shows)
{
    static const unsigned UNDER[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, 12 };
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    unsigned pictures[24] = { 0 };
    int count = 0;
    TrackDressFences fences = { { 0 }, 0 };
    ExchangeError err;
    walls = (Walls){ 1, 77, 0, { 0 }, 1, 0 };
    memcpy(walls.rows, heights, sizeof walls.rows);
    const TrackDressGround ground = { picture, colour, (void *)UNDER, wall, NULL, NULL, NULL };
    CHECK(track_dress(file, size, &ground, 24, pictures, &count, &fences, &err));
    Tri tri;
    TriSegment seg;
    CHECK(tri_open(&tri, file, size) == TRI_OK);
    *fence_bits = 0;
    for (int s = 0; s < SEGS; ++s) {
        CHECK(tri_segment(&tri, (uint32_t)s, &seg) == TRI_OK);
        *fence_bits |= seg.fence;
        for (int row = 0; row < 4; ++row) {
            double top[3];
            stands(seg.rows[row].right, 2, top);
            out[s * 4 + row] = top[1];
        }
    }
    *last_shows = pictures[seg.texture[2] % 24];
    free(file);
}

/* only a wall that runs on stands up: a short one stays a fence, a short gap is closed and the top does not saw up and down */
static void test_tall_walls_run_on(void)
{
    double top[SEGS * 4];
    int bits = 0;
    unsigned shows = 0;
    const double short_one[SEGS * 4] = { 0, 6, 6, 6, 0, 0, 0, 0 };
    raised_to(short_one, top, &bits, &shows);
    for (int i = 0; i < SEGS * 4; ++i) CHECK(fabs(top[i]) < 0.01);
    CHECK(bits == TRI_FENCE_RIGHT);

    const double gapped[SEGS * 4] = { 6, 6, 6, 0, 0, 6, 6, 6 };
    raised_to(gapped, top, &bits, &shows);
    for (int i = 0; i < SEGS * 4; ++i) CHECK(fabs(top[i] - 6) < 0.01);

    /* a closed break shows the wall's picture too */
    const double holed[SEGS * 4] = { 6, 6, 6, 6, 0, 0, 6, 6 };
    raised_to(holed, top, &bits, &shows);
    for (int i = 0; i < SEGS * 4; ++i) CHECK(fabs(top[i] - 6) < 0.01);
    CHECK(shows == 77);

    const double toothed[SEGS * 4] = { 4, 10, 4, 10, 4, 10, 4, 10 };
    raised_to(toothed, top, &bits, &shows);
    for (int i = 1; i < SEGS * 4; ++i) CHECK(fabs(top[i] - top[i - 1]) <= 1.5);
}

/* dresses a made TRI over `under`; `shown` gets what each strip of the first segment now shows */
static int dress(const unsigned under[10], int max, unsigned shown[10], int *count)
{
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    unsigned pictures[24] = { 0 };
    ExchangeError err;
    const TrackDressGround ground = { picture, colour, (void *)under, NULL, NULL, NULL, NULL };
    const int ok = track_dress(file, size, &ground, max, pictures, count, NULL, &err);
    Tri tri;
    TriSegment seg;
    for (int s = 0; ok && s < SEGS; ++s) {
        CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, (uint32_t)s, &seg) == TRI_OK);
        CHECK(seg.fence == 0);
        for (int k = 0; k < 10; ++k) {
            CHECK(seg.texture[k] < *count);
            shown[k] = pictures[seg.texture[k] % 24];
        }
    }
    free(file);
    return ok;
}

static void test_under_each_strip(void)
{
    static const unsigned UNDER[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, NONE };
    static const unsigned WANT[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, 12 };
    unsigned shown[10] = { 0 };
    int count = 0;
    CHECK(dress(UNDER, 24, shown, &count));
    CHECK(count == 6);
    CHECK(memcmp(shown, WANT, sizeof WANT) == 0);
}

/* the disc's ground is narrow: the land beyond it goes on as at its edge, not as the road; a side with none at all takes the most used */
static void test_past_the_ground(void)
{
    static const unsigned UNDER[10] = { 10, 11, NONE, NONE, NONE, 12, NONE, 13, NONE, NONE };
    static const unsigned WANT[10] = { 10, 11, 11, 11, 11, 12, 12, 13, 13, 13 };
    static const unsigned ONE_SIDE[10] = { 10, 10, 11, NONE, NONE, NONE, NONE, NONE, NONE, NONE };
    static const unsigned WANT_ONE[5] = { 10, 10, 11, 11, 11 };
    unsigned shown[10] = { 0 };
    int count = 0;
    CHECK(dress(UNDER, 24, shown, &count));
    CHECK(memcmp(shown, WANT, sizeof WANT) == 0);
    CHECK(dress(ONE_SIDE, 24, shown, &count));
    CHECK(memcmp(shown, WANT_ONE, sizeof WANT_ONE) == 0);
    for (int k = 5; k < 10; ++k) CHECK(shown[k] == 11);
}

static void test_past_the_limit(void)
{
    static const unsigned UNDER[10] = { 10, 10, 20, 20, 30, 40, 50, 60, 33, 57 };
    static const unsigned WANT[10] = { 10, 10, 20, 20, 30, 40, 50, 60, 30, 60 };
    unsigned shown[10] = { 0 };
    int count = 0;
    CHECK(dress(UNDER, 6, shown, &count));
    CHECK(count == 6);
    CHECK(memcmp(shown, WANT, sizeof WANT) == 0);
}

/* the two segments' grounds in turn: a segment asks for its 4 rows of 10 strips */
/* an odd picture carries a lane mark, an even one none */
static int odd_alike(void *context, unsigned a, unsigned b)
{
    (void)context;
    return a % 2 == b % 2;
}

/* a picture left out takes one with the same lane marks, however far in colour; only with none such, the nearest */
static void test_past_the_limit_the_marks_first(void)
{
    static const unsigned UNDER[10] = { 10, 10, 20, 20, 31, 40, 50, 60, 33, 57 };
    static const unsigned WANT[10] = { 10, 10, 20, 20, 31, 40, 50, 60, 31, 31 };
    static const unsigned NONE_ALIKE[10] = { 10, 10, 20, 20, 30, 40, 50, 60, 57, 57 };
    size_t size = 0;
    ExchangeError err;
    for (int round = 0; round < 2; ++round) {
        const unsigned *under = round == 0 ? UNDER : NONE_ALIKE;
        uint8_t *file = made_tri(&size);
        unsigned pictures[24] = { 0 };
        int count = 0;
        const TrackDressGround ground = { .picture = picture, .colour = colour, .context = (void *)under, .same_marks = odd_alike };
        CHECK(track_dress(file, size, &ground, 6, pictures, &count, NULL, &err));
        Tri tri;
        TriSegment seg;
        CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 0, &seg) == TRI_OK);
        for (int k = 0; k < 10; ++k) {
            if (round == 0) CHECK(pictures[seg.texture[k]] == WANT[k]);
        }
        if (round == 1) CHECK(pictures[seg.texture[8]] == 57 || pictures[seg.texture[8]] == 60);
        free(file);
    }
}

/* the fences' banks (10 and 11: slots 30..35) are not the ground's: a slot from there on moves past them */
static void test_leave_fences(void)
{
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    Tri tri;
    TriParts parts;
    TriSegment seg;
    CHECK(tri_open(&tri, file, size) == TRI_OK && tri_parts(&tri, &parts) == TRI_OK);
    static const uint8_t SLOTS[10] = { 0, 29, 30, 31, 35, 36, 100, 2, 33, 12 };
    static const uint8_t WANT[10] = { 0, 29, 36, 37, 41, 42, 106, 2, 39, 12 };
    memcpy(file + (parts.terrain - file) + 0x0e, SLOTS, sizeof SLOTS);
    track_dress_leave_fences(file, size);
    CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 0, &seg) == TRI_OK);
    CHECK(memcmp(seg.texture, WANT, sizeof WANT) == 0);
    free(file);
}

static int picture_by_segment(void *context, double x, double z, double near_y, double out_x, double out_z, unsigned *out)
{
    static int asked;
    const unsigned (*under)[10] = context;
    return picture((void *)under[asked++ / 40 % SEGS], x, z, near_y, out_x, out_z, out);
}

/* past the limit the road keeps its own pictures: the land beside it, shown by more strips, gives way first */
static void test_past_the_limit_the_road_first(void)
{
    static const unsigned UNDER[SEGS][10] = { { 200, 10, 11, 12, 13, 200, 14, 15, 16, 17 }, { 90, 10, 11, 12, 13, 90, 14, 15, 16, 17 } };
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    unsigned pictures[24] = { 0 };
    int count = 0;
    ExchangeError err;
    const TrackDressGround ground = { picture_by_segment, colour, (void *)UNDER, NULL, NULL, NULL, NULL };
    CHECK(track_dress(file, size, &ground, 6, pictures, &count, NULL, &err));
    Tri tri;
    TriSegment seg;
    for (int s = 0; s < SEGS; ++s) {
        CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, (uint32_t)s, &seg) == TRI_OK);
        CHECK(seg.texture[0] < count && pictures[seg.texture[0]] == UNDER[s][0]);
        CHECK(seg.texture[5] < count && pictures[seg.texture[5]] == UNDER[s][5]);
    }
    free(file);
}

static void test_no_ground(void)
{
    static const unsigned UNDER[10] = { NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE };
    unsigned shown[10];
    int count = 0;
    CHECK(!dress(UNDER, 24, shown, &count));
}

static double mark_at = 2.5;   /* metres from the middle */

/* NFS III's double line on the right side (by default its first strip, x 0..5): two lines 9 cm wide, 21 cm apart, of kind 3 */
static int mark(void *context, double x, double z, double near_y)
{
    (void)context, (void)z, (void)near_y;
    const double off = fabs(x - mark_at);
    return off > 0.105 && off < 0.195 && x > 0 ? 3 : 0;
}

static struct { unsigned picture; uint8_t paint[TRACK_DRESS_ACROSS]; int calls; } marked_with;

static unsigned marked(void *context, unsigned p, const uint8_t paint[TRACK_DRESS_ACROSS])
{
    (void)context;
    marked_with.picture = p;
    memcpy(marked_with.paint, paint, TRACK_DRESS_ACROSS);
    ++marked_with.calls;
    return 200;
}

/* the strip a lane mark crosses takes the picture with the mark laid over it, at its place across the strip */
static void test_lane_marks(void)
{
    static const unsigned UNDER[10] = { 10, 10, 10, 10, 11, 12, 12, 12, 12, 12 };
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    unsigned pictures[24] = { 0 };
    int count = 0;
    ExchangeError err;
    const TrackDressGround ground = { .picture = picture, .colour = colour, .context = (void *)UNDER, .mark = mark, .marked = marked };
    CHECK(track_dress(file, size, &ground, 24, pictures, &count, NULL, &err));
    Tri tri;
    TriSegment seg;
    CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 1, &seg) == TRI_OK);
    CHECK(pictures[seg.texture[0]] == 200);
    CHECK(pictures[seg.texture[1]] == 10 && pictures[seg.texture[5]] == 12);
    CHECK(marked_with.calls == SEGS && marked_with.picture == 10);
    for (int c = 0; c < TRACK_DRESS_ACROSS; ++c) {   /* each place says what stands at its middle: both lines and the gap between them */
        const double x = (c + 0.5) * 5.0 / TRACK_DRESS_ACROSS;
        if (fabs(x - 2.5) < 0.08 || fabs(x - 2.5) > 0.22) CHECK(marked_with.paint[c] == 0);
        if (fabs(fabs(x - 2.5) - 0.15) < 0.02) CHECK(marked_with.paint[c] == 3);
    }
    free(file);
}

/* a wide road's kerb stands well out from the middle (High Stakes' GT3 tunnel: 15 m): its strip is painted too */
static void test_marks_on_a_wide_road(void)
{
    static const unsigned UNDER[10] = { 10, 10, 13, 13, 11, 12, 12, 12, 12, 12 };
    size_t size = 0;
    uint8_t *file = made_tri(&size);
    unsigned pictures[24] = { 0 };
    int count = 0;
    ExchangeError err;
    const TrackDressGround ground = { .picture = picture, .colour = colour, .context = (void *)UNDER, .mark = mark, .marked = marked };
    memset(&marked_with, 0, sizeof marked_with);
    mark_at = 12.5;
    CHECK(track_dress(file, size, &ground, 24, pictures, &count, NULL, &err));
    mark_at = 2.5;
    Tri tri;
    TriSegment seg;
    CHECK(tri_open(&tri, file, size) == TRI_OK && tri_segment(&tri, 1, &seg) == TRI_OK);
    CHECK(marked_with.calls == SEGS && marked_with.picture == 13);
    CHECK(pictures[seg.texture[2]] == 200);
    free(file);
}

/* a disc's picture lies with its width across the road and its height along it; the game wants its width along the road, the inner edge at the bottom */
static void test_lay(void)
{
    enum { SW = 4, SH = 8, W = 32, H = 16 };
    uint8_t src[4 * SW * SH], out[4 * W * H];
    for (int y = 0; y < SH; ++y)
        for (int x = 0; x < SW; ++x) {
            uint8_t *p = src + 4 * (y * SW + x);
            p[0] = (uint8_t)x, p[1] = (uint8_t)y, p[2] = 0, p[3] = 255;
        }
    track_dress_lay(src, SW, SH, NULL, 4, 0, out, W, H);
    for (int x = 0; x < W; ++x) {
        CHECK(out[4 * ((H - 1) * W + x)] == 0 && out[4 * x] == SW - 1);   /* the picture's left edge on the inner side */
        CHECK(out[4 * x + 1] == out[4 * ((H - 1) * W + x) + 1]);          /* one row of the disc's runs across */
        CHECK(out[4 * x + 1] == out[4 * (x % (W / 4)) + 1]);              /* and the picture comes again four times along */
    }
    int seen = 0;
    for (int x = 0; x < W / 4; ++x) seen |= 1 << out[4 * x + 1];
    CHECK(seen == 0xff);
    track_dress_lay(src, SW, SH, NULL, 1, 1, out, W, H);
    CHECK(out[4 * ((H - 1) * W)] == SW - 1 && out[0] == 0);   /* a quad whose corners run towards the road: the other edge is the inner one */
    static const float TURNED[8] = { 0, 0, 0, 1, 1, 1, 1, 0 };   /* the quad's own corners turn the picture back */
    track_dress_lay(src, SW, SH, TURNED, 1, 0, out, W, H);
    CHECK(out[4 * ((H - 1) * W) + 1] == 0 && out[1] == SH - 1);
}

/* a disc's picture smaller than the game's is drawn out smoothly, not by doubling its texels into blocks */
static void test_lay_smooth(void)
{
    enum { SW = 2, SH = 2, W = 16, H = 16 };
    static const uint8_t src[4 * SW * SH] = { 0, 0, 0, 255, 200, 0, 0, 255,
                                              0, 100, 0, 255, 200, 100, 0, 255 };
    uint8_t out[4 * W * H];
    track_dress_lay(src, SW, SH, NULL, 1, 0, out, W, H);
    CHECK(out[4 * ((H - 1) * W)] == 0 && out[0] == 200);   /* the edges keep the disc's own values */
    for (int y = 1; y < H; ++y) CHECK(out[4 * ((y - 1) * W)] >= out[4 * (y * W)] && out[4 * ((y - 1) * W)] - out[4 * (y * W)] <= 30);
    for (int x = 1; x < W; ++x) CHECK(abs(out[4 * x + 1] - out[4 * (x - 1) + 1]) <= 15);
    CHECK(out[3] == 255);
}

/* a line a few centimetres over is the same paint: its picture is made once */
static void test_alike(void)
{
    uint8_t a[TRACK_DRESS_ACROSS] = { 0 }, b[TRACK_DRESS_ACROSS] = { 0 };
    a[8] = a[9] = a[31] = 3;
    b[9] = b[10] = b[11] = b[33] = 3;
    CHECK(track_dress_alike(a, b) && track_dress_alike(b, a));
    b[33] = 0, b[40] = 3;
    CHECK(!track_dress_alike(a, b) && !track_dress_alike(b, a));
    b[40] = 0, b[33] = 7;   /* another line's */
    CHECK(!track_dress_alike(a, b));
    b[33] = 0;              /* a line missing */
    CHECK(!track_dress_alike(a, b) && !track_dress_alike(b, a));
}

/* a disc's ground picture of `size` pixels a side: `tone`, and `squares` squares a side lightened by `lift` in a checker */
static void made_ground(uint8_t *rgba, int size, int squares, int tone, int lift)
{
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const int v = tone + (squares != 0 && (x * squares / size + y * squares / size) % 2 != 0 ? lift : 0);
            uint8_t *px = rgba + 4 * (y * size + x);
            px[0] = px[1] = px[2] = (uint8_t)v;
            px[3] = 255;
        }
}

/* two asphalts share a painted picture; a start line's checker, whose mean is as dark, is another: its squares would show along the whole road */
static void test_looks_alike(void)
{
    static uint8_t plain[64 * 64 * 4], other[64 * 64 * 4], checker[64 * 64 * 4], small[32 * 32 * 4];
    made_ground(plain, 64, 0, 48, 0);
    made_ground(other, 64, 64, 58, 6);   /* a lighter asphalt with a grain */
    made_ground(checker, 64, 6, 52, 28);
    made_ground(small, 32, 0, 50, 0);
    CHECK(track_dress_looks_alike(plain, 64, 64, other, 64, 64));
    CHECK(track_dress_looks_alike(plain, 64, 64, small, 32, 32));
    CHECK(!track_dress_looks_alike(plain, 64, 64, checker, 64, 64));
    CHECK(!track_dress_looks_alike(checker, 64, 64, plain, 64, 64));
}

/* a face's picture lies on its quad as a ground's does, so a guardrail's is often lying on its side: the fence wants the face's top at the picture's top */
static void test_stand(void)
{
    enum { W = 3, H = 2 };
    uint8_t src[4 * W * H], out[4 * W * H];
    for (int i = 0; i < W * H; ++i) memset(src + 4 * i, 10 + i, 4);   /* 10 11 12 / 13 14 15 */
    static const struct { double y[4]; uint32_t w, h; uint8_t pixel[W * H]; } CASES[] = {
        { { 5, 5, 4, 4 }, W, H, { 10, 11, 12, 13, 14, 15 } },   /* the picture's top is up */
        { { 4, 4, 5, 5 }, W, H, { 15, 14, 13, 12, 11, 10 } },   /* its bottom is up */
        { { 5, 4, 4, 5 }, H, W, { 13, 10, 14, 11, 15, 12 } },   /* its left is up */
        { { 4, 5, 5, 4 }, H, W, { 12, 15, 11, 14, 10, 13 } },   /* its right is up */
    };
    for (size_t c = 0; c < sizeof CASES / sizeof *CASES; ++c) {
        uint32_t w = 0, h = 0;
        track_dress_stand(src, W, H, NULL, CASES[c].y, out, &w, &h);
        CHECK_EQ_INT(w, CASES[c].w);
        CHECK_EQ_INT(h, CASES[c].h);
        for (int i = 0; i < W * H; ++i) CHECK_EQ_INT(out[4 * i], CASES[c].pixel[i]);
    }
    /* a quad whose corners start elsewhere in the picture: the same rule over its own places */
    static const float TURNED[8] = { 1, 0, 1, 1, 0, 1, 0, 0 };
    uint32_t w = 0, h = 0;
    track_dress_stand(src, W, H, TURNED, (const double[4]){ 5, 5, 4, 4 }, out, &w, &h);   /* up is the picture's right */
    CHECK_EQ_INT(w, H);
    CHECK_EQ_INT(out[0], 12);
}

int main(void)
{
    test_under_each_strip();
    test_past_the_ground();
    test_past_the_limit();
    test_past_the_limit_the_road_first();
    test_past_the_limit_the_marks_first();
    test_no_ground();
    test_leave_fences();
    test_lane_marks();
    test_marks_on_a_wide_road();
    test_lay();
    test_lay_smooth();
    test_stand();
    test_alike();
    test_looks_alike();
    test_fences();
    test_tall_walls();
    test_tall_walls_run_on();
    return TEST_REPORT();
}
