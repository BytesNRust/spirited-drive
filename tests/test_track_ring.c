/* A closed trace (M9 PR4): the control points are a loop; the road is a ring whose start line and grid are node 0, with heading, height, width and bank
 * continuous across it, and track_generate_ring_turned writes it as a circuit (circuit_segments == segment_count, a power of two). */
#include "formats/track_gen.h"
#include "formats/track_trace.h"
#include "formats/tri.h"
#include "formats/tri_reverse.h"
#include "test.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { TSEGS = 20, DESCRIPTORS = 2, SCENERY_AREA = TRI_SCENERY_NARROW * TRI_SCENERY_SIZE, WIDTH = 40 };

static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void put_i16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* a synthetic template (no CD files needed): a circuit header, one model node and TSEGS terrain strips */
/* each side's steps across after the road's edge, 1/128 m: 5 m each, or as uneven as the CD's (5, 5, 52, 10 m) */
static const int EVEN_STEPS[4] = { 640, 640, 640, 640 }, CD_STEPS[4] = { 640, 640, 6656, 1280 };
static const int LONG_STEPS[4] = { 1024, 2816, 11904, 6016 };   /* 8, 22, 93 and 47 m: a strip that reaches 170 m */
static const int *steps = EVEN_STEPS;

static uint8_t *template_tri(size_t *size)
{
    uint8_t *header = calloc(1, TRI_HEADER_SIZE);
    uint8_t descriptors[DESCRIPTORS * TRI_DESCRIPTOR_SIZE];
    uint8_t *scenery = calloc(1, SCENERY_AREA);
    uint8_t terrain[TSEGS * TRI_SEGMENT_SIZE];
    header[0] = TRI_VERSION;
    put_i16(header + 4, 16);
    put_u32(header + 0x16218, 1000);
    uint8_t *node = header + 0x98C + 36;
    node[0] = node[1] = WIDTH;
    node[2] = node[3] = WIDTH + 24;
    node[4] = 0x22; node[7] = 3;
    for (int i = 0; i < DESCRIPTORS * TRI_DESCRIPTOR_SIZE; ++i) descriptors[i] = (uint8_t)(i * 3);
    for (int i = 0; i < TRI_SCENERY_NARROW; ++i) put_u32(scenery + 16 * i, 0xffffffffu);
    memset(terrain, 0, sizeof terrain);
    for (int s = 0; s < TSEGS; ++s) {
        uint8_t *seg = terrain + s * TRI_SEGMENT_SIZE;
        memcpy(seg, "TRKD", 4);
        put_u32(seg + 4, TRI_SEGMENT_SIZE - 12);
        seg[0x0d] = 0xff;
        memset(seg + 0x0e, 0x21, 10);
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 5; ++k) {                /* the road's edge, then four points further out on each side */
                const int across = k == 0 ? WIDTH * 16 : steps[k - 1];
                put_i16(seg + 0x18 + 66 * row + 6 * (1 + k), across);
                put_i16(seg + 0x18 + 66 * row + 6 * (6 + k), -across);
            }
    }
    const TriParts parts = { header, descriptors, DESCRIPTORS, scenery, terrain, TSEGS, NULL, 0 };
    uint8_t *file = malloc(tri_write_size(&parts));
    tri_write(&parts, file, tri_write_size(&parts), size);
    free(header);
    free(scenery);
    return file;
}

static double unit(int32_t v) { return v / 65536.0; }

/* points along a square of `side` units, `per` to a side, none repeated: the last is one step short of the first */
static int square(double side, int per, TracePoint *p)
{
    const double step = side / per;
    for (int i = 0; i < 4 * per; ++i) {
        const int e = i / per;
        const double d = step * (i % per);
        p[i] = (TracePoint){ .x = e == 0 ? 0 : e == 1 ? d : e == 2 ? side : side - d, .z = e == 0 ? d : e == 1 ? side : e == 2 ? side - d : 0 };
    }
    return 4 * per;
}

static int oval(double rx, double rz, int n, double climb, TracePoint *p)
{
    for (int i = 0; i < n; ++i) {
        const double a = 2 * M_PI * i / n;
        p[i] = (TracePoint){ .x = rx - rx * cos(a), .z = rz * sin(a), .h = climb * sin(a) };
    }
    return n;
}

