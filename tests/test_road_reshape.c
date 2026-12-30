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

static void test_width_set(void)
{
    RoadReshapeList list = { 0 };
    ExchangeError err;
    const char *text = "first\tat\tlast\tdx\tdz\nwidth\t30\t60\t14\nwidth\t40\t45\t8\n";
    CHECK_EQ_INT(road_reshape_parse(text, strlen(text), &list, &err), 1);
    CHECK_EQ_INT(list.width_count, 2);
    char out[512];
    CHECK_EQ_INT((int)road_reshape_format(&list, out, sizeof out), (int)strlen(text));
    CHECK(strcmp(out, text) == 0);
    const char *bad = "first\tat\tlast\tdx\tdz\nwidth\t30\t60\t31\n";
    RoadReshapeList other = { 0 };
    CHECK(!road_reshape_parse(bad, strlen(bad), &other, &err));

    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    memcpy(tri, base, size);
    RoadReshapeReport report;
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK(report.moved > 0);
    CHECK(width_of(base, 31) == 10.0);
    CHECK(width_of(tri, 31) == 14.0);
    CHECK(width_of(tri, 42) == 8.0);
    CHECK(width_of(tri, 26) > 10.0 && width_of(tri, 26) < 14.0);
    CHECK_MEM(tri + TRI_NODES_OFFSET + 10 * TRI_NODE_SIZE, base + TRI_NODES_OFFSET + 10 * TRI_NODE_SIZE, TRI_NODE_SIZE);
    /* a circuit's last node is next to its first: a width set at the join eases across it */
    Tri t;
    memcpy(tri, base, size);
    tri[4] = 1;
    CHECK_EQ_INT(tri_open(&t, tri, size), TRI_OK);
    CHECK(tri_is_circuit(&t));
    const int last = (int)t.node_count - 1;
    RoadReshapeList ring = { 0 };
    ring.width_count = 1;
    ring.width[0] = (RoadWidth){ 0, 20, 14.0 };
    CHECK_EQ_INT(apply(tri, size, &ring, &report, &err), 1);
    CHECK(width_of(tri, last - 3) > 10.0 && width_of(tri, last - 3) < 14.0);
    ring.width[0] = (RoadWidth){ last - 20, last, 14.0 };
    memcpy(tri, base, size);
    tri[4] = 1;
    CHECK_EQ_INT(apply(tri, size, &ring, &report, &err), 1);
    CHECK(width_of(tri, 3) > 10.0 && width_of(tri, 3) < 14.0);
    /* a width too great for the road's own edge is refused, the road untouched */
    list.width_count = 1;
    list.width[0].metres = 40;
    memcpy(tri, base, size);
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK_MEM(tri, base, size);
    free(tri);
    free(base);
}

static void test_text(void)
{
    RoadReshapeList list = { 2, { { 30, 60, 90, 8.5, -2.25, 0, 0, 0 }, { 100, 104, 110, 0.0, 3.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } }, got;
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

/* segment s of the base carries s in its first texture byte and its speed byte, so a spliced road says where each of its segments came from */
static void mark_segments(uint8_t *tri, size_t size)
{
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, size), TRI_OK);
    for (uint32_t s = 0; s < t.segment_count; ++s) {
        tri[t.terrain_offset + (size_t)s * TRI_SEGMENT_SIZE + 0x0e] = (uint8_t)s;
        tri[TRI_SPEEDS_OFFSET + 3 * s] = (uint8_t)(s + 1);
    }
}

static void put_scenery(uint8_t *tri, size_t size, int i, int node, int x)
{
    uint8_t *s = scenery_of(tri, size, i);
    put_u32(s, (uint32_t)node), s[4] = 1, put_i16(s + 10, x), put_i16(s + 12, 100), put_i16(s + 14, 0);
}

/* the segments of `out` are those of the base in `from`, in order (their texture mark, their speed, the rows' bytes when `rows_too`) */
static void check_segments_from(const uint8_t *out, size_t out_size, const uint8_t *base, size_t size, const int *from, int count, int rows_too)
{
    Tri t, b;
    CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
    CHECK_EQ_INT(tri_open(&b, base, size), TRI_OK);
    CHECK_EQ_INT((int)t.segment_count, count);
    if ((int)t.segment_count != count) return;
    for (int s = 0; s < count; ++s) {
        const uint8_t *got = out + t.terrain_offset + (size_t)s * TRI_SEGMENT_SIZE;
        const uint8_t *was = base + b.terrain_offset + (size_t)from[s] * TRI_SEGMENT_SIZE;
        CHECK_EQ_INT(got[0x0e], from[s]);
        CHECK_EQ_INT(out[TRI_SPEEDS_OFFSET + 3 * s], from[s] + 1);
        if (rows_too) CHECK_MEM(got, was, TRI_SEGMENT_SIZE);
    }
    CHECK_EQ_INT(out[TRI_SPEEDS_OFFSET + 3 * count], 0);
}

