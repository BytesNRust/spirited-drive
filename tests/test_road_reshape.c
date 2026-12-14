/* The pinned stretch reshape (formats/road_reshape.h) on a straight road of 6 m nodes heading along +z, built by the track generator from a synthetic
 * template: what stays, what follows the road, the limits, the terrain inside a curve and the list's text. */
#include "formats/road_reshape.h"
#include "formats/track_gen.h"
#include "formats/tri.h"
#include "fake_tri.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

enum { SEGMENTS = 30, NODES = SEGMENTS * 4 + 1, ROW_BASE = 0x18, ROW = 66 };
#define SPACING 6.0

static int get_i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static void put_i16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

static uint8_t *road(double spacing, size_t *size)   /* the template goes through a file in the test's folder */
{
    const char *path = "road_reshape_template.tri";
    if (!fake_tri_write(path, SEGMENTS)) return NULL;
    FILE *f = fopen(path, "rb");
    uint8_t *tmpl = malloc(1 << 20);
    const size_t n = f != NULL && tmpl != NULL ? fread(tmpl, 1, 1 << 20, f) : 0;
    if (f != NULL) fclose(f);
    remove(path);
    static TrackGenNode nodes[NODES];
    memset(nodes, 0, sizeof nodes);
    for (int i = 0; i < NODES; ++i) {
        nodes[i].width = 40;
        nodes[i].position[2] = (int32_t)lround(i * spacing * 65536.0);
    }
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    if (!track_generate_nodes(nodes, NODES, tmpl, n, &out, size, &err)) fprintf(stderr, "%s\n", err.message);
    free(tmpl);
    return out;
}

static uint8_t *row_of(uint8_t *tri, size_t size, int node)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return NULL;
    return tri + t.terrain_offset + (size_t)(node / 4) * TRI_SEGMENT_SIZE + ROW_BASE + ROW * (node % 4);
}

static uint8_t *scenery_of(uint8_t *tri, size_t size, int i)
{
    Tri t;
    if (tri_open(&t, tri, size) != TRI_OK) return NULL;
    return tri + t.scenery_offset + (size_t)i * TRI_SCENERY_SIZE;
}

static TriNode node_of(const uint8_t *tri, size_t size, int i)
{
    Tri t;
    TriNode n;
    memset(&n, 0, sizeof n);
    if (tri_open(&t, tri, size) == TRI_OK) tri_node(&t, (uint32_t)i, &n);
    return n;
}

static double metres(int32_t v) { return v / 65536.0; }
static double radians(int angle14) { return angle14 / 16384.0 * 2 * 3.14159265358979323846; }

static int apply(uint8_t *tri, size_t size, const RoadReshapeList *list, RoadReshapeReport *report, ExchangeError *err)
{
    memset(err, 0, sizeof *err);
    return road_reshape_apply(tri, size, list, NULL, report, err);
}