static int ring(const TracePoint *p, int n, const TraceKey *keys, int key_count, TrackGenNode **nodes, int *count, ExchangeError *err)
{
    memset(err, 0, sizeof *err);
    return track_trace_ring_nodes_keyed(p, n, WIDTH, keys, key_count, nodes, count, err);
}

static double turn_between(double a, double b)
{
    double d = fmod(b - a, 16384.0);
    if (d > 8192) d -= 16384;
    if (d < -8192) d += 16384;
    return d * 360.0 / 16384;
}

/* the nodes end where they began, and nothing jumps over node 0 */
static void check_meets(const TrackGenNode *nodes, int count)
{
    const TrackGenNode *first = &nodes[0], *end = &nodes[count - 1], *last = &nodes[count - 2];
    CHECK(fabs(unit(end->position[0] - first->position[0])) < 0.01);
    CHECK(fabs(unit(end->position[1] - first->position[1])) < 1.0);
    CHECK(fabs(unit(end->position[2] - first->position[2])) < 0.01);
    CHECK(fabs(turn_between(end->heading, first->heading)) < 0.1);
    CHECK(fabs(turn_between(last->heading, first->heading)) <= TRACK_GEN_TURN_MAX_DEGREES);
    CHECK(fabs(last->width - first->width) <= 2.0);
    CHECK(fabs(last->bank - first->bank) <= 1.0);
    CHECK(fabs(last->grade - first->grade) <= 2.0);
}

static void check_tri(const TrackGenNode *nodes, int count)
{
    size_t size, out_len = 0;
    uint8_t *template = template_tri(&size), *out = NULL;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_generate_check_ring(nodes, count, template, size, &err));
    if (err.message[0]) printf("%s (%d nodes)\n", err.message, count);
    CHECK(track_generate_ring_turned(nodes, count, template, size, &out, &out_len, &err));
    Tri tri;
    CHECK(out != NULL && tri_open(&tri, out, out_len) == TRI_OK);
    if (out != NULL) {
        CHECK(tri_is_circuit(&tri));
        CHECK_EQ_INT((int)tri.segment_count, (count - 1) / 4);
        CHECK_EQ_INT((int)tri.circuit_segments, (int)tri.segment_count);
        CHECK_EQ_INT((int)tri.ring_nodes, count - 1);
        uint8_t *back = malloc(out_len);
        CHECK(back != NULL && tri_reverse(out, out_len, back) == TRI_OK);
        free(back);
    }
    free(out);
    free(template);
}

static int power_of_two(int v) { return v > 0 && (v & (v - 1)) == 0; }

static void test_square_and_oval_close(void)
{
    TracePoint p[64];
    for (int shape = 0; shape < 2; ++shape) {
        const int n = shape == 0 ? square(400, 2, p) : oval(300, 200, 24, 0, p);
        TrackGenNode *nodes = NULL;
        int count = 0;
        ExchangeError err;
        CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
        if (nodes == NULL) continue;
        CHECK(power_of_two((count - 1) / 4));
        CHECK(fabs(unit(nodes[0].position[0]) - p[0].x) < 0.01 && fabs(unit(nodes[0].position[2]) - p[0].z) < 0.01);   /* the start line is at point 0 */
        check_meets(nodes, count);
        check_tri(nodes, count);
        free(nodes);
    }
}

static void test_heights_meet(void)
{
    TracePoint p[24];
    const int n = oval(300, 200, 24, 12, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    if (nodes == NULL) return;
    check_meets(nodes, count);
    check_tri(nodes, count);
    free(nodes);
}

/* a width and a bank put on one point of the loop go on round it: nothing falls back to the start's values at node 0 */
static void test_keys_go_round(void)
{
    TracePoint p[24];
    const int n = oval(300, 200, 24, 0, p);
    TraceKey keys[2] = { { .point = 6, .has = TRACE_KEY_WIDTH | TRACE_KEY_BANK, .width_m = 18, .bank_deg = 6 },
                         { .point = 18, .has = TRACE_KEY_WIDTH | TRACE_KEY_BANK, .width_m = 8, .bank_deg = 0 } };
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, keys, 2, &nodes, &count, &err));
    if (nodes == NULL) return;
    check_meets(nodes, count);
    CHECK(nodes[0].bank > 0.5 && nodes[0].bank < 5.5);   /* half way back from the last key to the first */
    check_tri(nodes, count);
    free(nodes);
}

