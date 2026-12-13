/* tri_upgrade: Action Ware 6 track geometry (.TRI version 0x10) to the CD's version 0x11. The 0x10 files are built here: no Action Ware or CD bytes. */
#include "formats/tri.h"
#include "formats/tri_upgrade.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    OLD_NODES = 0x12F8, OLD_BRIGHT = 0x16478, OLD_OBJECTS = 0x16B80, OLD_TERRAIN = 0x1B000, OLD_STRIDE = 1364,
    OLD_ROWS = 48, OLD_ROW_STEP = 144,
    NODE_BYTES = 36, DESCS = 64, OBJ_CHUNK = 12 + DESCS * 16 + 1000 * 16,
    WORD_28 = 0x2f, METRE = 0x10000
};

static void put_u16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    put_u16(p, v);
    put_u16(p + 2, v >> 16);
}

static size_t old_size(int segments)
{
    return (size_t)OLD_TERRAIN + (size_t)segments * OLD_STRIDE;
}

static uint8_t *node_at(uint8_t *f, int node)
{
    return f + OLD_NODES + (size_t)node * NODE_BYTES + 8;
}

static uint8_t *point_at(uint8_t *f, int segment, int row, int point)
{
    return f + OLD_TERRAIN + (size_t)segment * OLD_STRIDE + OLD_ROWS + OLD_ROW_STEP * row + 12 * point;
}

static void set_vec(uint8_t *p, int32_t x, int32_t y, int32_t z)
{
    put_u32(p, (uint32_t)x);
    put_u32(p + 4, (uint32_t)y);
    put_u32(p + 8, (uint32_t)z);
}

