/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Need for Speed III reader on a synthetic car: an FCE3 mesh of two parts, its carp.txt and the BIGF archive around them. No byte here
 * comes from a disc. `test_nfs3 write DIR` leaves a made-up disc (a folder and an .iso of it) for tests/studio_nfs3.sh. */
#include "formats/nfs3.h"
#include "formats/psx_bigf.h"
#include "iso_build.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0777)
#endif

enum {
    HEAD = 0x1F04, VERTICES = 7, TRIANGLES = 3, TRIANGLE = 56,
    VERTEX_AT = HEAD, NORMAL_AT = VERTEX_AT + VERTICES * 12, TRIANGLE_AT = NORMAL_AT + VERTICES * 12, FCE = TRIANGLE_AT + TRIANGLES * TRIANGLE
};

static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static void lef(uint8_t *p, float v) { uint32_t u; memcpy(&u, &v, 4); le32(p, u); }

/* Part 0 "high body": 4 vertices, 2 triangles. Part 1 "left front wheel": 3 vertices, 1 triangle, at (-1, 0.5, 2). */
static void make_fce(uint8_t *f)
{
    memset(f, 0, FCE);
    le32(f + 4, TRIANGLES), le32(f + 8, VERTICES);
    le32(f + 0x10, VERTEX_AT - HEAD), le32(f + 0x14, NORMAL_AT - HEAD), le32(f + 0x18, TRIANGLE_AT - HEAD);
    lef(f + 0x28, 1.0f), lef(f + 0x2C, 0.5f), lef(f + 0x30, 2.5f);
    le32(f + 0x34, 1), lef(f + 0x38, 0.25f), lef(f + 0x3C, 0.5f), lef(f + 0x40, 2.5f);
    le32(f + 0xF8, 2);
    lef(f + 0xFC + 12, -1.0f), lef(f + 0xFC + 16, 0.5f), lef(f + 0xFC + 20, 2.0f);
    le32(f + 0x3FC + 4, 4), le32(f + 0x4FC, 4), le32(f + 0x4FC + 4, 3);
    le32(f + 0x5FC + 4, 2), le32(f + 0x6FC, 2), le32(f + 0x6FC + 4, 1);
    le32(f + 0x7FC, 1), le32(f + 0x800, 10), le32(f + 0x804, 20), le32(f + 0x808, 30), le32(f + 0x80C, 40);
    le32(f + 0x900, 1), le32(f + 0x904, 50);
    memcpy(f + 0xA04, "HFLO", 4);
    memcpy(f + 0xE04, "high body", 9), memcpy(f + 0xE04 + 64, "left front wheel", 16);
    for (int i = 0; i < VERTICES; i++) lef(f + VERTEX_AT + 12 * i, (float)i), lef(f + NORMAL_AT + 12 * i + 4, 1.0f);
    const uint32_t indices[TRIANGLES][3] = { { 0, 1, 2 }, { 0, 2, 3 }, { 2, 1, 0 } };
    for (int i = 0; i < TRIANGLES; i++) {
        uint8_t *t = f + TRIANGLE_AT + TRIANGLE * i;
        le32(t, 0);
        for (int k = 0; k < 3; k++) le32(t + 4 + 4 * k, indices[i][k]), lef(t + 32 + 4 * k, 0.25f * (float)k), lef(t + 44 + 4 * k, 0.5f);
        le32(t + 28, 8);
    }
}

static const char CARP[] = "serial number(0)\r\n7\r\ncar mass [kg](2)\r\n1500\r\nnumber of gears (reverse + neutral + forward)(3)\r\n8\r\n"
                           "gear ratios (manual)(8)\r\n-3.5,0,3.25,2.5,2,1.5,1.25,1\r\n";

/* BIGF of car.fce and carp.txt; returns its size */
static size_t make_viv(uint8_t *v, size_t cap, const uint8_t *fce, size_t fce_size)
{
    const size_t head = 16 + 2 * 8 + sizeof "car.fce" + sizeof "carp.txt", carp = sizeof CARP - 1, total = head + fce_size + carp;
    if (total > cap) return 0;
    memcpy(v, "BIGF", 4), le32(v + 4, (uint32_t)total), be32(v + 8, 2), be32(v + 12, (uint32_t)head);
    uint8_t *e = v + 16;
    be32(e, (uint32_t)head), be32(e + 4, (uint32_t)fce_size), memcpy(e + 8, "car.fce", sizeof "car.fce"), e += 8 + sizeof "car.fce";
    be32(e, (uint32_t)(head + fce_size)), be32(e + 4, (uint32_t)carp), memcpy(e + 8, "carp.txt", sizeof "carp.txt");
    memcpy(v + head, fce, fce_size), memcpy(v + head + fce_size, CARP, carp);
    return total;
}