static void test_stays_and_follows(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    /* a scenery record beside node 50 (inside), one beside node 10 (outside) */
    uint8_t *s = scenery_of(base, size, 0);
    put_u32(s, 50), s[4] = 1, s[5] = 7, put_i16(s + 10, 2560), put_i16(s + 12, 100), put_i16(s + 14, 0);
    s = scenery_of(base, size, 1);
    put_u32(s, 10), put_i16(s + 10, 2560);
    memcpy(tri, base, size);

    RoadReshapeReport report;
    ExchangeError err;
    RoadReshapeList list = { 0, { { 0 } } };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK_MEM(tri, base, size);
    CHECK_EQ_INT(report.moved, 0);
    CHECK_EQ_INT(report.tighter_node, -1);

    list.count = 1;
    list.edit[0] = (RoadReshape){ 30, 60, 90, 8.0, 0.0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK_EQ_INT(report.moved, 59);
    CHECK_EQ_INT(report.tighter_node, -1);   /* 8 m over 360 m: a curve of 700 m, no matter to the computer drivers */
    for (int i = 0; i < NODES; ++i) {
        if (i > 30 && i < 90) continue;
        CHECK_MEM(tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, base + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, TRI_NODE_SIZE);
        if (i < NODES - 1) CHECK_MEM(row_of(tri, size, i), row_of(base, size, i), ROW);
    }
    const TriNode at = node_of(tri, size, 60), before = node_of(base, size, 60);
    CHECK(fabs(metres(at.position.x) - metres(before.position.x) - 8.0) < 0.001);
    CHECK_EQ_INT(at.position.y, before.position.y);
    CHECK_EQ_INT(at.position.z, before.position.z);
    CHECK_EQ_INT(at.orientation, 0);   /* the peak of the move: still heading along +z */

    const TriNode n = node_of(tri, size, 45), next = node_of(tri, size, 46), prev = node_of(tri, size, 44);
    const double want = atan2(metres(next.position.x - prev.position.x), metres(next.position.z - prev.position.z));
    CHECK(n.orientation > 0 && fabs(radians(n.orientation) - want) < 0.001);   /* turned towards +x */
    const TriNode flat = node_of(base, size, 45);
    const double length = hypot(flat.z_orientation, flat.x_orientation);
    CHECK(length > 1000);
    CHECK(fabs(n.z_orientation - cos(want) * length) < length * 0.002);
    CHECK(fabs(n.x_orientation + sin(want) * length) < length * 0.002);

    /* the row's points and the scenery beside a turned node turn with it */
    const uint8_t *row = row_of(tri, size, 45), *flat_row = row_of(base, size, 45);
    const double r = get_i16(flat_row + 6), d = radians(n.orientation);
    CHECK(fabs(get_i16(row + 6) - r * cos(d)) <= 1);
    CHECK(fabs(get_i16(row + 10) + r * sin(d)) <= 1);
    s = scenery_of(tri, size, 0);
    const double turn = radians(node_of(tri, size, 50).orientation);
    CHECK(turn > 0);
    CHECK(fabs(get_i16(s + 10) - 2560 * cos(turn)) <= 1);
    CHECK(fabs(get_i16(s + 14) + 2560 * sin(turn)) <= 1);
    CHECK_EQ_INT(get_i16(s + 12), 100);
    CHECK_EQ_INT(s[0], 50);
    CHECK_EQ_INT(s[5], 7);
    CHECK_MEM(scenery_of(tri, size, 1), scenery_of(base, size, 1), TRI_SCENERY_SIZE);

    /* two edits that cancel give the base */
    memcpy(tri, base, size);
    list.count = 2;
    list.edit[1] = (RoadReshape){ 30, 60, 90, -8.0, 0.0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK_MEM(tri, base, size);
    free(tri);
    free(base);
}

static void test_limits(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    memcpy(tri, base, size);
    RoadReshapeReport report;
    ExchangeError err;
    RoadReshapeList list = { 1, { { 40, 44, 48, 20.0, 0.0 } } };   /* 20 m aside over 4 nodes */
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "node ") != NULL);
    CHECK_MEM(tri, base, size);

    list.edit[0] = (RoadReshape){ 40, 44, 90, 0.0, 14.0 };   /* squeezed: the nodes after `at` crowd, those before spread past 10 m */
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "apart") != NULL);
    CHECK_MEM(tri, base, size);

    /* a shoulder 15 m past the edge, on a curve of under 30 m radius: past half of it */
    for (int i = 0; i < NODES - 1; ++i) put_i16(row_of(tri, size, i) + 6 * 2, 1920);
    uint8_t *wide = malloc(size);
    CHECK(wide != NULL);
    if (wide != NULL) memcpy(wide, tri, size);
    list.edit[0] = (RoadReshape){ 20, 32, 44, 30.0, 0.0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "shoulder") != NULL);
    if (wide != NULL) CHECK_MEM(tri, wide, size);
    free(wide);

    static const RoadReshape bad[] = { { -1, 5, 10, 1, 0 }, { 5, 6, 20, 1, 0 }, { 5, 18, 19, 1, 0 }, { 100, 110, NODES, 1, 0 } };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        list.edit[0] = bad[i];
        CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
        CHECK(strstr(err.message, "edit 1") != NULL);
    }
    free(tri);
    free(base);
}

typedef struct { int32_t x, y, z; } Vec3;