static void test_ring_faults(void)
{
    TracePoint p[64];
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    int n = square(100, 2, p);   /* 400 m round: too short */
    CHECK(!ring(p, n, NULL, 0, &nodes, &count, &err) && strstr(err.message, "circuit") != NULL && strstr(err.message, " m") != NULL);
    n = square(400, 4, p);
    p[n] = p[0];
    CHECK(!ring(p, n + 1, NULL, 0, &nodes, &count, &err) && strstr(err.message, "on top of point 0") != NULL);

    /* an open road handed to the ring writer is refused, saying how far apart its ends are */
    const TracePoint straight[] = { { .x = 0, .z = 0 }, { .x = 0, .z = 768 } };
    memset(&err, 0, sizeof err);
    CHECK(track_trace_nodes(straight, 2, WIDTH, &nodes, &count, &err));
    size_t size, out_len = 0;
    uint8_t *template = template_tri(&size), *out = NULL;
    CHECK(!track_generate_check_ring(nodes, count, template, size, &err));
    CHECK(strstr(err.message, "768") != NULL && strstr(err.message, "apart") != NULL);
    CHECK(!track_generate_ring_turned(nodes, count, template, size, &out, &out_len, &err) && out == NULL);
    free(nodes);

    /* and a ring whose segments are not a power of two: the game masks a circuit's nodes by its size */
    n = oval(300, 200, 24, 0, p);
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    if (nodes != NULL) {
        TrackGenNode *cut = malloc(sizeof *cut * (size_t)count);
        const int fewer = count - 4;
        memcpy(cut, nodes, sizeof *cut * (size_t)fewer);
        cut[fewer - 1] = nodes[0];
        memset(&err, 0, sizeof err);
        CHECK(!track_generate_check_ring(cut, fewer, template, size, &err) && strstr(err.message, "power of two") != NULL);
        free(cut);
        free(nodes);
    }
    free(template);
}

static void test_ring_segments(void)
{
    const double node = 395000 / 65536.0;
    CHECK_EQ_INT(track_trace_ring_segments(128 * 4 * node), 128);
    CHECK_EQ_INT(track_trace_ring_segments(150 * 4 * node), 128);
    CHECK_EQ_INT(track_trace_ring_segments(200 * 4 * node), 256);
    CHECK_EQ_INT(track_trace_ring_segments(40 * 4 * node), 32);
    CHECK_EQ_INT(track_trace_ring_segments(20 * 4 * node), 0);    /* too short */
    CHECK_EQ_INT(track_trace_ring_segments(760 * 4 * node), 0);   /* too long */
}

/* a slope across the world: 1 unit up for every 16 along x; `context` set: no ground at all */
static int slope(void *context, double x, double z, double near_y, double *y)
{
    (void)z, (void)near_y;
    *y = x / 16;
    return context == NULL;
}

static int flat(void *context, double x, double z, double near_y, double *y)
{
    (void)context, (void)x, (void)z, (void)near_y;
    *y = 0;
    return 1;
}

/* a track laid over its disc's ground keeps that ground on the inside of a curve too: the generic template's 0.4 of the radius left a hole there */
static void test_ground_reaches_inside_a_curve(void)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);   /* its tightest radius is 133 m, its widest 450 */
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    steps = LONG_STEPS;
    uint8_t *template = template_tri(&size), *draped = NULL;
    steps = EVEN_STEPS;
    const TrackGenGround ground = {flat, NULL, 0};
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    double least = INFINITY;
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row)
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                double x = segment.rows[row].middle.x / 128.0, z = segment.rows[row].middle.z / 128.0;
                for (int k = 0; k < 5; ++k) x += points[k].x / 128.0, z += points[k].z / 128.0;
                least = fmin(least, hypot(x, z));
            }
    }
    CHECK(least > 90 && least < 133);   /* most of the way to the curve's centre, never across it */
    if (!(least > 90 && least < 133)) printf("least reach %.1f m\n", least);
    free(draped), free(template), free(nodes);
}