static int32_t i32_at(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

/* a road along z, 6 m a node; row point i at x = node + (i - 5) metres and a bit that does not fit 1/128 m */
static uint8_t *build_old(int segments, int circuit)
{
    uint8_t *f = calloc(1, old_size(segments));
    if (f == NULL) return NULL;
    f[0] = 0x10;
    put_u16(f + 4, (uint32_t)circuit);
    put_u16(f + 6, (uint32_t)segments);
    put_u16(f + 0x18, 7);
    put_u16(f + 0x20, 9);
    put_u32(f + 0x24, (uint32_t)segments * OLD_STRIDE);
    for (int n = 0; n < segments * 4; n++) set_vec(node_at(f, n), 100 * METRE, -3 * METRE, n * 6 * METRE);
    for (int i = 0; i < 1800; i++) f[OLD_BRIGHT + i] = (uint8_t)(i * 7);
    uint8_t *o = f + OLD_OBJECTS;
    put_u32(o, DESCS);
    put_u32(o + 4, 1000);
    memcpy(o + 8, "OBJS", 4);
    put_u32(o + 12, OBJ_CHUNK);
    for (int i = 0; i < DESCS * 16; i++) o[20 + i] = (uint8_t)(i * 3);
    uint8_t *scenery = o + 20 + DESCS * 16;
    put_u32(scenery, 5);
    scenery[4] = 1;
    put_u32(scenery + 16, 0xffffffffu);
    for (int s = 0; s < segments; s++) {
        uint8_t *c = f + OLD_TERRAIN + (size_t)s * OLD_STRIDE;
        memcpy(c, "TRKD", 4);
        put_u32(c + 4, circuit ? 1352 : 1348); /* as the AW6 files: rings carry four bytes more */
        put_u32(c + 8, (uint32_t)s);
        c[12] = 0x44;
        c[13] = 0xc3;
        for (int i = 0; i < 10; i++) c[14 + i] = (uint8_t)(s * 10 + i);
        for (int r = 0; r < 4; r++) {
            for (int i = 0; i < 11; i++) {
                set_vec(point_at(f, s, r, i), 100 * METRE + (i - 5) * METRE + 300 + i, -3 * METRE - i * 100, (s * 4 + r) * 6 * METRE - 17);
            }
        }
    }
    return f;
}

/* the converter's quantised position: the node plus the offset floored to 1/128 m */
static int32_t floored(int32_t node, int32_t value)
{
    const int64_t d = (int64_t)value - node;
    return (int32_t)(node + (d >> 9) * 512);
}

static TriUpgradeResult upgrade(const uint8_t *src, size_t size, uint8_t **out, size_t *len, TriUpgradeReport *report)
{
    const size_t cap = tri_upgrade_size(TRI_SEGMENT_CAPACITY);
    *out = malloc(cap);
    if (*out == NULL) return TRI_UPGRADE_ERR_SPACE;
    return tri_upgrade(src, size, WORD_28, *out, cap, len, report);
}

/* absolute row points of an opened 0x11 file: point 0 from the node, 1..5 each from the one before, 6 from 0, 7..10 from the one before */
static void row_points(const Tri *tri, uint32_t segment, int row, int32_t out[11][3])
{
    TriSegment s;
    TriNode n;
    CHECK_EQ_INT(tri_segment(tri, segment, &s), TRI_OK);
    CHECK_EQ_INT(tri_node(tri, segment * 4 + (uint32_t)row, &n), TRI_OK);
    TriPoint d[11];
    d[0] = s.rows[row].middle;
    for (int i = 0; i < 5; i++) {
        d[1 + i] = s.rows[row].right[i];
        d[6 + i] = s.rows[row].left[i];
    }
    for (int i = 0; i < 11; i++) {
        const int32_t node[3] = { n.position.x, n.position.y, n.position.z };
        const int32_t *from = i == 0 ? node : i == 6 ? out[0] : out[i - 1];
        out[i][0] = from[0] + d[i].x * 512;
        out[i][1] = from[1] + d[i].y * 512;
        out[i][2] = from[2] + d[i].z * 512;
    }
}

static void test_converts(void)
{
    uint8_t *f = build_old(8, 0);
    uint8_t *out;
    size_t len = 0;
    TriUpgradeReport report;
    CHECK_EQ_INT(upgrade(f, old_size(8), &out, &len, &report), TRI_UPGRADE_OK);
    CHECK_EQ_INT(len, tri_upgrade_size(8));
    Tri tri;
    CHECK_EQ_INT(tri_open(&tri, out, len), TRI_OK);
    CHECK_EQ_INT(tri.segment_count, 8);
    CHECK_EQ_INT(tri.circuit_segments, 0);
    CHECK_EQ_INT(tri.node0_slope, 7);
    CHECK_EQ_INT(tri.node0_orientation, 9);
    CHECK_EQ_INT(i32_at(out + 0x28), WORD_28);
    CHECK_EQ_INT(i32_at(out + 0x2c + 4 * 599), 599 * TRI_SEGMENT_SIZE);
    CHECK_MEM(out + 0x98c, f + OLD_NODES, (size_t)TRI_NODE_CAPACITY * NODE_BYTES);
    CHECK_MEM(out + 0x15b0c, f + OLD_BRIGHT, 1800);
    CHECK_EQ_INT(tri.descriptor_count, DESCS);
    CHECK_EQ_INT(tri.scenery_count, 1);
    CHECK_MEM(out + tri.descriptors_offset, f + OLD_OBJECTS + 20, (size_t)DESCS * 16 + 1000 * 16);
    for (uint32_t s = 0; s < 8; s++) {
        TriSegment seg;
        CHECK_EQ_INT(tri_segment(&tri, s, &seg), TRI_OK);
        CHECK_EQ_INT(seg.length, TRI_SEGMENT_SIZE - 12);
        CHECK_EQ_INT(seg.unknown_08, 0);
        CHECK_EQ_INT(seg.unknown_0c, 0x44);
        CHECK_EQ_INT(seg.fence, 0xc3);
        for (int i = 0; i < 10; i++) CHECK_EQ_INT(seg.texture[i], (int)s * 10 + i);
        for (int r = 0; r < 4; r++) {
            int32_t p[11][3];
            row_points(&tri, s, r, p);
            for (int i = 0; i < 11; i++) {
                const uint8_t *src = point_at(f, (int)s, r, i);
                const uint8_t *node = node_at(f, (int)s * 4 + r);
                for (int k = 0; k < 3; k++) CHECK_EQ_INT(p[i][k], floored(i32_at(node + 4 * k), i32_at(src + 4 * k)));
            }
        }
    }
    CHECK_EQ_INT(report.clamped, 0);
    CHECK_EQ_INT(report.ring_gap_m, 0);
    free(out);
    free(f);
}

static void expect(const uint8_t *src, size_t size, TriUpgradeResult want)
{
    uint8_t *out;
    size_t len = 77;
    TriUpgradeReport report;
    CHECK_EQ_INT(upgrade(src, size, &out, &len, &report), want);
    CHECK_EQ_INT(len, 77); /* nothing is reported as written */
    free(out);
}

static void test_truncations(void)
{
    const size_t full = old_size(2);
    uint8_t *f = build_old(2, 0);
    static uint8_t dst[0x20000];
    size_t len = 0;
    TriUpgradeReport report;
    size_t refused = 0;
    for (size_t n = 0; n < full; n++) {
        if (tri_upgrade(f, n, WORD_28, dst, sizeof dst, &len, &report) == TRI_UPGRADE_ERR_SHORT) refused++;
    }
    CHECK_EQ_INT(refused, full);
    /* exact-size copies, for ASan: each block's edges */
    const size_t edges[] = { 1, 0x2c, OLD_NODES, OLD_BRIGHT, OLD_OBJECTS + 8, OLD_OBJECTS + 8 + OBJ_CHUNK, OLD_TERRAIN, OLD_TERRAIN + OLD_STRIDE, full - 1 };
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; i++) {
        uint8_t *cut = malloc(edges[i]);
        CHECK(cut != NULL);
        if (cut == NULL) continue;
        memcpy(cut, f, edges[i]);
        expect(cut, edges[i], TRI_UPGRADE_ERR_SHORT);
        free(cut);
    }
    free(f);
}

