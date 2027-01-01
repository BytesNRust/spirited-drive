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
static uint32_t fake_read_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_i16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

static uint8_t *road_of(int segments, double spacing, size_t *size)   /* the template goes through a file in the test's folder */
{
    const int count = segments * 4 + 1;
    const char *path = "road_reshape_template.tri";
    if (!fake_tri_write(path, SEGMENTS)) return NULL;
    FILE *f = fopen(path, "rb");
    uint8_t *tmpl = malloc(1 << 20);
    const size_t n = f != NULL && tmpl != NULL ? fread(tmpl, 1, 1 << 20, f) : 0;
    if (f != NULL) fclose(f);
    remove(path);
    static TrackGenNode nodes[TRACK_GEN_MAX_NODES];
    memset(nodes, 0, sizeof nodes);
    for (int i = 0; i < count; ++i) {
        nodes[i].width = 40;
        nodes[i].position[2] = (int32_t)lround(i * spacing * 65536.0);
    }
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    if (!track_generate_nodes(nodes, count, tmpl, n, &out, size, &err)) fprintf(stderr, "%s\n", err.message);
    free(tmpl);
    return out;
}

static uint8_t *road(double spacing, size_t *size) { return road_of(SEGMENTS, spacing, size); }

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
    RoadReshapeList list = { 0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK_MEM(tri, base, size);
    CHECK_EQ_INT(report.moved, 0);
    CHECK_EQ_INT(report.tighter_node, -1);

    list.count = 1;
    list.edit[0] = (RoadReshape){ 30, 60, 90, 8.0, 0.0, 0, 0, 0 };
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
    list.edit[1] = (RoadReshape){ 30, 60, 90, -8.0, 0.0, 0, 0, 0 };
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
    RoadReshapeList list = { 1, { { 40, 44, 48, 20.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };   /* 20 m aside over 4 nodes */
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "node ") != NULL);
    CHECK_MEM(tri, base, size);

    list.edit[0] = (RoadReshape){ 40, 44, 90, 0.0, 14.0, 0, 0, 0 };   /* squeezed: the nodes after `at` crowd, those before spread past 10 m */
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "apart") != NULL);
    CHECK_MEM(tri, base, size);

    /* a shoulder 15 m past the edge, on a curve of under 30 m radius: past half of it */
    for (int i = 0; i < NODES - 1; ++i) put_i16(row_of(tri, size, i) + 6 * 2, 1920);
    uint8_t *wide = malloc(size);
    CHECK(wide != NULL);
    if (wide != NULL) memcpy(wide, tri, size);
    list.edit[0] = (RoadReshape){ 20, 32, 44, 30.0, 0.0, 0, 0, 0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK(strstr(err.message, "shoulder") != NULL);
    if (wide != NULL) CHECK_MEM(tri, wide, size);
    free(wide);

    static const RoadReshape bad[] = { { -1, 5, 10, 1, 0, 0, 0, 0 }, { 5, 6, 20, 1, 0, 0, 0, 0 }, { 5, 18, 19, 1, 0, 0, 0, 0 }, { 100, 110, NODES, 1, 0, 0, 0, 0 } };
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
    const RoadReshapeList list = { 1, { { 30, 50, 70, 30.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };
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
    const RoadReshapeList list = { 1, { { 30, 50, 70, 30.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };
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
    const RoadReshapeList gentle = { 1, { { 30, 60, 90, 8.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };
    CHECK_EQ_INT(road_reshape_apply(tri, size, &gentle, base + SPEEDS, &report, &err), 1);
    CHECK_MEM(tri + SPEEDS, base + SPEEDS, 3 * SEGMENTS);
    CHECK_EQ_INT(report.slowed, 0);
    free(tri);
    free(base);
}

/* height, bank and width follow the same curve as the move: the road rises, tilts and widens at `at` and is untouched outside the stretch */
static void test_height_bank_width(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    /* objects' offsets are 1/256 m: one 20 m to the right of node 60, one 4 m to the right, on the road (5 m a side) */
    uint8_t *s = scenery_of(base, size, 0);
    put_u32(s, 60), put_i16(s + 10, 5120), put_i16(s + 12, 100), put_i16(s + 14, 0);
    s = scenery_of(base, size, 1);
    put_u32(s, 60), put_i16(s + 10, 1024), put_i16(s + 12, 0), put_i16(s + 14, 0);
    memcpy(tri, base, size);
    RoadReshapeReport report;
    ExchangeError err;
    RoadReshapeList list = { 0 };
    list.count = 1;
    list.edit[0] = (RoadReshape){ 30, 60, 90, 0.0, 0.0, 4.0, 10.0, 2.0 };
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK_EQ_INT(report.moved, 59);
    for (int i = 0; i < NODES; ++i) {
        if (i > 30 && i < 90) continue;
        CHECK_MEM(tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, base + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE, TRI_NODE_SIZE);
        if (i < NODES - 1) CHECK_MEM(row_of(tri, size, i), row_of(base, size, i), ROW);
    }
    const TriNode at = node_of(tri, size, 60), was = node_of(base, size, 60);
    CHECK(fabs(metres(at.position.y - was.position.y) - 4.0) < 0.001);
    CHECK_EQ_INT(at.position.x, was.position.x);
    CHECK_EQ_INT(at.position.z, was.position.z);
    CHECK(fabs(radians(at.slant_a) * 180 / 3.14159265358979323846 - 10.0) < 0.05);
    CHECK_EQ_INT(at.left_verge, was.left_verge + 8);   /* 2 m more road: 1 m a side, 8 units of 1/8 m */
    CHECK_EQ_INT(at.right_verge, was.right_verge + 8);
    CHECK_EQ_INT(at.left_barrier, was.left_barrier + 8);
    CHECK_EQ_INT(at.right_barrier, was.right_barrier + 8);
    /* the road climbs into the stretch and falls out of it */
    const TriNode up = node_of(tri, size, 45), down = node_of(tri, size, 75);
    const double rise = metres(node_of(tri, size, 46).position.y - node_of(tri, size, 44).position.y);
    CHECK(rise > 0 && fabs(tan(radians(up.slope)) - rise / (2 * SPACING)) < 0.005);
    CHECK(down.slope > 8192);   /* negative, stored as 14 bits */
    /* the right goes down and the left up; the edge is 1 m further out on both sides */
    const uint8_t *row = row_of(tri, size, 60), *flat = row_of(base, size, 60);
    const double right = get_i16(flat + 6) + 128, left = get_i16(flat + 6 * 6) - 128, tilt = 10.0 * 3.14159265358979323846 / 180;
    const double right_up = get_i16(flat + 8), left_up = get_i16(flat + 6 * 6 + 2);
    CHECK(fabs(get_i16(row + 6) - (right * cos(tilt) + right_up * sin(tilt))) <= 2);
    CHECK(fabs(get_i16(row + 8) - (right_up * cos(tilt) - right * sin(tilt))) <= 2);
    CHECK(fabs(get_i16(row + 6 * 6) - (left * cos(tilt) + left_up * sin(tilt))) <= 2);
    CHECK(fabs(get_i16(row + 6 * 6 + 2) - (left_up * cos(tilt) - left * sin(tilt))) <= 2);
    /* the object goes out with the edge and stays on the tilted ground; it rises with its node */
    s = scenery_of(tri, size, 0);
    CHECK(abs(get_i16(s + 10) - (5120 + 256)) <= 1);
    CHECK(fabs(get_i16(s + 12) - (100 - (5120 + 256) * sin(tilt))) <= 2);
    CHECK_EQ_INT(get_i16(s + 14), 0);
    s = scenery_of(tri, size, 1);
    CHECK_EQ_INT(get_i16(s + 10), 1024);   /* on the road: stays where it is across */
    free(tri);
    free(base);
}

static void test_height_bank_width_limits(void)
{
    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    memcpy(tri, base, size);
    static const struct { double dy, bank, width; const char *why; } no[] = {
        { 300, 0, 0, "climb" }, { -300, 0, 0, "climb" }, { 0, 50, 0, "bank" }, { 0, -50, 0, "bank" }, { 0, 0, 30, "wide" }, { 0, 0, -9, "narrow" },
    };
    for (size_t i = 0; i < sizeof no / sizeof no[0]; ++i) {
        RoadReshapeReport report;
        ExchangeError err;
        RoadReshapeList list = { 0 };
        list.count = 1;
        list.edit[0] = (RoadReshape){ 30, 60, 90, 0, 0, no[i].dy, no[i].bank, no[i].width };
        CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
        if (strstr(err.message, no[i].why) == NULL) { fprintf(stderr, "%zu: %s\n", i, err.message); CHECK(0); }
        CHECK_MEM(tri, base, size);
        CHECK_EQ_INT(report.moved, 0);
    }
    free(tri);
    free(base);
}

/* a line has five numbers, or eight with height, bank and width; a plain move is written as before */
static void test_height_bank_width_text(void)
{
    RoadReshapeList list = { 0 };
    ExchangeError err;
    const char *text = "first\tat\tlast\tdx\tdz\n4\t8\t12\t1\t2\n20\t24\t28\t0\t0\t1.5\t-3\t2\n";
    CHECK_EQ_INT(road_reshape_parse(text, strlen(text), &list, &err), 1);
    CHECK_EQ_INT(list.count, 2);
    CHECK(list.edit[0].dy == 0 && list.edit[0].bank == 0 && list.edit[0].width == 0);
    CHECK(list.edit[1].dy == 1.5 && list.edit[1].bank == -3 && list.edit[1].width == 2);
    char out[512];
    CHECK_EQ_INT((int)road_reshape_format(&list, out, sizeof out), (int)strlen(text));
    CHECK(strcmp(out, text) == 0);
    const char *bad = "first\tat\tlast\tdx\tdz\n4\t8\t12\t1\t2\t3\n";
    CHECK_EQ_INT(road_reshape_parse(bad, strlen(bad), &list, &err), 0);
}

/* the road's width typed for a stretch: every node of it has that width, the road eases into it over a few nodes on each side, a later line
 * wins over an earlier one, and the text keeps them */
static double width_of(const uint8_t *tri, int i)
{
    const uint8_t *node = tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
    return (node[0] + node[1]) / 8.0;
}

#include "road_reshape_splice.h"

int main(void)
{
    test_stays_and_follows();
    test_limits();
    test_terrain_inside();
    test_speeds_on_closed_curves();
    test_text();
    test_height_bank_width();
    test_height_bank_width_limits();
    test_height_bank_width_text();
    test_width_set();
    test_splice_text_and_index();
    test_splice_straight();
    test_splice_in_a_bend();
    test_splice_refusals();
    test_splice_lines();
    test_splice_twice();
    test_splice_zero_closing_node();
    return TEST_REPORT();
}
