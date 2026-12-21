/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Need for Speed II SE mesh reader on a made-up file: parts with an even and an odd vertex count, negative numbers, and cut and lying files. No byte here comes
 * from a disc. */
#include "formats/nfs2_geo.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void put_le16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)((uint32_t)v >> 8); }
static void put_le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

/* a part at `p`: vertex i is (i, -i, 100 + i), polygon k uses k's next four vertices and the texture "a00k"; returns its bytes */
static size_t make_part(uint8_t *p, int vertices, int polygons)
{
    put_le32(p, (uint32_t)vertices), put_le32(p + 4, (uint32_t)polygons);
    put_le32(p + 8, (uint32_t)-55575), put_le32(p + 12, 520), put_le32(p + 16, 78216);
    size_t at = 52;
    for (int i = 0; i < vertices + vertices % 2; i++, at += 6) {
        const int real = i < vertices;
        put_le16(p + at, real ? i : 9999), put_le16(p + at + 2, real ? -i : 9999), put_le16(p + at + 4, real ? 100 + i : 9999);
    }
    for (int k = 0; k < polygons; k++, at += 12) {
        put_le32(p + at, 0x8Au + (uint32_t)k);
        for (int j = 0; j < 4; j++) p[at + 4 + j] = (uint8_t)((k + j) % vertices);
        memcpy(p + at + 8, "a000", 4);
        p[at + 11] = (uint8_t)('0' + k % 10);
    }
    return at;
}

/* part 0 has 4 vertices and 2 polygons, part 1 has 5 (odd) and 3, part 31 has 3 and 1; the others are empty */
static size_t make_geo(uint8_t *out, size_t cap)
{
    memset(out, 0, cap);
    put_le32(out, 2);
    size_t at = 140;
    for (int i = 0; i < NFS2_GEO_PARTS; i++) at += make_part(out + at, i == 0 ? 4 : i == 1 ? 5 : i == 31 ? 3 : 0, i == 0 ? 2 : i == 1 ? 3 : i == 31 ? 1 : 0);
    return at;
}

static void test_read(void)
{
    static uint8_t file[8000];
    const size_t size = make_geo(file, sizeof file);
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    CHECK_EQ_INT(geo.part[0].vertices, 4);
    CHECK_EQ_INT(geo.part[1].vertices, 5);
    CHECK_EQ_INT(geo.part[1].polygons, 3);
    CHECK_EQ_INT(geo.part[2].vertices, 0);
    CHECK_EQ_INT(geo.part[1].pos[0], -55575);
    CHECK_EQ_INT(geo.part[1].pos[2], 78216);
    int16_t xyz[3];
    nfs2_geo_vertex(&geo.part[1], 4, xyz);
    CHECK_EQ_INT(xyz[0], 4);
    CHECK_EQ_INT(xyz[1], -4);
    CHECK_EQ_INT(xyz[2], 104);
    Nfs2GeoPolygon poly;
    nfs2_geo_polygon(&geo.part[1], 2, &poly);   /* after the odd part's extra vertex */
    CHECK_EQ_INT(poly.flags, 0x8C);
    CHECK_EQ_INT(poly.v[0], 2);
    CHECK_EQ_INT(poly.v[3], 0);
    CHECK_EQ_INT(strcmp(poly.texture, "a002"), 0);
    nfs2_geo_vertex(&geo.part[31], 2, xyz);   /* the last part is found where the others end */
    CHECK_EQ_INT(xyz[2], 102);
}

static int reads(const uint8_t *data, size_t size)
{
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    const int ok = nfs2_geo_read(data, size, &geo, &err);
    if (!ok) CHECK(err.message[0] != '\0');
    return ok;
}

static void test_broken(void)
{
    static uint8_t file[8000], bad[8000];
    const size_t size = make_geo(file, sizeof file);
    CHECK(!reads(file, 0));
    CHECK(!reads(file, size + 4));   /* bytes left over: not this format */
    for (size_t cut = 0; cut < size; cut += 7) {   /* a cut file is refused, and never read outside (ASan) */
        uint8_t *only = malloc(cut + 1);
        CHECK(only != NULL);
        if (only == NULL) return;
        memcpy(only, file, cut);
        CHECK(!reads(only, cut));
        free(only);
    }
    memcpy(bad, file, size);
    put_le32(bad + 140, 0xFFFFFFFFu);   /* a count that overflows */
    CHECK(!reads(bad, size));
    memcpy(bad, file, size);
    put_le32(bad + 144, 0x20000000u);
    CHECK(!reads(bad, size));
    memcpy(bad, file, size);
    bad[140 + 52 + 4 * 6 + 4] = 4;   /* part 0's first polygon names a fifth vertex of four */
    CHECK(!reads(bad, size));
}

int main(void)
{
    test_read();
    test_broken();
    return TEST_REPORT();
}