/* every point beyond the road's edge stands on the ground; without ground it stays level with the edge; the edge is the road's */
static void test_laid_over_ground(void)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, plain_len = 0, len = 0, none_len = 0;
    uint8_t *template = template_tri(&size), *plain = NULL, *draped = NULL, *bare = NULL;
    int none = 1;
    const TrackGenGround ground = {slope, NULL, 0}, missing = {slope, &none, 0};
    CHECK(track_generate_ring_turned(nodes, count, template, size, &plain, &plain_len, &err));
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    CHECK(track_generate_ring_ground(nodes, count, template, size, &missing, &bare, &none_len, &err));
    Tri a, b, c;
    int opened = plain != NULL && draped != NULL && bare != NULL && tri_open(&a, plain, plain_len) == TRI_OK && tri_open(&b, draped, len) == TRI_OK
                 && tri_open(&c, bare, none_len) == TRI_OK;
    CHECK(opened);
    int wrong = 0, moved = 0;
    for (uint32_t s = 0; opened && s < a.segment_count; ++s) {
        TriSegment sa, sb, sc;
        tri_segment(&a, s, &sa), tri_segment(&b, s, &sb), tri_segment(&c, s, &sc);
        for (int row = 0; row < 4; ++row) {
            const int32_t *at = nodes[4 * s + row].position;
            for (int side = 0; side < 2; ++side) {
                const TriPoint *pa = side ? sa.rows[row].left : sa.rows[row].right, *pb = side ? sb.rows[row].left : sb.rows[row].right,
                               *pc = side ? sc.rows[row].left : sc.rows[row].right;
                double x = unit(at[0]) + sb.rows[row].middle.x / 128.0, y = unit(at[1]) + sb.rows[row].middle.y / 128.0;
                for (int k = 0; k < 5; ++k) {
                    x += pb[k].x / 128.0, y += pb[k].y / 128.0;
                    wrong += pb[k].x != pa[k].x || pb[k].z != pa[k].z;
                    if (k == 0) wrong += pb[k].y != pa[k].y || pc[k].y != pa[k].y;
                    else {
                        wrong += fabs(y - x / 16) > 1.0 / 64 || pc[k].y != 0;
                        moved += pb[k].y != pa[k].y;
                    }
                }
            }
        }
    }
    CHECK_EQ_INT(wrong, 0);
    CHECK(moved > 0);
    free(plain), free(draped), free(bare), free(template), free(nodes);
}

typedef struct { const TrackGenNode *nodes; int count; } Road;

/* a cutting: level to 14 m from the road's centre, a bank up to 6 m high at 20 m, level to where the ground ends at 35 m */
static double cutting_height(double d) { return d < 14 ? 0 : d < 20 ? d - 14 : 6; }
static double from_the_road(const Road *road, double x, double z)
{
    double nearest = 1e9;
    for (int i = 0; i + 1 < road->count; ++i) {   /* the distance to the centre line, not to its nodes alone */
        const double ax = unit(road->nodes[i].position[0]), az = unit(road->nodes[i].position[2]);
        const double bx = unit(road->nodes[i + 1].position[0]) - ax, bz = unit(road->nodes[i + 1].position[2]) - az;
        const double t = fmin(1, fmax(0, ((x - ax) * bx + (z - az) * bz) / (bx * bx + bz * bz)));
        nearest = fmin(nearest, hypot(x - ax - t * bx, z - az - t * bz));
    }
    return nearest;
}
static int cutting(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = cutting_height(d);
    return d <= 35;
}