static uint8_t *splice(const uint8_t *tri, size_t size, const RoadReshapeList *list, size_t *out_size)
{
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    *out_size = 0;
    if (!road_reshape_splice(tri, size, list, &out, out_size, &err)) fprintf(stderr, "%s\n", err.message);
    return out;
}

static void test_splice_text_and_index(void)
{
    static const char text[] = "first\tat\tlast\tdx\tdz\ncut\t80\t12\ninsert\t40\t8\n10\t25\t40\t3\t0\n";
    RoadReshapeList list, got;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(road_reshape_parse(text, sizeof text - 1, &list, &err), 1);
    CHECK_EQ_INT(list.count, 1);
    CHECK_EQ_INT(list.splice_count, 2);
    CHECK(list.splice[0].at == 80 && list.splice[0].nodes == -12 && list.splice[1].at == 40 && list.splice[1].nodes == 8);
    char again[512];
    const size_t len = road_reshape_format(&list, again, sizeof again);
    CHECK(len > 0);
    CHECK_EQ_INT(road_reshape_parse(again, len, &got, &err), 1);
    CHECK(got.count == 1 && got.splice_count == 2 && got.splice[0].nodes == -12 && got.splice[1].at == 40 && got.splice[1].nodes == 8);
    static const char *const bad[] = { "first\tat\tlast\tdx\tdz\ncut\t80\n", "first\tat\tlast\tdx\tdz\ninsert\t40\t-8\n",
                                       "first\tat\tlast\tdx\tdz\ncut\t80\t8\t1\n", "cut\t80\t8\n" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) CHECK_EQ_INT(road_reshape_parse(bad[i], strlen(bad[i]), &got, &err), 0);

    CHECK_EQ_INT(road_reshape_built_index(&list, 0), 0);
    CHECK_EQ_INT(road_reshape_built_index(&list, 39), 39);
    CHECK_EQ_INT(road_reshape_built_index(&list, 40), 48);   /* the copy of 32..39 goes in before 40 */
    CHECK_EQ_INT(road_reshape_built_index(&list, 79), 87);
    CHECK_EQ_INT(road_reshape_built_index(&list, 80), -1);
    CHECK_EQ_INT(road_reshape_built_index(&list, 91), -1);
    CHECK_EQ_INT(road_reshape_built_index(&list, 92), 88);
    CHECK_EQ_INT(road_reshape_built_index(&list, 120), 116);
}

/* cut and insert on a straight road: the road closes up or grows by whole segments, each node 6 m on, the scenery follows its node */
static void test_splice_straight(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    mark_segments(tri, size);
    put_scenery(tri, size, 0, 10, 100), put_scenery(tri, size, 1, 34, 150), put_scenery(tri, size, 2, 44, 200), put_scenery(tri, size, 3, 100, 300);
    put_scenery(tri, size, 4, NODES - 1, 400);

    RoadReshapeList list = { 0 };
    list.splice_count = 1;
    list.splice[0] = (RoadSplice){ 40, -12 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[27];
        for (int s = 0; s < 27; ++s) from[s] = s < 10 ? s : s + 3;
        check_segments_from(out, out_size, tri, size, from, 27, 1);
        for (int i = 0; i <= 108; ++i) {
            const TriNode n = node_of(out, out_size, i);
            CHECK(fabs(metres(n.position.z) - i * SPACING) < 0.001 && fabs(metres(n.position.x)) < 0.001 && n.orientation == 0);
        }
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, 4);   /* node 44's went with the cut */
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 0)), 10);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 2)), 88);
        CHECK_EQ_INT(get_i16(scenery_of(out, out_size, 2) + 10), 300);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 3)), 108);
    }
    free(out);

    list.splice[0] = (RoadSplice){ 40, 8 };
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[32];
        for (int s = 0; s < 32; ++s) from[s] = s < 10 ? s : s - 2;   /* 10 and 11 are copies of 8 and 9 */
        check_segments_from(out, out_size, tri, size, from, 32, 1);
        for (int i = 0; i <= 128; ++i) CHECK(fabs(metres(node_of(out, out_size, i).position.z) - i * SPACING) < 0.001);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        static const int at[] = { 10, 34, 42, 52, 108, 128 };   /* node 34 is in the repeated 32..39: its copy at 42, the records still in node order */
        CHECK_EQ_INT((int)t.scenery_count, 6);
        for (int i = 0; i < 6 && t.scenery_count == 6; ++i) CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, i)), at[i]);
        CHECK_EQ_INT(get_i16(scenery_of(out, out_size, 2) + 10), 150);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);

    for (int i = 0; i < TRI_SCENERY_NARROW; ++i) put_scenery(tri, size, i, 34, i);   /* a full table, as the CD's nearly are: the copy widens it */
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, 2 * TRI_SCENERY_NARROW);
        CHECK_EQ_INT((int)t.scenery_slots, TRI_SCENERY_MAX);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 2 * TRI_SCENERY_NARROW - 1)), 42);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);

    CHECK(tri_widen_scenery(&tri, &size));
    for (int i = 0; i < TRI_SCENERY_MAX; ++i) put_scenery(tri, size, i, 34, i);   /* past the widest there is no room */
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, TRI_SCENERY_MAX);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), TRI_SCENERY_MAX);
    }
    free(out);
    free(tri);
}