static void refused_with(size_t at, uint32_t value, int bytes, TriUpgradeResult want)
{
    uint8_t *f = build_old(4, 0);
    if (bytes == 1) f[at] = (uint8_t)value;
    else if (bytes == 2) put_u16(f + at, value);
    else put_u32(f + at, value);
    expect(f, old_size(4), want);
    free(f);
}

static void test_refusals(void)
{
    refused_with(0, 0x11, 1, TRI_UPGRADE_ERR_VERSION);
    refused_with(6, 0, 2, TRI_UPGRADE_ERR_COUNTS);
    refused_with(6, TRI_SEGMENT_CAPACITY + 1, 2, TRI_UPGRADE_ERR_COUNTS);
    refused_with(6, 0xffff, 2, TRI_UPGRADE_ERR_COUNTS);
    refused_with(4, 5, 2, TRI_UPGRADE_ERR_COUNTS);                   /* a ring longer than the road */
    refused_with(0x24, 4 * OLD_STRIDE + 1, 4, TRI_UPGRADE_ERR_COUNTS);
    refused_with(0x24, 0xffffffffu, 4, TRI_UPGRADE_ERR_COUNTS);
    refused_with(OLD_OBJECTS + 8, 0x4f424a53, 4, TRI_UPGRADE_ERR_OBJECTS); /* not OBJS */
    refused_with(OLD_OBJECTS + 12, 11, 4, TRI_UPGRADE_ERR_OBJECTS);
    refused_with(OLD_OBJECTS + 12, OLD_TERRAIN - OLD_OBJECTS - 7, 4, TRI_UPGRADE_ERR_OBJECTS); /* into the terrain */
    refused_with(OLD_OBJECTS + 12, 0xffffffffu, 4, TRI_UPGRADE_ERR_OBJECTS);
    refused_with(OLD_OBJECTS, 0x10000000, 4, TRI_UPGRADE_ERR_OBJECTS);     /* descriptors past the chunk */
    refused_with(OLD_TERRAIN + 3 * OLD_STRIDE, 0x41414141, 4, TRI_UPGRADE_ERR_SEGMENT);
    refused_with(OLD_TERRAIN + 4, 276, 4, TRI_UPGRADE_ERR_SEGMENT);   /* too short for the rows */
    refused_with(OLD_TERRAIN + 4, OLD_STRIDE - 11, 4, TRI_UPGRADE_ERR_SEGMENT); /* past the next chunk */

    uint8_t *f = build_old(4, 0);
    static uint8_t dst[0x20000];
    size_t len = 77;
    TriUpgradeReport report;
    CHECK_EQ_INT(tri_upgrade(f, old_size(4), WORD_28, dst, tri_upgrade_size(4) - 1, &len, &report), TRI_UPGRADE_ERR_SPACE);
    CHECK_EQ_INT(len, 77);
    free(f);
    for (int r = TRI_UPGRADE_OK; r <= TRI_UPGRADE_ERR_SPACE; r++) CHECK(strlen(tri_upgrade_result_str((TriUpgradeResult)r)) > 0);
}