static void test_mesh(void)
{
    uint8_t f[FCE];
    make_fce(f);
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_fce_read(f, sizeof f, &car, &err));
    CHECK_EQ_INT(car.n_vertices, VERTICES);
    CHECK_EQ_INT(car.n_triangles, TRIANGLES);
    CHECK_EQ_INT(car.n_parts, 2);
    CHECK_EQ_INT(car.n_dummies, 1);
    CHECK_EQ_INT(car.n_colours, 1);
    if (car.n_parts == 2 && car.vertices != NULL && car.triangles != NULL) {
        CHECK(strcmp(car.parts[1].name, "left front wheel") == 0);
        CHECK_EQ_INT(car.parts[1].first_vertex, 4);
        CHECK_EQ_INT(car.parts[1].vertices, 3);
        CHECK_EQ_INT(car.parts[1].first_triangle, 2);
        CHECK_EQ_INT(car.parts[1].triangles, 1);
        CHECK(car.parts[1].centre[0] == -1.0f && car.parts[1].centre[2] == 2.0f);
        CHECK(car.vertices[5][0] == 5.0f && car.normals[5][1] == 1.0f);
        CHECK_EQ_INT(car.triangles[1].v[2], 3);
        CHECK_EQ_INT((int)car.triangles[1].flags, 8);
        CHECK(car.triangles[1].u[2] == 0.5f && car.triangles[1].t[0] == 0.5f);
        CHECK(strcmp(car.dummies[0].name, "HFLO") == 0 && car.dummies[0].at[2] == 2.5f);
        CHECK(car.half[2] == 2.5f);
        CHECK_EQ_INT(car.primary[0].transparency, 40);
        CHECK_EQ_INT(car.secondary[0].hue, 50);
    }
    nfs3_car_free(&car);
}

/* each breakage is refused with a reason and leaves nothing behind */
static void refused(size_t at, uint32_t value, size_t size)
{
    uint8_t f[FCE];
    make_fce(f);
    le32(f + at, value);
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(!nfs3_fce_read(f, size, &car, &err));
    CHECK(err.message[0] != '\0');
    CHECK(car.vertices == NULL && car.triangles == NULL && car.n_vertices == 0);
}

static void test_broken(void)
{
    refused(0x04, TRIANGLES, HEAD - 1);                  /* cut inside the header */
    refused(0x04, TRIANGLES, FCE - 1);                   /* cut inside the triangles */
    refused(0x04, 0x7fffffffu, FCE);                     /* more triangles than the file holds */
    refused(0x08, 0xffffffffu, FCE);
    refused(0x10, 0xfffffff0u, FCE);                     /* a table outside the file */
    refused(0xF8, NFS3_PARTS + 1, FCE);
    refused(0x34, NFS3_DUMMIES + 1, FCE);
    refused(0x7FC, NFS3_COLOURS + 1, FCE);
    refused(0x4FC, VERTICES + 1, FCE);                   /* a part past the vertices */
    refused(0x6FC + 4, 2, FCE);                          /* a part past the triangles */
    refused(TRIANGLE_AT + 4, 4, FCE);                    /* a corner outside its part */
}

static void test_carp(void)
{
    double v[16];
    const uint8_t *text = (const uint8_t *)CARP;
    const size_t n = sizeof CARP - 1;
    CHECK_EQ_INT(nfs3_carp_values(text, n, 2, v, 16), 1);
    CHECK(v[0] == 1500.0);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 8, v, 16), 8);
    CHECK(v[0] == -3.5 && v[7] == 1.0);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 8, v, 2), 8);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 9, v, 16), 0);
    CHECK_EQ_INT(nfs3_carp_values(text, 0, 2, v, 16), 0);
}

static void test_archive(void)
{
    uint8_t f[FCE], viv[FCE + 512];
    make_fce(f);
    const size_t n = make_viv(viv, sizeof viv, f, sizeof f);
    const uint8_t *member = NULL;
    size_t length = 0;
    CHECK(psx_bigf_member(viv, n, "car.fce", &member, &length));
    CHECK_EQ_INT((int)length, FCE);
}

/* DIR/disc (GameData/CarModel/TEST/Car.viv and a broken BAD/Car.viv) and DIR/disc.iso with the same */
static int write_disc(const char *dir)
{
    uint8_t f[FCE], viv[FCE + 512];
    make_fce(f);
    const size_t n = make_viv(viv, sizeof viv, f, sizeof f);
    static const char *const FOLDERS[] = { "disc", "disc/GameData", "disc/GameData/CarModel", "disc/GameData/CarModel/TEST", "disc/GameData/CarModel/BAD", "disc/GameData/CarModel/TRAFFIC" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    const struct { const char *name; const void *data; size_t size; } out[] = { { "TEST", viv, n }, { "BAD", "junk", 4 } };
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof path, "%s/disc/GameData/CarModel/%s/Car.viv", dir, out[i].name);
        FILE *to = fopen(path, "wb");
        if (to == NULL) return 0;
        const int ok = fwrite(out[i].data, 1, out[i].size, to) == out[i].size;
        if (fclose(to) != 0 || !ok) return 0;
    }
    const IsoBuildFile files[] = { { "GAMEDATA/CARMODEL/TEST/CAR.VIV", viv, n }, { "GAMEDATA/CARMODEL/BAD/CAR.VIV", "junk", 4 },
                                  { "GAMEDATA/CARMODEL/TRAFFIC/README", "a folder with no car of its own", 31 } };
    snprintf(path, sizeof path, "%s/disc.iso", dir);
    return iso_build(path, files, 3);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_disc(argv[2]) ? 0 : 1;
    test_mesh();
    test_broken();
    test_carp();
    test_archive();
    return TEST_REPORT();
}