/* in a bend: the road after a splice is moved as one rigid piece onto the join, so each node keeps its base neighbour's distance and turn, its rows and
 * scenery turned with it */
static void check_rigid(const uint8_t *out, size_t out_size, const uint8_t *base, size_t size, const int *source, int count)
{
    for (int j = 1; j <= count; ++j) {
        const int i = source[j], before = source[j - 1];
        const TriNode a = node_of(out, out_size, j - 1), b = node_of(out, out_size, j);
        /* the base step that ends where this one does: i-1 to i (at a cut's join, the step into the cut's first node) */
        const int step = before == i - 1 ? i : before + 1;
        const TriNode c = node_of(base, size, step - 1), d = node_of(base, size, step);
        const double apart = hypot(metres(b.position.x - a.position.x), metres(b.position.z - a.position.z));
        const double was = hypot(metres(d.position.x - c.position.x), metres(d.position.z - c.position.z));
        CHECK(fabs(apart - was) < 0.002);
        CHECK(abs((b.position.y - a.position.y) - (d.position.y - c.position.y)) <= 1);
        CHECK(abs(((b.orientation - a.orientation - (d.orientation - c.orientation)) + 0x6000) % 0x4000 - 0x2000) <= 1);
        }
    for (int j = 0; j < count; ++j) {
        const int i = source[j];
        if (i < 0) continue;
        const TriNode n = node_of(out, out_size, j), b = node_of(base, size, i);
        const int turn = (n.orientation - b.orientation) & 0x3fff;
        const uint8_t *got = row_of((uint8_t *)out, out_size, j), *was = row_of((uint8_t *)base, size, i);
        const double c = cos(radians(turn)), s = sin(radians(turn));
        const int x = get_i16(was + 6), z = get_i16(was + 10);
        CHECK(fabs(get_i16(got + 6) - (x * c + z * s)) <= 1.0 && fabs(get_i16(got + 10) - (z * c - x * s)) <= 1.0);
        CHECK(fabs(n.z_orientation - (b.z_orientation * c + b.x_orientation * s)) <= 1.0);
    }
}

