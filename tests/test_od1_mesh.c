/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 mesh made into an ORIP (core/formats/od1_mesh.c), on bytes the test builds. */
#include "formats/od1_mesh.h"
#include "formats/glass_bake.h"
#include "formats/mesh.h"
#include "od1_fixtures.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void converts_the_tables(void)
{
    uint8_t f[END];
    od1_build_orix(f);
    size_t n = 0;
    uint8_t *orip = od1_mesh_to_orip(f, sizeof f, &n, NULL);
    CHECK(orip != NULL);
    if (orip == NULL) return;
    Chunk c = { CHUNK_KIND_MESH, orip, n, 0 };
    Mesh m;
    CHECK_EQ_INT(mesh_open(&m, &c), MESH_OK);
    CHECK_EQ_INT(m.vertex_count, 4);
    CHECK_EQ_INT(m.polygon_count, 2);
    CHECK_EQ_INT(m.texture_count, 3);   /* the table adds one */
    CHECK_EQ_INT(m.vertex_map_slots, 8);
    CHECK(memcmp(m.name, "_R33", 4) == 0);
    MeshPolygon p;
    CHECK_EQ_INT(mesh_polygon(&m, 0, &p), MESH_OK);
    CHECK_EQ_INT(p.flags, 0x84);
    CHECK_EQ_INT(p.vertex_slot, 0);
    CHECK_EQ_INT(p.uv_slot, 4);
    CHECK_EQ_INT(mesh_polygon(&m, 1, &p), MESH_OK);
    CHECK_EQ_INT(p.texture, 2);   /* the table's picture, not the record's */
    CHECK_EQ_INT(p.vertex_slot, 4);
    MeshTexture t;
    CHECK_EQ_INT(mesh_texture(&m, 1, &t), MESH_OK);
    CHECK(memcmp(t.name, "Frnt", 4) == 0);
    CHECK_EQ_INT(t.unknown_1[0], 0x222222);
    CHECK_EQ_INT(t.unknown_1[1], 0x272727);
    CHECK_EQ_INT(mesh_texture(&m, 2, &t), MESH_OK);
    CHECK(memcmp(t.name, "J007", 4) == 0);
    CHECK_EQ_INT(t.unknown_1[1], 0x272727);   /* as the reference it stands for */
    MeshVertex v;
    CHECK_EQ_INT(mesh_vertex(&m, 3, &v), MESH_OK);
    CHECK_EQ_INT(v.x, 4);
    CHECK_EQ_INT(v.z, 30);
    free(orip);
}

/* a PS1 header includes the decal table's offset at +70: a file that ends before it is refused without reading past it */
/* The disc draws the windows with no picture (flat black): they get glass baked onto its own picture, each corner with its place there. */
static void the_windows_are_glazed(void)
{
    static const struct { int y[4], x[4]; } QUAD[] = {
        { { 10, 0, 0, 10 }, { 0, 0, 40, 40 } },     /* a side window: corners 3 and 0 are its top */
        { { 30, 30, 0, 0 }, { 0, 100, 100, 0 } },   /* the windscreen: level as it is */
    };
    static uint8_t glass[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3];
    for (size_t q = 0; q < sizeof QUAD / sizeof QUAD[0]; q++) {
        uint8_t f[END];
        od1_build_orix(f);
        memset(f + TEX_AT, 0, 12);
        memcpy(f + TEX_AT, "window", 6);
        f[POLY_AT] = 0x04;   /* a quad with no picture */
        for (uint32_t i = 0; i < 4; i++) {
            od1_put32(f + MAP_AT + 4 * i, i), od1_put32(f + VERT_AT + 12 * i, (uint32_t)QUAD[q].x[i]);
            od1_put32(f + VERT_AT + 12 * i + 4, (uint32_t)QUAD[q].y[i]), od1_put32(f + VERT_AT + 12 * i + 8, 0);
        }
        size_t n = 0;
        uint8_t *out = od1_mesh_to_orip(f, END, &n, glass);
        CHECK(out != NULL);
        if (out == NULL) return;
        Mesh m;
        MeshPolygon p;
        MeshTexture t;
        uint32_t v[4], uv[4];
        const Chunk c = { CHUNK_KIND_MESH, out, n, 0 };
        CHECK_EQ_INT(mesh_open(&m, &c), MESH_OK);
        CHECK_EQ_INT(mesh_texture(&m, 0, &t), MESH_OK);
        CHECK(memcmp(t.name, "glas", 4) == 0);
        CHECK_EQ_INT(mesh_polygon(&m, 0, &p), MESH_OK);
        CHECK_EQ_INT(p.flags, 0x84);
        CHECK_EQ_INT(p.unknown_1 & 0x10, 0x10);   /* mapped with its own uvs */
        CHECK_EQ_INT(mesh_polygon_corners(&m, &p, v, uv), MESH_OK);
        MeshUv at[4] = { { 0, 0 } };
        int u_mid = 0, v_mid = 0;
        for (int i = 0; i < 4; i++) {
            CHECK_EQ_INT(v[i], (uint32_t)i);
            CHECK_EQ_INT(mesh_uv(&m, uv[i], &at[i]), MESH_OK);
            CHECK(at[i].u >= 0 && at[i].u < GLASS_BAKE_SIDE && at[i].v >= 0 && at[i].v < GLASS_BAKE_SIDE);
            u_mid += at[i].u, v_mid += at[i].v;
        }
        u_mid /= 4, v_mid /= 4;
        for (int i = 0; i < 4; i++) CHECK(QUAD[q].y[i] > 0 ? at[i].v < v_mid : at[i].v > v_mid);   /* up stays up */
        const uint8_t *middle = glass + 3 * (v_mid * GLASS_BAKE_SIDE + u_mid);
        CHECK(middle[1] >= 36 && middle[1] <= 140);
        free(out);
    }
}

static void refuses_a_header_without_the_decal_offset(void)
{
    uint8_t *f = calloc(1, 0x70);   /* exactly: a sanitizer sees a read past it */
    size_t n;
    if (f == NULL) return;
    memcpy(f, "ORIX", 4);
    od1_put32(f + 4, 0x70), od1_put32(f + 8, 0x320), od1_put32(f + 0x50, 0x70);
    CHECK(od1_mesh_to_orip(f, 0x70, &n, NULL) == NULL);
    free(f);
}

static void refuses_what_is_not_an_orix(void)
{
    uint8_t f[END];
    size_t n;
    od1_build_orix(f);
    CHECK(od1_mesh_to_orip(f, END - 1, &n, NULL) == NULL);       /* cut short */
    CHECK(od1_mesh_to_orip(f, 8, &n, NULL) == NULL);
    CHECK(od1_mesh_to_orip(NULL, 0, &n, NULL) == NULL);
    od1_build_orix(f), f[3] = 'P';
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
    od1_build_orix(f), od1_put32(f + 0x24, 1000);                       /* more polygons than the file holds */
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
    od1_build_orix(f), od1_put32(f + 0x18, END + 4);                    /* a table past the end */
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
    od1_build_orix(f), od1_put32(f + 0x50, END + 4);
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
    od1_build_orix(f), od1_put32(f + 0x78, 2);                          /* the table names a polygon there is not */
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
    od1_build_orix(f), od1_put32(f + 0x6C, 100000);                     /* a table longer than the file */
    CHECK(od1_mesh_to_orip(f, END, &n, NULL) == NULL);
}

int main(void)
{
    converts_the_tables();
    the_windows_are_glazed();
    refuses_what_is_not_an_orix();
    refuses_a_header_without_the_decal_offset();
    return TEST_REPORT();
}
