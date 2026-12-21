/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Over Drivin' PS1 mesh made into an ORIP (core/formats/od1_mesh.c), on bytes the test builds. */
#include "formats/od1_mesh.h"
#include "formats/mesh.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

enum { POLY_AT = 0x90, UV_AT = POLY_AT + 2 * 16, TEX_AT = UV_AT + 3 * 8, VERT_AT = TEX_AT + 2 * 24, MAP_AT = VERT_AT + 4 * 12, END = MAP_AT + 8 * 4 };

/* 2 polygons (a quad with uvs, a triangle without), 3 uvs, 2 textures, 4 vertices, 8 map slots, and 0x20 bytes of the PS1's own after the header */
static void build(uint8_t *f)
{
    memset(f, 0, END);
    memcpy(f, "ORIX", 4);
    put32(f + 4, END), put32(f + 8, 0x320), memcpy(f + 0x0C, "R33", 3);
    put32(f + 0x10, 4), put32(f + 0x14, 4), put32(f + 0x18, VERT_AT);
    put32(f + 0x1C, 3), put32(f + 0x20, UV_AT);
    put32(f + 0x24, 2), put32(f + 0x28, POLY_AT);
    memcpy(f + 0x2C, "_R33", 4);
    put32(f + 0x38, 2), put32(f + 0x3C, TEX_AT);
    for (int i = 0; i < 2; i++) put32(f + 0x44 + 8 * i, VERT_AT);   /* no sections */
    put32(f + 0x58, VERT_AT), put32(f + 0x60, VERT_AT);
    put32(f + 0x50, MAP_AT), put32(f + 0x68, POLY_AT), put32(f + 0x6C, 1), put32(f + 0x70, 0x78);
    put32(f + 0x78, 1), memcpy(f + 0x7C, "J007", 4);
    for (int i = 0; i < 2; i++) {
        uint8_t *p = f + POLY_AT + 16 * i;
        p[0] = i == 0 ? 0x84 : 0x83, p[2] = (uint8_t)i;
        put32(p + 4, 12), put32(p + 8, i == 0 ? 0 : 4), put32(p + 12, i == 0 ? 4 : 4);
    }
    for (int i = 0; i < 2; i++) {
        uint8_t *t = f + TEX_AT + 24 * i;
        memcpy(t, "side", 4), memcpy(t + 8, i == 0 ? "Side" : "Frnt", 4);
        put32(t + 12, 0x111111u * (unsigned)(i + 1)), put32(t + 16, 0x272727), put32(t + 20, 99);
    }
    for (int i = 0; i < 4; i++) put32(f + VERT_AT + 12 * i, (uint32_t)(i + 1)), put32(f + VERT_AT + 12 * i + 8, (uint32_t)(10 * i));
    for (int i = 0; i < 8; i++) put32(f + MAP_AT + 4 * i, (uint32_t)(i % 3));
}

static void converts_the_tables(void)
{
    uint8_t f[END];
    build(f);
    size_t n = 0;
    uint8_t *orip = od1_mesh_to_orip(f, sizeof f, &n);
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
static void refuses_a_header_without_the_decal_offset(void)
{
    uint8_t *f = calloc(1, 0x70);   /* exactly: a sanitizer sees a read past it */
    size_t n;
    if (f == NULL) return;
    memcpy(f, "ORIX", 4);
    put32(f + 4, 0x70), put32(f + 8, 0x320), put32(f + 0x50, 0x70);
    CHECK(od1_mesh_to_orip(f, 0x70, &n) == NULL);
    free(f);
}

static void refuses_what_is_not_an_orix(void)
{
    uint8_t f[END];
    size_t n;
    build(f);
    CHECK(od1_mesh_to_orip(f, END - 1, &n) == NULL);       /* cut short */
    CHECK(od1_mesh_to_orip(f, 8, &n) == NULL);
    CHECK(od1_mesh_to_orip(NULL, 0, &n) == NULL);
    build(f), f[3] = 'P';
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
    build(f), put32(f + 0x24, 1000);                       /* more polygons than the file holds */
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
    build(f), put32(f + 0x18, END + 4);                    /* a table past the end */
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
    build(f), put32(f + 0x50, END + 4);
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
    build(f), put32(f + 0x78, 2);                          /* the table names a polygon there is not */
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
    build(f), put32(f + 0x6C, 100000);                     /* a table longer than the file */
    CHECK(od1_mesh_to_orip(f, END, &n) == NULL);
}

int main(void)
{
    converts_the_tables();
    refuses_what_is_not_an_orix();
    refuses_a_header_without_the_decal_offset();
    return TEST_REPORT();
}