static void test_splice_in_a_bend(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    for (int i = 0; i <= 120; ++i) put_u32(tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE + 12, (uint32_t)(i * i * 500));   /* a climb, steeper and steeper */
    const RoadReshapeList bend = { 1, { { 30, 60, 90, 25.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };
    RoadReshapeReport report;
    ExchangeError err;
    CHECK_EQ_INT(apply(tri, size, &bend, &report, &err), 1);

    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = (RoadSplice){ 48, -8 };
    list.splice[1] = (RoadSplice){ 80, 12 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int source[125], j = 0;
        for (int i = 0; i < 48; ++i) source[j++] = i;
        for (int i = 56; i < 80; ++i) source[j++] = i;
        for (int i = 68; i < 80; ++i) source[j++] = i;
        for (int i = 80; i <= 120; ++i) source[j++] = i;
        CHECK_EQ_INT(j, 125);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.node_count, 124);
        check_rigid(out, out_size, tri, size, source, 124);
        /* the cut's join: the node after it stands where the first cut node stood, heading as it did */
        const TriNode got = node_of(out, out_size, 48), was = node_of(tri, size, 48);
        CHECK(abs(got.position.x - was.position.x) < 100 && abs(got.position.z - was.position.z) < 100 && got.orientation == was.orientation);
    }
    free(out);
    free(tri);
}

static void refused(const uint8_t *tri, size_t size, RoadSplice a, RoadSplice b, const char *why)
{
    RoadReshapeList list = { 0 };
    list.splice_count = b.nodes != 0 ? 2 : 1;
    list.splice[0] = a, list.splice[1] = b;
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(road_reshape_splice(tri, size, &list, &out, &out_size, &err), 0);
    CHECK(out == NULL);
    if (strstr(err.message, why) == NULL) { fprintf(stderr, "want \"%s\", got \"%s\"\n", why, err.message); CHECK(0); }
    free(out);
}

static void test_splice_refusals(void)
{
    size_t size = 0, long_size = 0;
    uint8_t *tri = road(SPACING, &size), *big = road_of(310, SPACING, &long_size);
    CHECK(tri != NULL && big != NULL);
    if (tri != NULL && big != NULL) {
        const RoadSplice none = { 0, 0 };
        refused(tri, size, (RoadSplice){ 42, -8 }, none, "whole segments");
        refused(tri, size, (RoadSplice){ 40, 6 }, none, "whole segments");
        refused(tri, size, (RoadSplice){ 0, -8 }, none, "first segment");
        refused(tri, size, (RoadSplice){ 116, -8 }, none, "ends at node 120");
        refused(tri, size, (RoadSplice){ 8, 12 }, none, "before node 8");
        refused(tri, size, (RoadSplice){ 124, 8 }, none, "ends at node 120");
        refused(tri, size, (RoadSplice){ 40, -12 }, (RoadSplice){ 56, 8 }, "overlap");
        refused(tri, size, (RoadSplice){ 8, -92 }, none, "segments");
        refused(big, long_size, (RoadSplice){ 1240, 1160 }, none, "segments");
        tri[4] = 16;   /* a circuit: its ring is a power of two */
        refused(tri, size, (RoadSplice){ 40, -8 }, none, "circuit");
    }
    free(tri);
    free(big);
}

/* the node numbers of a built light or places file follow the splices; a line all cut goes, the rest of a line stays as written */
static void test_splice_lines(void)
{
    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = (RoadSplice){ 80, -12 };
    list.splice[1] = (RoadSplice){ 40, 8 };
    static const char text[] = "# tunnel 40 96\ntrack MYROAD1\ntunnel 32 96 lit\r\nsnow 1\nsnow_map 40 80\ntime A\n  sun 150 20 55\n  tunnel_look 90 ff0000\n"
                               "  tunnel_look 40 96 120\n  paint 40 0 0 0 0 0 0 0 0 0 0 9\n  paint 84 5 0 0 0 0 0 0 0 0 0 0\n  lamp 40 150\n  lamp 84 150 ff2000 8\n  brightness 80 90 50\n  tone 0 8 1\n  rows 88 100 1 2 3\n"
                               "canyon 84 120\npresent 40 80\ncar_dim 92 116";
    static const char want[] = "# tunnel 40 96\ntrack MYROAD1\ntunnel 32 92 lit\r\nsnow 1\nsnow_map 40 80\ntime A\n  sun 150 20 55\n  tunnel_look 90 ff0000\n"
                               "  tunnel_look 48 92 120\n  paint 48 0 0 0 0 0 0 0 0 0 0 9\n  lamp 48 150\n  tone 0 8 1\n  rows 88 96 1 2 3\n"
                               "canyon 88 116\npresent 40 80\ncar_dim 88 112";
    size_t len = 0;
    char *got = road_reshape_remap(&list, text, sizeof text - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof want - 1 || memcmp(got, want, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a lamp or paint line of the repeated stretch (32..39) is in the copy too (40..47), with the rest of its line */
    static const char lit[] = "time A\n  lamp 36 150 ff2000 8\n  paint 36 1 2 3\n  lamp 40 90";
    static const char both[] = "time A\n  lamp 36 150 ff2000 8\n  lamp 44 150 ff2000 8\n  paint 36 1 2 3\n  paint 44 1 2 3\n  lamp 48 90";
    got = road_reshape_remap(&list, lit, sizeof lit - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof both - 1 || memcmp(got, both, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a range over nodes of the repeated stretch is over the copy's too: joined where they touch, else a line each */
    static const char spans[] = "tunnel 32 39 lit\ntunnel 20 35\r\ntunnel 36 60 lit\ntime A\n  tone 34 36 1\n  brightness 20 60 50\n  rows 30 33 1 2 3";
    static const char spanned[] = "tunnel 32 47 lit\ntunnel 20 35\r\ntunnel 40 43\r\ntunnel 36 39 lit\ntunnel 44 68 lit\ntime A\n  tone 34 36 1\n  tone 42 44 1\n"
                                  "  brightness 20 68 50\n  rows 30 33 1 2 3\n  rows 40 41 1 2 3";
    got = road_reshape_remap(&list, spans, sizeof spans - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof spanned - 1 || memcmp(got, spanned, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a time takes 64 lines of a kind: where the copies do not fit, no range is copied and the game still reads the file */
    char full[64 * 32 + 16];
    size_t n = (size_t)snprintf(full, sizeof full, "time A\n");
    for (int i = 0; i < 64; ++i) n += (size_t)snprintf(full + n, sizeof full - n, "brightness 34 36 50\n");
    got = road_reshape_remap(&list, full, n, &len);
    CHECK(got != NULL);
    if (got != NULL) CHECK(len == n && memcmp(got, full, n) == 0);
    free(got);
}

/* the same stretch repeated twice (Repeat pressed again): two copies one after the other, scenery, lamps and ranges in each */
static void test_splice_twice(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    mark_segments(tri, size);
    put_scenery(tri, size, 0, 34, 150), put_scenery(tri, size, 1, 44, 200);
    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = list.splice[1] = (RoadSplice){ 40, 8 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[34];
        for (int s = 0; s < 34; ++s) from[s] = s < 10 ? s : s < 12 ? s - 2 : s - 4;   /* 10, 11 and 12, 13 are copies of 8 and 9 */
        check_segments_from(out, out_size, tri, size, from, 34, 1);
        for (int i = 0; i <= 136; ++i) CHECK(fabs(metres(node_of(out, out_size, i).position.z) - i * SPACING) < 0.001);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        static const int at[] = { 34, 42, 50, 60 };
        CHECK_EQ_INT((int)t.scenery_count, 4);
        for (int i = 0; i < 4 && t.scenery_count == 4; ++i) CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, i)), at[i]);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);
    free(tri);

    static const char lines[] = "texture_gain 36 2\nas_painted 36 60\ntime A\n  lamp 36 150 ff2000 8\ntunnel 32 39 lit\nbrightness 20 60 50\ntunnel 36 60 lit";
    static const char want[] = "texture_gain 36 2\nas_painted 36 39\nas_painted 44 47\nas_painted 52 76\ntime A\n  lamp 36 150 ff2000 8\n  lamp 44 150 ff2000 8\n  lamp 52 150 ff2000 8\ntunnel 32 55 lit\nbrightness 20 76 50\ntunnel 36 39 lit\ntunnel 44 47 lit\ntunnel 52 76 lit";
    size_t len = 0;
    char *got = road_reshape_remap(&list, lines, sizeof lines - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof want - 1 || memcmp(got, want, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);
}

/* the CD's stages end in a closing node of zeros: a copy at the road's end joins the last real node, and the closing node stays zeros */
static void test_splice_zero_closing_node(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    static const uint8_t zeros[TRI_NODE_SIZE];
    memset(tri + TRI_NODES_OFFSET + (size_t)(NODES - 1) * TRI_NODE_SIZE, 0, TRI_NODE_SIZE);
    static const RoadSplice cases[] = { { NODES - 1, 8 }, { 40, 8 }, { 40, -12 }, { NODES - 1 - 12, -12 } };
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        RoadReshapeList list = { 0 };
        list.splice_count = 1;
        list.splice[0] = cases[c];
        uint8_t *out = splice(tri, size, &list, &out_size);
        CHECK(out != NULL);
        if (out == NULL) continue;
        const int nodes = NODES - 1 + cases[c].nodes;
        for (int i = 0; i < nodes; ++i) {
            const TriNode n = node_of(out, out_size, i);
            CHECK(fabs(metres(n.position.z) - i * SPACING) < 0.001 && fabs(metres(n.position.x)) < 0.001 && n.orientation == 0);
        }
        CHECK_MEM(out + TRI_NODES_OFFSET + (size_t)nodes * TRI_NODE_SIZE, zeros, TRI_NODE_SIZE);
        free(out);
    }
    free(tri);
}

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