/* the most a side's drawn line, from its point `first_k` on, is off `shape` up to `to` m from the road's centre; the template's points stand `spacing` apart */
static double measured_below = INFINITY;   /* off_the_shape looks only at the rows west of this */
static double off_the_shape(const int *spacing, TrackGenGround ground, double (*shape)(double), int first_k, int to)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    steps = spacing;
    uint8_t *template = template_tri(&size), *draped = NULL;
    steps = EVEN_STEPS;
    Road road = {nodes, count};
    ground.context = &road;
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    double worst = 0;
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row)
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                const int32_t *at = nodes[4 * s + row].position;
                if (unit(at[0]) >= measured_below) continue;
                double across = 0, y = segment.rows[row].middle.y / 128.0, x = unit(at[0]), z = unit(at[2]);
                for (int k = 0; k < 5; ++k) {
                    const double from = across, up = y;
                    x += points[k].x / 128.0, z += points[k].z / 128.0;
                    across = hypot(x - unit(at[0]), z - unit(at[2])), y += points[k].y / 128.0;
                    if (k < first_k) continue;
                    for (int d = 1; d < to; ++d)
                        if (d > from && d <= across) {
                            const double drawn = up + (y - up) * (d - from) / (across - from);
                            worst = fmax(worst, fabs(drawn - shape(d)));
                        }
                }
            }
    }
    free(draped), free(template), free(nodes);
    return worst;
}

/* the points of a side stand where the ground's shape needs them, not where the template's did: between the road's edge and the ground's end the strip follows the bank */
static void test_points_follow_the_grounds_shape(void)
{
    const double worst = off_the_shape(CD_STEPS, (TrackGenGround){cutting, NULL, 0}, cutting_height, 2, 35);
    CHECK(worst > 0 && worst < 1.2);
}

/* a High Stakes bank's section, every 4 m from the road's edge (5 m out): level for 4 m, steep, ever more gently up, and down again far off */
static double foot_height(double d)
{
    static const double H[] = { 0, 0.3, 5.3, 8.3, 11.2, 13.6, 15.1, 16.4, 17.5, 18.2, 18.9, 19.0, 19.2, 19.4, 19.6, 19.9, 20.1, 20.4, 20.7, 21.0 };
    const double j = fmax(0, d - 5) / 4;
    if (j >= 19) return fmax(8, 21 - (d - 81) * 0.14);
    return H[(int)j] + (H[(int)j + 1] - H[(int)j]) * (j - (int)j);
}
static int foot(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = foot_height(d);
    return d <= 180;
}

/* what stands at the foot of a bank (a guard rail) is seen only if the ground by the road is not lifted over it to follow the bank farther out better */
static void test_the_ground_by_the_road_is_not_lifted(void)
{
    const double worst = off_the_shape(LONG_STEPS, (TrackGenGround){foot, NULL, 0}, foot_height, 0, 9);
    CHECK(worst < 0.7);
}

/* the same bank, standing 24 m farther out along the other half of the ring */
static int uneven_foot(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = foot_height(x < 300 ? d : d - 24);
    return d <= 180;
}

/* rows are evened out with their neighbours, which must not carry a far bank's wide first step into the rows where the bank is close */
static void test_a_far_neighbour_does_not_lift_the_ground_by_the_road(void)
{
    measured_below = 299;
    const double worst = off_the_shape(LONG_STEPS, (TrackGenGround){uneven_foot, NULL, 0}, foot_height, 0, 9);
    measured_below = INFINITY;
    CHECK(worst < 0.7);
}

/* a cutting whose bank stands 16 m farther out along one half of the ring than along the other */
static int uneven_cutting(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = cutting_height(x < 0 ? d : d - 16);
    return d <= 60;
}

/* where the ground's shape changes along the road the points move out little by little: a row's point far from its neighbour's twists the cell between
 * them, and the engine leaves a hole there */
static void rows_stay_together(TrackGenGround ground, Road *road)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    steps = CD_STEPS;
    uint8_t *template = template_tri(&size), *draped = NULL;
    steps = EVEN_STEPS;
    *road = (Road){nodes, count};
    ground.context = road;
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    double worst = 0, most = 0, before[2][5];
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row)
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                double x = 0, z = 0;
                for (int k = 0; k < 5; ++k) {
                    x += points[k].x / 128.0, z += points[k].z / 128.0;
                    const double across = hypot(x, z);
                    if (s > 0 || row > 0) worst = fmax(worst, fabs(across - before[side][k]));
                    before[side][k] = across, most = fmax(most, across);
                }
            }
    }
    CHECK(most > 40);   /* the far bank is still reached */
    CHECK(worst < 4);
    if (worst >= 4) fprintf(stderr, "rows apart by %.1f m\n", worst);
    free(draped), free(template), free(nodes);
}