static void test_terrain_inside(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    /* every row: 10 m past the shoulder's end on both sides (points 3 and 8 of the row), 100 m on the next */
    for (int i = 0; i < NODES - 1; ++i) {
        uint8_t *r = row_of(base, size, i);
        put_i16(r + 6 * 3, 1280), put_i16(r + 6 * 4, 25600 - 1280);
        put_i16(r + 6 * 8, -1280), put_i16(r + 6 * 9, -(25600 - 1280));
    }
    memcpy(tri, base, size);
    RoadReshapeReport report;
    ExchangeError err;
    const RoadReshapeList list = { 1, { { 30, 50, 70, 30.0, 0.0 } } };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK(report.tighter_node > 30 && report.tighter_node < 70);
    int held = 0;
    for (int i = 32; i < 68; ++i) {
        const TriNode prev = node_of(tri, size, i - 1), n = node_of(tri, size, i), next = node_of(tri, size, i + 1);
        const double turn_in = remainder(radians(n.orientation - prev.orientation), radians(16384)), turn_out = remainder(radians(next.orientation - n.orientation), radians(16384));
        const double turn = fabs(turn_in) > fabs(turn_out) ? turn_in : turn_out;
        if (fabs(turn) < 0.02) continue;
        const uint8_t *r = row_of(tri, size, i);
        const double h = radians(n.orientation);
        double reach[2] = { 0, 0 };   /* right, left: across the road, metres */
        for (int p = 1; p <= 10; ++p) {
            const int side = p > 5;
            reach[side] += (get_i16(r + 6 * p) * cos(h) - get_i16(r + 6 * p + 4) * sin(h)) / 128.0;
        }
        const Vec3 a = { prev.position.x, n.position.x, next.position.x }, b = { prev.position.z, n.position.z, next.position.z };
        const double apart = fmin(hypot(metres(a.y - a.x), metres(b.y - b.x)), hypot(metres(a.z - a.y), metres(b.z - b.y)));
        const double radius = apart / fabs(turn), inside = fabs(reach[turn < 0]), outside = fabs(reach[turn > 0]);
        CHECK(inside <= 0.4 * radius * 1.1 + 0.5);
        CHECK(outside > 100.0);
        if (inside < 200.0) ++held;
    }
    CHECK(held > 5);
    free(tri);
    free(base);
}

enum { SPEEDS = 0x15B0C };

/* the CD's pace for a curve of `radius` metres, m/s */
static double pace_for(double radius)
{
    static const double at[][2] = { { 20.9, 30 }, { 50, 36 }, { 100, 42 }, { 150, 45 }, { 250, 48 }, { 500, 57 } };
    if (radius <= at[0][0]) return at[0][1];
    for (int i = 1; i < 6; ++i)
        if (radius < at[i][0]) return at[i - 1][1] + (at[i][1] - at[i - 1][1]) * (radius - at[i - 1][0]) / (at[i][0] - at[i - 1][0]);
    return 57;
}

/* the sharpest radius of a segment's nodes on the built road */
static double segment_radius(const uint8_t *tri, size_t size, int segment)
{
    double radius = 1e9;
    for (int i = 4 * segment; i < 4 * segment + 4; ++i)
        for (int at = i - 1; at <= i; ++at) {
            const TriNode a = node_of(tri, size, at), b = node_of(tri, size, at + 1);
            const double turn = fabs(remainder(radians(b.orientation - a.orientation), radians(16384)));
            if (turn == 0) continue;
            const double apart = hypot(metres(b.position.x - a.position.x), metres(b.position.z - a.position.z));
            if (apart / turn < radius) radius = apart / turn;
        }
    return radius;
}

