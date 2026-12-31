/* road_redraw.h: a stretch of a straight road of 6 m nodes drawn anew through a point to its side. */
#include "formats/road_redraw.h"
#include "formats/road_reshape.h"
#include "formats/track_gen.h"
#include "formats/tri.h"
#include "fake_tri.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

enum { SEGMENTS = 30, NODES = SEGMENTS * 4 + 1, ROW_BASE = 0x18, ROW = 66 };
#define SPACING 6.0


static uint8_t *road_of(int segments, double spacing, size_t *size)   /* the template goes through a file in the test's folder */
{
    const int count = segments * 4 + 1;
    const char *path = "road_redraw_template.tri";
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

static int node_i32(const uint8_t *p) { return (int32_t)(p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static const uint8_t *node_at(const uint8_t *tri, int i) { return tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE; }

enum { FIRST = 20, LAST = 100 };

static void test_drawn_anew(const uint8_t *base, size_t size)
{
    RoadRedraw by = { FIRST, LAST, 1, { { 90, 360 } }, 0 };
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw(base, size, &by, &out, &out_size, &err));
    if (out == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    Tri was, is;
    CHECK(tri_open(&was, base, size) == TRI_OK && tri_open(&is, out, out_size) == TRI_OK);
    const int delta = (int)is.node_count - (int)was.node_count;
    CHECK(delta > 0 && delta % 4 == 0);
    CHECK(memcmp(node_at(out, 0), node_at(base, 0), (size_t)(FIRST + 1) * TRI_NODE_SIZE) == 0);
    CHECK(memcmp(node_at(out, LAST + delta), node_at(base, LAST), (size_t)((int)was.node_count - LAST) * TRI_NODE_SIZE) == 0);
    CHECK(memcmp(out + is.terrain_offset, base + was.terrain_offset, (size_t)(FIRST / 4) * TRI_SEGMENT_SIZE) == 0);
    CHECK(memcmp(out + is.terrain_offset + (size_t)((LAST + delta) / 4) * TRI_SEGMENT_SIZE, base + was.terrain_offset + (size_t)(LAST / 4) * TRI_SEGMENT_SIZE,
                 (size_t)(SEGMENTS - LAST / 4) * TRI_SEGMENT_SIZE) == 0);
    double nearest = 1e9;
    for (int i = FIRST + 1; i <= LAST + delta; ++i) {
        const uint8_t *a = node_at(out, i - 1), *b = node_at(out, i);
        const double dx = (node_i32(b + 8) - node_i32(a + 8)) / 65536.0, dz = (node_i32(b + 16) - node_i32(a + 16)) / 65536.0;
        CHECK(hypot(dx, dz) > 4 && hypot(dx, dz) < 10);
        nearest = fmin(nearest, hypot(node_i32(b + 8) / 65536.0 - 90, node_i32(b + 16) / 65536.0 - 360));
    }
    CHECK(nearest < 3);
    /* the objects: the one before stays, the one inside is gone, the one after is at its node's new index */
    CHECK(node_i32(out + is.scenery_offset) == 10);
    CHECK(node_i32(out + is.scenery_offset + TRI_SCENERY_SIZE) == 110 + delta);
    CHECK(node_i32(out + is.scenery_offset + 2 * TRI_SCENERY_SIZE) == -1);
    free(out);
}

/* the road climbing 5 %: the stretch climbs on, about evenly, and every segment keeps a speed of its own place */
static void test_on_a_hill(uint8_t *base, size_t size)
{
    enum { SLOPE = 130 };   /* 14-bit: atan(0.05) */
    for (int i = 0; i <= SEGMENTS * 4; ++i) {
        uint8_t *n = base + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        const int32_t y = (int32_t)lround(node_i32(n + 16) * 0.05);
        for (int k = 0; k < 4; ++k) n[12 + k] = (uint8_t)((uint32_t)y >> (8 * k));
        n[0x14] = SLOPE, n[0x15] = 0;
    }
    for (int s = 0; s < SEGMENTS; ++s) base[TRI_SPEEDS_OFFSET + 3 * s] = (uint8_t)(10 + s);
    RoadRedraw by = { FIRST, LAST, 1, { { 90, 360 } }, 0 };
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw(base, size, &by, &out, &out_size, &err));
    if (out == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    Tri is;
    CHECK(tri_open(&is, out, out_size) == TRI_OK);
    const int delta = (int)is.node_count - SEGMENTS * 4;
    for (int i = FIRST + 1; i <= LAST + delta; ++i) {
        const uint8_t *a = node_at(out, i - 1), *b = node_at(out, i);
        const double dx = (node_i32(b + 8) - node_i32(a + 8)) / 65536.0, dz = (node_i32(b + 16) - node_i32(a + 16)) / 65536.0;
        const double climbed = (node_i32(b + 12) - node_i32(a + 12)) / 65536.0 / hypot(dx, dz);
        CHECK(climbed > 0.03 && climbed < 0.07);
    }
    const uint8_t *speed = out + TRI_SPEEDS_OFFSET;
    for (int s = 0; s < (int)is.segment_count; ++s) {
        const int was = speed[3 * s] - 10;
        if (s < FIRST / 4) CHECK(was == s);
        else if (s < (LAST + delta) / 4) CHECK(was >= FIRST / 4 && was < LAST / 4);
        else CHECK(was == s - delta / 4);
    }
    free(out);
}

/* the computer drivers take a bend drawn over a straight at its own pace, not the straight's (the first byte of a segment's speeds) */
static void test_slows_on_its_bends(uint8_t *base, size_t size)
{
    for (int s = 0; s < SEGMENTS; ++s)
        for (int k = 0; k < 3; ++k) base[TRI_SPEEDS_OFFSET + 3 * s + k] = (uint8_t)(200 + k);
    RoadRedraw by = { FIRST, LAST, 1, { { 90, 360 } }, 0 };
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw(base, size, &by, &out, &out_size, &err));
    if (out == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    Tri is;
    CHECK(tri_open(&is, out, out_size) == TRI_OK);
    const int end = (LAST + (int)is.node_count - SEGMENTS * 4) / 4;
    const uint8_t *speed = out + TRI_SPEEDS_OFFSET;
    int slowest = 255;
    for (int s = 0; s < (int)is.segment_count; ++s) {
        if (s < FIRST / 4 || s >= end) CHECK(speed[3 * s] == 200);
        else if (speed[3 * s] < slowest) slowest = speed[3 * s];
        CHECK(speed[3 * s + 1] == 201 && speed[3 * s + 2] == 202);
    }
    CHECK(slowest >= 30 && slowest < 57);
    free(out);
}

/* nodes 20..99 made anew as 92: what is keyed by node in a light or places file */
static void test_lines_renumbered(void)
{
    static const char text[] =
        "# kept\n"
        "lamp 10 3 warm\n"
        "lamp 20 3\n"
        "lamp 99\n"
        "paint 100 white\n"
        "tunnel 4 15 1\n"
        "tunnel 10 30 2\n"
        "canyon 40 60\n"
        "brightness 90 120 0.5\n"
        "tone 8 200 warm\n"
        "time night\n"
        "rows 100 100 2\n";
    static const char want[] =
        "# kept\n"
        "lamp 10 3 warm\n"
        "paint 112 white\n"
        "tunnel 4 15 1\n"
        "tunnel 10 19 2\n"
        "brightness 112 132 0.5\n"
        "tone 8 212 warm\n"
        "time night\n"
        "rows 112 112 2\n";
    size_t len = 0;
    char *out = road_reshape_renumber(text, sizeof text - 1, 20, 100, 12, &len);
    CHECK(out != NULL);
    if (out == NULL) return;
    CHECK(len == sizeof want - 1 && memcmp(out, want, len) == 0);
    if (len != sizeof want - 1 || memcmp(out, want, len) != 0) fprintf(stderr, "%.*s", (int)len, out);
    free(out);
}

/* the stretch is made with the cross-section the road has where it starts, not another place's */
static void test_keeps_its_cross_section(uint8_t *base, size_t size)
{
    enum { WIDER = 100, RIGHT0 = ROW_BASE + 6 };
    Tri was;
    CHECK(tri_open(&was, base, size) == TRI_OK);
    for (int row = 0; row < 4; ++row) {
        uint8_t *x = base + was.terrain_offset + (size_t)(FIRST / 4) * TRI_SEGMENT_SIZE + RIGHT0 + ROW * row;
        const int v = (int16_t)(x[0] | x[1] << 8) + WIDER;
        x[0] = (uint8_t)v, x[1] = (uint8_t)(v >> 8);
    }
    for (int i = 0; i <= SEGMENTS * 4; ++i) {   /* the right half wider than the left, as on the CD's two-lane stretches */
        uint8_t *n = base + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;
        n[1] = (uint8_t)(n[0] + 8);
    }
    const uint8_t *model = base + was.terrain_offset + (size_t)(FIRST / 4) * TRI_SEGMENT_SIZE + RIGHT0;
    const double want = hypot((int16_t)(model[0] | model[1] << 8), (int16_t)(model[4] | model[5] << 8));
    RoadRedraw by = { FIRST, LAST, 1, { { 90, 360 } }, 0 };
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw(base, size, &by, &out, &out_size, &err));
    if (out == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    Tri is;
    CHECK(tri_open(&is, out, out_size) == TRI_OK);
    const int delta = (int)is.node_count - SEGMENTS * 4;
    for (int s = FIRST / 4; s < (LAST + delta) / 4; ++s) {
        const uint8_t *x = out + is.terrain_offset + (size_t)s * TRI_SEGMENT_SIZE + RIGHT0;
        CHECK(fabs(hypot((int16_t)(x[0] | x[1] << 8), (int16_t)(x[4] | x[5] << 8)) - want) < 3);
    }
    free(out);
}

/* the kit's list: lines of text, applied to the road from the last stretch back, the cuts and repeats after a stretch moved with it */
static void test_the_list(const uint8_t *base, size_t size)
{
    static const char text[] = "# drawn anew\nredraw 20 60 45 240\nredraw 68 100 20 500\n";
    RoadRedrawList list;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw_parse(text, sizeof text - 1, &list, &err));
    CHECK_EQ_INT(list.count, 2);
    char again[256];
    const size_t n = road_redraw_format(&list, again, sizeof again);
    RoadRedrawList back;
    CHECK(n > 0 && road_redraw_parse(again, n, &back, &err) && back.count == 2 && back.redraw[1].through[0].z == 500);

    uint8_t *tri = malloc(size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    memcpy(tri, base, size);
    size_t tri_size = size;
    RoadReshapeList splices = { .splice_count = 2, .splice = { { 8, -4 }, { 108, 8 } } };
    int added[ROAD_REDRAWS_MAX] = { 0, 0 };
    CHECK(road_redraw_apply(&tri, &tri_size, &list, &splices, added, &err));
    Tri t;
    CHECK(tri_open(&t, tri, tri_size) == TRI_OK);
    CHECK_EQ_INT((int)t.node_count, SEGMENTS * 4 + added[0] + added[1]);
    CHECK_EQ_INT(splices.splice[0].at, 8);
    CHECK_EQ_INT(splices.splice[1].at, 108 + added[0] + added[1]);
    free(tri);

    tri = malloc(size);
    if (tri == NULL) return;
    memcpy(tri, base, size);
    tri_size = size;
    splices = (RoadReshapeList){ .splice_count = 1, .splice = { { 40, -8 } } };   /* cuts inside the stretch */
    CHECK(!road_redraw_apply(&tri, &tri_size, &list, &splices, added, &err));
    CHECK(tri_size == size && memcmp(tri, base, size) == 0);
    free(tri);

    static const char *const bad[] = { "redraw 20\n", "redraw 20 60 1\n", "redraw 20 60\nredraw 40 80\n", "draw 20 60\n" };
    for (int i = 0; i < 4; ++i) CHECK(!road_redraw_parse(bad[i], strlen(bad[i]), &list, &err));
}

static void refused(const uint8_t *base, size_t size, RoadRedraw by)
{
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK(!road_redraw(base, size, &by, &out, &out_size, &err));
    CHECK(out == NULL && err.message[0] != '\0');
}

/* a road of 6 m nodes that bends 30 degrees to the right over nodes 40..59, straight before and after */
static double bent_degrees(int i) { return i <= 40 ? 0 : i >= 60 ? 30 : 1.5 * (i - 40); }

static uint8_t *bent_road(size_t *size)
{
    const char *path = "road_redraw_bent.tri";
    if (!fake_tri_write(path, SEGMENTS)) return NULL;
    FILE *f = fopen(path, "rb");
    uint8_t *tmpl = malloc(1 << 20);
    const size_t n = f != NULL && tmpl != NULL ? fread(tmpl, 1, 1 << 20, f) : 0;
    if (f != NULL) fclose(f);
    remove(path);
    static TrackGenNode nodes[TRACK_GEN_MAX_NODES];
    memset(nodes, 0, sizeof nodes);
    double x = 0, z = 0;
    for (int i = 0; i < NODES; ++i) {
        nodes[i].width = 40;
        nodes[i].heading = bent_degrees(i) / 360 * 0x4000;
        nodes[i].position[0] = (int32_t)lround(x * 65536.0);
        nodes[i].position[2] = (int32_t)lround(z * 65536.0);
        const double to = (bent_degrees(i) + bent_degrees(i + 1)) / 2 * M_PI / 180;
        x += SPACING * sin(to), z += SPACING * cos(to);
    }
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    if (!track_generate_nodes(nodes, NODES, tmpl, n, &out, size, &err)) fprintf(stderr, "%s\n", err.message);
    free(tmpl);
    return out;
}

static double degrees_at(const uint8_t *tri, int i)
{
    const uint8_t *n = node_at(tri, i);
    const double d = (int16_t)(n[0x18] | n[0x19] << 8) * 360.0 / 0x4000;
    return d - 360 * floor((d + 180) / 360);
}

static double apart(const uint8_t *tri, int i, int j)
{
    return hypot(node_i32(node_at(tri, j) + 8) - node_i32(node_at(tri, i) + 8), node_i32(node_at(tri, j) + 16) - node_i32(node_at(tri, i) + 16)) / 65536.0;
}

/* where the first terrain point of segment `s` lies from its node: metres along x and z, in the row's own units */
static double row_degrees(const uint8_t *tri, const Tri *t, int s)
{
    const uint8_t *p = tri + t->terrain_offset + (size_t)s * TRI_SEGMENT_SIZE + ROW_BASE + 6;
    return atan2((int16_t)(p[0] | p[1] << 8), (int16_t)(p[4] | p[5] << 8)) * 180 / M_PI;
}

static uint8_t *mirrored(const uint8_t *tri, size_t size, int how, size_t *out_size)
{
    RoadRedraw by = { .first = FIRST, .last = LAST, .mirror = how };
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw(tri, size, &by, &out, out_size, &err));
    if (out == NULL) fprintf(stderr, "%s\n", err.message);
    return out;
}

static void test_mirrored(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = bent_road(&size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    Tri was, is;
    CHECK(tri_open(&was, tri, size) == TRI_OK);
    static const uint32_t NODE[4] = { 10, 60, 110, 0xffffffffu };
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 4; ++k) tri[was.scenery_offset + (size_t)i * TRI_SCENERY_SIZE + k] = (uint8_t)(NODE[i] >> (8 * k));
    uint8_t *out = mirrored(tri, size, ROAD_MIRROR_LEFT_RIGHT, &out_size);
    if (out != NULL) {
        CHECK(tri_open(&was, tri, size) == TRI_OK && tri_open(&is, out, out_size) == TRI_OK);
        CHECK(is.node_count == was.node_count);
        CHECK(memcmp(node_at(out, 0), node_at(tri, 0), (size_t)(FIRST + 1) * TRI_NODE_SIZE) == 0);
        CHECK(fabs(degrees_at(out, 50) + 15) < 0.5);
        CHECK(fabs(degrees_at(out, LAST) + 30) < 0.5 && fabs(degrees_at(out, 110) + 30) < 0.5);
        CHECK(node_i32(node_at(out, LAST) + 8) < -100 * 65536 / 2);   /* to the left of where it started */
        CHECK(abs(node_i32(node_at(out, LAST) + 8) + node_i32(node_at(tri, LAST) + 8)) < 2 * 65536);
        for (int i = LAST + 1; i < (int)is.node_count; ++i) CHECK(fabs(apart(out, LAST, i) - apart(tri, LAST, i)) < 0.05);
        CHECK(apart(out, LAST - 1, LAST) > 5.5 && apart(out, LAST - 1, LAST) < 6.5);
        CHECK(fabs(remainder(row_degrees(out, &is, 27) - row_degrees(tri, &was, 27) + 60, 360)) < 1);   /* the ground turns with the road */
        CHECK(node_i32(out + is.scenery_offset) == 10 && node_i32(out + is.scenery_offset + TRI_SCENERY_SIZE) == 110);   /* the one inside is gone */
        free(out);
    }
    /* front to back: the same bends in the opposite order, so the road leaves the stretch heading as before */
    out = mirrored(tri, size, ROAD_MIRROR_FRONT_BACK, &out_size);
    if (out != NULL) {
        CHECK(fabs(degrees_at(out, 50)) < 0.5);
        CHECK(fabs(degrees_at(out, 70) - 15) < 0.5);
        CHECK(fabs(degrees_at(out, LAST) - 30) < 0.5 && fabs(degrees_at(out, 110) - 30) < 0.5);
        for (int i = LAST + 1; i <= SEGMENTS * 4 - 1; ++i) CHECK(fabs(apart(out, LAST, i) - apart(tri, LAST, i)) < 0.05);
        free(out);
    }
    free(tri);
}

static void test_mirror_lines(void)
{
    static const char text[] = "mirror 20 100 lr fb\nredraw 100 140 1 2\nmirror 140 180 fb\n";
    RoadRedrawList list;
    ExchangeError err = { { 0 } };
    CHECK(road_redraw_parse(text, sizeof text - 1, &list, &err));
    CHECK(list.count == 3 && list.redraw[0].mirror == (ROAD_MIRROR_LEFT_RIGHT | ROAD_MIRROR_FRONT_BACK) && list.redraw[1].mirror == 0);
    CHECK(list.redraw[2].mirror == ROAD_MIRROR_FRONT_BACK && list.redraw[2].first == 140 && list.redraw[2].last == 180);
    char out[256];
    CHECK(road_redraw_format(&list, out, sizeof out) > 0 && strncmp(out, "mirror 20 100 lr fb\n", 20) == 0);
    CHECK(!road_redraw_parse("mirror 20 100\n", 14, &list, &err));
    CHECK(!road_redraw_parse("mirror 20 100 up\n", 17, &list, &err));
}

int main(void)
{
    size_t size = 0;
    uint8_t *base = road_of(SEGMENTS, SPACING, &size);
    CHECK(base != NULL);
    if (base == NULL) return TEST_REPORT();
    Tri t;
    CHECK(tri_open(&t, base, size) == TRI_OK);
    static const int NODE[3] = { 10, 60, 110 };
    for (int i = 0; i < 4; ++i) {
        const uint32_t n = i < 3 ? (uint32_t)NODE[i] : 0xffffffffu;
        for (int k = 0; k < 4; ++k) base[t.scenery_offset + (size_t)i * TRI_SCENERY_SIZE + k] = (uint8_t)(n >> (8 * k));
    }
    test_drawn_anew(base, size);
    refused(base, size, (RoadRedraw){ 22, LAST, 0, { { 0, 0 } }, 0 });    /* not a segment's first node */
    refused(base, size, (RoadRedraw){ 20, 40, 0, { { 0, 0 } }, 0 });      /* too short */
    refused(base, size, (RoadRedraw){ 20, 400, 0, { { 0, 0 } }, 0 });     /* past the end */
    refused(base, size, (RoadRedraw){ FIRST, LAST, 1, { { 60, 135 } }, 0 });    /* too tight */
    base[4] = SEGMENTS;                                                     /* a circuit */
    refused(base, size, (RoadRedraw){ FIRST, LAST, 0, { { 0, 0 } }, 0 });
    base[4] = 0;
    test_on_a_hill(base, size);
    test_lines_renumbered();
    test_the_list(base, size);
    test_keeps_its_cross_section(base, size);
    test_slows_on_its_bends(base, size);
    test_mirrored();
    test_mirror_lines();
    free(base);
    return TEST_REPORT();
}