static void test_rows_do_not_twist_apart(void)
{
    static Road road;
    rows_stay_together((TrackGenGround){uneven_cutting, NULL, 0}, &road);
}

/* level ground, where the template's spacing stays, on one half; a far cutting, where the points move, on the other */
static int level_and_far_cutting(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = x < 300 ? 0 : cutting_height(d - 16);
    return d <= 60;
}

/* rows that move their points go back little by little to the template's spacing where they meet rows that keep it */
static void test_moved_rows_meet_kept_rows_without_a_twist(void)
{
    static Road road;
    rows_stay_together((TrackGenGround){level_and_far_cutting, NULL, 0}, &road);
}

/* level ground on one half of the ring, a cutting along the other (the oval runs from x 0 to 600) */
static int half_cutting(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = x < 300 ? 0 : cutting_height(d);
    return d <= 80;
}

/* a template's wall (two points all but at one place) stays in the rows that keep the template's spacing, whatever the rows beside them want */
static void test_a_walls_two_points_stay_together(void)
{
    static const int WALL_STEPS[4] = { 1280, 26, 6656, 1280 };
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    steps = WALL_STEPS;
    uint8_t *template = template_tri(&size), *draped = NULL;
    steps = EVEN_STEPS;
    Road road = {nodes, count};
    const TrackGenGround ground = {half_cutting, &road, 0};
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    int flat = 0, spread = 0;
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row) {
            if (unit(nodes[4 * s + row].position[0]) > 299) continue;   /* the level half, up to where the cutting starts */
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                ++flat;
                spread += hypot(points[2].x, points[2].z) / 128.0 > 1;
            }
        }
    }
    CHECK(flat > 20);
    CHECK(spread == 0);
    free(draped), free(template), free(nodes);
}

/* a ledge: level to 7 m from the road's centre, up to 10 m high at 17 m, where the ground ends */
static double ledge_height(double d) { return d < 7 ? 0 : d < 17 ? d - 7 : 10; }
static int ledge(void *context, double x, double z, double near_y, double *y)
{
    const double d = from_the_road(context, x, z);
    (void)near_y;
    *y = ledge_height(d);
    return d <= 18;
}

/* ground that ends before the template's shoulder stands (25 m): the shoulder moves in too */
static void test_the_shoulder_moves_in_where_the_ground_ends(void)
{
    static const int far_shoulder[4] = {640, 2560, 6656, 1280};
    const double worst = off_the_shape(far_shoulder, (TrackGenGround){ledge, NULL, 0}, ledge_height, 1, 17);
    CHECK(worst > 0 && worst < 1.2);
}

/* the land falls 10 m past the road's edge, and beside nodes 40 to 42 there is none at all; `context`: the road */
static int holed_drop(void *context, double x, double z, double near_y, double *y)
{
    const Road *road = context;
    const double d = from_the_road(road, x, z);
    int nearest = 0;
    for (int i = 1; i < road->count; ++i)
        if (hypot(x - unit(road->nodes[i].position[0]), z - unit(road->nodes[i].position[2]))
            < hypot(x - unit(road->nodes[nearest].position[0]), z - unit(road->nodes[nearest].position[2])))
            nearest = i;
    (void)near_y;
    *y = d < 6 ? 0 : -10;
    return d < 6 || nearest < 40 || nearest > 42;
}

static double dropped(double d) { (void)d; return -10; }

/* a few rows beside a hole in the ground hang as the rows around them do, not level with the road between two that drop */
static void test_a_hole_in_the_ground_is_bridged(void)
{
    const double worst = off_the_shape(EVEN_STEPS, (TrackGenGround){holed_drop, NULL, 0}, dropped, 2, 20);
    CHECK(worst < 0.5);
}