/* The computer drivers slow only for the segments on a curve the edit closed; a speed set by hand and the other two bytes stay. */
static void test_speeds_on_closed_curves(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    for (int s = 0; s < SEGMENTS; ++s) base[SPEEDS + 3 * s] = 66, base[SPEEDS + 3 * s + 1] = 27, base[SPEEDS + 3 * s + 2] = 44;
    uint8_t made[3 * SEGMENTS];
    RoadReshapeReport report;
    ExchangeError err;
    const RoadReshapeList list = { 1, { { 30, 50, 70, 30.0, 0.0 } } };
    memcpy(tri, base, size);
    memset(&err, 0, sizeof err);
    CHECK_EQ_INT(road_reshape_apply(tri, size, &list, base + SPEEDS, &report, &err), 1);
    memcpy(made, tri + SPEEDS, sizeof made);
    int lowered = 0;
    for (int s = 0; s < SEGMENTS; ++s) {
        CHECK_EQ_INT(made[3 * s + 1], 27);
        CHECK_EQ_INT(made[3 * s + 2], 44);
        const double radius = segment_radius(tri, size, s);
        if (radius < 450) {   /* clearly closed */
            CHECK(abs(made[3 * s] - (int)lround(pace_for(radius))) <= 1);
            ++lowered;
        } else if (radius > 550) {
            CHECK_EQ_INT(made[3 * s], 66);
        }
    }
    CHECK(lowered >= 3);
    CHECK(report.slowed >= lowered);
    CHECK_EQ_INT(report.kept_node, -1);

    /* a speed set by hand (not the base's) stays, and is named; one already under the curve's pace stays */
    int first = -1, second = -1;
    for (int s = 0; s < SEGMENTS; ++s)
        if (made[3 * s] < 66) {
            if (first < 0) first = s;
            else if (second < 0) second = s;
        }
    CHECK(second >= 0);
    if (second >= 0) {
        memcpy(tri, base, size);
        tri[SPEEDS + 3 * first] = 80;
        tri[SPEEDS + 3 * second] = 20;
        uint8_t speeds[3 * SEGMENTS];
        memcpy(speeds, base + SPEEDS, sizeof speeds);
        speeds[3 * second] = 20;
        CHECK_EQ_INT(road_reshape_apply(tri, size, &list, speeds, &report, &err), 1);
        CHECK_EQ_INT(tri[SPEEDS + 3 * first], 80);
        CHECK_EQ_INT(tri[SPEEDS + 3 * second], 20);
        CHECK_EQ_INT(report.kept_node / 4, first);
    }

    /* a gentle bend changes no speed; a refused list none either */
    memcpy(tri, base, size);
    const RoadReshapeList gentle = { 1, { { 30, 60, 90, 8.0, 0.0 } } };
    CHECK_EQ_INT(road_reshape_apply(tri, size, &gentle, base + SPEEDS, &report, &err), 1);
    CHECK_MEM(tri + SPEEDS, base + SPEEDS, 3 * SEGMENTS);
    CHECK_EQ_INT(report.slowed, 0);
    free(tri);
    free(base);
}

static void test_text(void)
{
    RoadReshapeList list = { 2, { { 30, 60, 90, 8.5, -2.25 }, { 100, 104, 110, 0.0, 3.0 } } }, got;
    ExchangeError err = { { 0 } };
    char text[512];
    const size_t len = road_reshape_format(&list, text, sizeof text);
    CHECK(len > 0);
    CHECK_EQ_INT(road_reshape_parse(text, len, &got, &err), 1);
    CHECK_EQ_INT(got.count, 2);
    CHECK(got.edit[0].first == 30 && got.edit[0].at == 60 && got.edit[0].last == 90);
    CHECK(got.edit[0].dx == 8.5 && got.edit[0].dz == -2.25 && got.edit[1].dz == 3.0);
    CHECK_EQ_INT(road_reshape_format(&list, text, 8), 0);
    static const char bad[] = "# mine\nfirst\tat\tlast\tdx\tdz\n1\t5\t9\tfast\t0\n";
    CHECK_EQ_INT(road_reshape_parse(bad, sizeof bad - 1, &got, &err), 0);
    CHECK(strstr(err.message, "line 3") != NULL);
    static const char headless[] = "1\t5\t9\t1\t0\n";
    CHECK_EQ_INT(road_reshape_parse(headless, sizeof headless - 1, &got, &err), 0);
    CHECK(strstr(err.message, "line 1") != NULL);
    CHECK_EQ_INT(road_reshape_built_index(&list, 75), 75);
}

int main(void)
{
    test_stays_and_follows();
    test_limits();
    test_terrain_inside();
    test_speeds_on_closed_curves();
    test_text();
    return TEST_REPORT();
}