/* one step of a row too long for int16: it is cut and counted, and the points after it are where the file says */
static void clamp_case(int far_metres, int next_metres, int cut)
{
    uint8_t *f = build_old(1, 0);
    set_vec(point_at(f, 0, 0, 1), far_metres * METRE, -3 * METRE, 0);
    set_vec(point_at(f, 0, 0, 2), next_metres * METRE, -3 * METRE, 0);
    uint8_t *out;
    size_t len = 0;
    TriUpgradeReport report;
    CHECK_EQ_INT(upgrade(f, old_size(1), &out, &len, &report), TRI_UPGRADE_OK);
    CHECK_EQ_INT(report.clamped, 1);
    Tri tri;
    CHECK_EQ_INT(tri_open(&tri, out, len), TRI_OK);
    int32_t p[11][3];
    row_points(&tri, 0, 0, p);
    CHECK_EQ_INT(p[1][0], p[0][0] + cut * 512);
    CHECK_EQ_INT(p[2][0], next_metres * METRE);
    free(out);
    free(f);
}

static void test_clamp(void)
{
    clamp_case(400, 102, INT16_MAX);
    clamp_case(400, 300, INT16_MAX);
    clamp_case(-200, 90, INT16_MIN);
}

/* values no track has: no overflow (UBSan) */
static void test_extremes(void)
{
    uint8_t *f = build_old(2, 2);
    set_vec(node_at(f, 0), INT32_MIN, INT32_MAX, INT32_MIN);
    for (int i = 0; i < 11; i++) set_vec(point_at(f, 0, 0, i), INT32_MAX, INT32_MIN, INT32_MAX);
    set_vec(node_at(f, 7), INT32_MAX, INT32_MIN, INT32_MAX);
    uint8_t *out;
    size_t len = 0;
    TriUpgradeReport report;
    CHECK_EQ_INT(upgrade(f, old_size(2), &out, &len, &report), TRI_UPGRADE_OK);
    CHECK(report.clamped > 0);
    CHECK(report.ring_gap_m > 10);
    free(out);
    free(f);
}

static uint32_t gap_of(int circuit, int metres)
{
    uint8_t *f = build_old(4, circuit);
    /* the last node of the road sits `metres` from node 0 */
    set_vec(node_at(f, 15), 100 * METRE, -3 * METRE, metres * METRE);
    uint8_t *out;
    size_t len = 0;
    TriUpgradeReport report = { 0, 0 };
    CHECK_EQ_INT(upgrade(f, old_size(4), &out, &len, &report), TRI_UPGRADE_OK);
    free(out);
    free(f);
    return report.ring_gap_m;
}

static void test_ring_gap(void)
{
    CHECK_EQ_INT(gap_of(4, 6), 0);
    CHECK_EQ_INT(gap_of(4, 9), 0);
    CHECK_EQ_INT(gap_of(4, 10), 10);
    CHECK_EQ_INT(gap_of(4, 268), 268);
    CHECK_EQ_INT(gap_of(0, 268), 0); /* a stage has no ring to close */
}

int main(void)
{
    test_converts();
    test_truncations();
    test_refusals();
    test_clamp();
    test_extremes();
    test_ring_gap();
    return TEST_REPORT();
}