/* a ground that says it is all there is: no side runs on past its end, and the last point stands on it */
static void test_ground_that_is_all_there_is_ends_the_strip(void)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    uint8_t *template = template_tri(&size), *draped = NULL;
    Road road = {nodes, count};
    const TrackGenGround ground = {ledge, &road, 1};
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    double nearest_end = INFINITY, farthest_end = 0, worst = 0;
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row)
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                const int32_t *at = nodes[4 * s + row].position;
                double x = unit(at[0]) + segment.rows[row].middle.x / 128.0, z = unit(at[2]) + segment.rows[row].middle.z / 128.0;
                double y = segment.rows[row].middle.y / 128.0;
                for (int k = 0; k < 5; ++k) x += points[k].x / 128.0, y += points[k].y / 128.0, z += points[k].z / 128.0;
                const double d = from_the_road(&road, x, z);
                nearest_end = fmin(nearest_end, d), farthest_end = fmax(farthest_end, d);
                worst = fmax(worst, fabs(y - ledge_height(d)));
            }
    }
    CHECK(nearest_end > 17.9 && farthest_end < 19.5);   /* just past the ground: the end takes none of its baked light, so what stands beyond is lit as before */
    CHECK(worst < 1.2);
    if (!(nearest_end > 17.9 && farthest_end < 19.5 && worst < 1.2)) printf("ends %.1f..%.1f m, off %.2f\n", nearest_end, farthest_end, worst);
    free(draped), free(template), free(nodes);
}

/* ground near the road at height 12, then none, then another road's hill at 40; `context`: the ring's nodes */
static int far_hill(void *context, double x, double z, double near_y, double *y)
{
    const Road *road = context;
    double nearest = 1e9;
    (void)near_y;
    for (int i = 0; i < road->count; ++i)
        nearest = fmin(nearest, hypot(x - unit(road->nodes[i].position[0]), z - unit(road->nodes[i].position[2])));
    *y = nearest < 12 ? 12 : 40;
    return nearest < 12 || nearest > 22;
}

/* a strip never reaches across a gap in the ground: beyond it the points run level, but no higher than 8 m over the road */
static void test_ground_ends_at_a_gap(void)
{
    static TracePoint p[64];
    const int n = oval(300, 200, 24, 0, p);
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err;
    CHECK(ring(p, n, NULL, 0, &nodes, &count, &err));
    size_t size, len = 0;
    uint8_t *template = template_tri(&size), *draped = NULL;
    Road road = {nodes, count};
    const TrackGenGround ground = {far_hill, &road, 0};
    CHECK(track_generate_ring_ground(nodes, count, template, size, &ground, &draped, &len, &err));
    Tri tri;
    const int opened = draped != NULL && tri_open(&tri, draped, len) == TRI_OK;
    CHECK(opened);
    int high = 0, low = 0, narrow = 0;
    for (uint32_t s = 0; opened && s < tri.segment_count; ++s) {
        TriSegment segment;
        tri_segment(&tri, s, &segment);
        for (int row = 0; row < 4; ++row)
            for (int side = 0; side < 2; ++side) {
                const TriPoint *points = side ? segment.rows[row].left : segment.rows[row].right;
                double y = unit(nodes[4 * s + row].position[1]) + segment.rows[row].middle.y / 128.0;
                for (int k = 0; k < 5; ++k) {
                    y += points[k].y / 128.0;
                    high += y > 12.5;
                    low += k >= 2 && fabs(y - unit(nodes[4 * s + row].position[1]) - 8) > 0.1;
                    narrow += k >= 2 && points[k].x == 0 && points[k].z == 0;
                }
            }
    }
    CHECK_EQ_INT(high, 0);
    CHECK_EQ_INT(low, 0);
    CHECK_EQ_INT(narrow, 0);
    free(draped), free(template), free(nodes);
}

int main(void)
{
    test_ground_ends_at_a_gap();
    test_ground_that_is_all_there_is_ends_the_strip();
    test_ground_reaches_inside_a_curve();
    test_laid_over_ground();
    test_points_follow_the_grounds_shape();
    test_the_ground_by_the_road_is_not_lifted();
    test_a_far_neighbour_does_not_lift_the_ground_by_the_road();
    test_rows_do_not_twist_apart();
    test_moved_rows_meet_kept_rows_without_a_twist();
    test_a_walls_two_points_stay_together();
    test_the_shoulder_moves_in_where_the_ground_ends();
    test_a_hole_in_the_ground_is_bridged();
    test_square_and_oval_close();
    test_heights_meet();
    test_keys_go_round();
    test_ring_faults();
    test_ring_segments();
    return TEST_REPORT();
}
