/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Need for Speed II SE car adapter on a made-up mesh and texture bank: a body of a painted quad and a mirrored one, a far body and four wheels.
 * No byte here comes from a disc.
 * `test_nfs2_model write DIR` leaves DIR a made-up disc with that car as "f355", for tests/studio_nfs2.sh. */
#include "formats/nfs2_model.h"
#include "formats/png.h"
#include "formats/qfs.h"
#include "test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0777)
#endif

static void put_le16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)((uint32_t)v >> 8); }
static void put_le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

typedef struct { int flags; int v[4]; const char *texture; } Poly;

/* a part at `p`, its position (x, y, z) in 1/65536 m, four corners `quad` (1/256 m) and its polygons; returns its bytes */
static size_t make_part(uint8_t *p, int x, int y, int z, const int (*quad)[3], int vertices, const Poly *polys, int polygons)
{
    put_le32(p, (uint32_t)vertices), put_le32(p + 4, (uint32_t)polygons);
    put_le32(p + 8, (uint32_t)x), put_le32(p + 12, (uint32_t)y), put_le32(p + 16, (uint32_t)z);
    size_t at = 52;
    for (int i = 0; i < vertices + vertices % 2; i++, at += 6)
        for (int k = 0; k < 3; k++) put_le16(p + at + 2 * k, i < vertices ? quad[i][k] : 0);
    for (int i = 0; i < polygons; i++, at += 12) {
        put_le32(p + at, (uint32_t)polys[i].flags);
        for (int k = 0; k < 4; k++) p[at + 4 + k] = (uint8_t)polys[i].v[k];
        memcpy(p + at + 8, polys[i].texture, 4);
    }
    return at;
}

/* part 0 a roof quad and its mirror, part 21 the far body, parts 12 to 19 the wheels two by corner; the rest empty */
static size_t make_geo(uint8_t *out, size_t cap, const char *roof_texture)
{
    memset(out, 0, cap);
    put_le32(out, 2);
    size_t at = 140;
    static const int roof[4][3] = { { -200, 150, 200 }, { 200, 150, 200 }, { 200, 150, -200 }, { -200, 150, -200 } };
    static const int wheel[4][3] = { { 0, -88, -88 }, { 0, 88, -88 }, { 0, 88, 88 }, { 0, -88, 88 } };
    const Poly near[2] = { { 2, { 0, 1, 2, 3 }, roof_texture }, { 6, { 1, 0, 3, 2 }, "a000" } };
    const Poly far = { 1, { 0, 1, 2, 2 }, "a001" };
    for (int i = 0; i < NFS2_GEO_PARTS; i++) {
        if (i == 0) at += make_part(out + at, 0, 39321, 0, roof, 4, near, 2);
        else if (i == 21) at += make_part(out + at, 0, 39321, 0, roof, 4, &far, 1);
        else if (i >= 12 && i < 20) {
            const int corner = (i - 12) / 2, x = corner % 2 ? 55575 : -55575, z = corner < 2 ? 78216 : -97205;
            const Poly side = { 2, { 0, 1, 2, 3 }, "a001" };
            /* the disc's rear wheels stand near the middle and carry their side in the vertices */
            const int inward = corner < 2 ? 0 : corner % 2 ? -1 : 1;
            int moved[4][3];
            for (int k = 0; k < 4; k++) moved[k][0] = wheel[k][0] + inward * 256, moved[k][1] = wheel[k][1], moved[k][2] = wheel[k][2];
            at += make_part(out + at, inward ? inward * -6554 : x, 520, z, (const int (*)[3])moved, 4, &side, 1);
        } else at += make_part(out + at, 0, 0, 0, roof, 0, NULL, 0);
    }
    return at;
}

/* a traffic vehicle's mesh: the body in part 21 and the four wheels together in part 23 (a face and a tread each), parts 0 to 19 empty */
static size_t make_traffic_geo(uint8_t *out, size_t cap)
{
    memset(out, 0, cap);
    put_le32(out, 2);
    size_t at = 140;
    static const int roof[4][3] = { { -200, 150, 200 }, { 200, 150, 200 }, { 200, 150, -200 }, { -200, 150, -200 } };
    static const Poly body = { 2, { 0, 1, 2, 3 }, "a000" };
    int wheels[32][3];
    Poly polys[8];
    for (int w = 0; w < 4; w++) {
        const int side = w % 2 ? 1 : -1, z = w < 2 ? 400 : -400, x = side * 230;
        const int face[4][3] = { { x, 0, z - 80 }, { x, 130, z - 80 }, { x, 130, z + 80 }, { x, 0, z + 80 } };
        const int tread[4][3] = { { x, 0, z }, { side * 300, 0, z }, { side * 300, 130, z }, { x, 130, z } };
        memcpy(wheels + 8 * w, face, sizeof face), memcpy(wheels + 8 * w + 4, tread, sizeof tread);
        polys[2 * w] = (Poly){ 2, { 8 * w, 8 * w + 1, 8 * w + 2, 8 * w + 3 }, "a001" };
        polys[2 * w + 1] = (Poly){ 2, { 8 * w + 4, 8 * w + 5, 8 * w + 6, 8 * w + 7 }, "a001" };
    }
    for (int i = 0; i < NFS2_GEO_PARTS; i++) {
        if (i == 21) at += make_part(out + at, 0, 39321, 0, roof, 4, &body, 1);
        else if (i == 23) at += make_part(out + at, 0, 0, 0, (const int (*)[3])wheels, 32, polys, 8);
        else at += make_part(out + at, 0, 0, 0, roof, 0, NULL, 0);
    }
    return at;
}

/* an SHPI of a palette (0 clear, 1 a pure green, 2 one with some red and blue as the disc's paint has, 3 red) and two 4 x 2 bitmaps: a000 half green half red, a001 all red with a clear corner */
static size_t make_bank_wide(uint8_t *out, size_t cap, int wide)
{
    memset(out, 0, cap);
    memcpy(out, "SHPI", 4);
    put_le32(out + 8, 3);
    memcpy(out + 12, "GIMX", 4);
    const size_t dir = 16, first = dir + 3 * 8;
    const char *names[3] = { "0000", "a000", "a001" };
    size_t at = first;
    for (int i = 0; i < 3; i++) {
        memcpy(out + dir + (size_t)i * 8, names[i], 4);
        put_le32(out + dir + (size_t)i * 8 + 4, (uint32_t)at);
        const int w = i == 0 ? 256 : i == 1 ? wide : 4, h = i == 0 ? 1 : 2;
        const size_t payload = i == 0 ? 1024 : (size_t)(w * h);
        out[at] = i == 0 ? 0x2A : 0x7B;
        put_le16(out + at + 4, w), put_le16(out + at + 6, h);
        uint8_t *data = out + at + 16;
        if (i == 0) {
            static const uint8_t colours[4][4] = { { 9, 9, 9, 0 }, { 0, 0xBD, 0, 255 }, { 1, 134, 43, 255 }, { 0x0B, 0x0A, 0xA0, 255 } };
            memcpy(data, colours, sizeof colours);
        } else {
            static const uint8_t half[8] = { 1, 2, 3, 3, 2, 1, 3, 3 }, red[8] = { 0, 3, 3, 3, 3, 3, 3, 3 };
            for (size_t k = 0; k < payload; k++) data[k] = (i == 1 ? half : red)[k % 8];
        }
        at += 16 + payload;
    }
    put_le32(out + 4, (uint32_t)at);
    return at;
}

static size_t make_bank(uint8_t *out, size_t cap) { return make_bank_wide(out, cap, 4); }

static int count(const char *text, const char *line_start)
{
    int n = 0;
    for (const char *p = text; p != NULL && *p != '\0'; p = strchr(p, '\n') != NULL ? strchr(p, '\n') + 1 : NULL)
        n += strncmp(p, line_start, strlen(line_start)) == 0;
    return n;
}

/* the mean x of the vertices of the OBJ's object `name` */
static double object_x(const char *obj, const char *name)
{
    const char *at = strstr(obj, name);
    if (at == NULL) return 0;
    double sum = 0, x = 0;
    int n = 0;
    for (at = strchr(at, '\n'); at != NULL && strncmp(at + 1, "o ", 2) != 0; at = strchr(at + 1, '\n'))
        if (sscanf(at + 1, "v %lf", &x) == 1) sum += x, n++;
    return n > 0 ? sum / n : 0;
}

static void test_model(void)
{
    static uint8_t file[8000], bank[4000];
    const size_t size = make_geo(file, sizeof file, "a000"), bank_size = make_bank(bank, sizeof bank);
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    Nfs3Model m;
    CHECK(nfs2_model_make(&geo, bank, bank_size, &m, &err));
    if (m.high == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    CHECK_EQ_INT(count(m.high, "o "), 5);   /* body and four wheels */
    CHECK(strstr(m.high, "o wheel_fl\n") != NULL && strstr(m.high, "o wheel_rr\n") != NULL);
    CHECK_EQ_INT(count(m.high, "f "), 2 * 2 + 4);   /* two quads as two triangles each, and a face a wheel */
    CHECK(object_x(m.high, "o wheel_fl\n") < -0.5 && object_x(m.high, "o wheel_rl\n") < -0.5);   /* each on its own side */
    CHECK(object_x(m.high, "o wheel_fr\n") > 0.5 && object_x(m.high, "o wheel_rr\n") > 0.5);
    CHECK_EQ_INT(count(m.low, "f "), 1 + 4);
    PngImage picture = { 0 };
    CHECK(png_read(m.png, m.png_len, &picture) == PNG_OK);
    CHECK(picture.width >= 4 && picture.width <= 512 && picture.height >= 2 && picture.height <= 512);
    /* the right way up: a001's clear corner is its top left one, with red to its right and below it */
    int upright = 0;
    for (size_t y = 0; y + 1 < picture.height; y++)
        for (size_t x = 0; x + 1 < picture.width; x++) {
            const uint8_t *at = picture.pixels + 4 * (y * picture.width + x), *right = at + 4, *below = at + 4 * picture.width;
            upright += at[3] == 0 && right[3] != 0 && right[0] == 0xA0 && below[3] != 0 && below[0] == 0xA0;
        }
    CHECK(upright > 0);
    png_free(picture.pixels);
    CHECK(m.paints[0] != '\0');   /* colours to choose */
    CHECK(m.mask != NULL && m.wheel != NULL);
    PngImage mask;
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
    if (m.mask != NULL) {
        int painted = 0;
        for (int i = 0; i < (int)(mask.width * mask.height); i++) painted += mask.pixels[4 * i + 3] == 0;
        CHECK_EQ_INT(painted, 4);   /* a000's four green texels, both greens */
        png_free(mask.pixels);
    }
    CHECK(m.scale > 100 && m.scale < 150);
    nfs3_model_free(&m);
}

/* every face corner of the body: the higher the vertex, the nearer the picture's top (the disc lists a wall's two low corners first) */
static void test_upright(void)
{
    static uint8_t file[8000], bank[4000];
    const size_t size = make_geo(file, sizeof file, "a000"), bank_size = make_bank(bank, sizeof bank);
    static const int wall[4][3] = { { 200, 0, -200 }, { -200, 0, -200 }, { -200, 150, -200 }, { 200, 150, -200 } };
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++) put_le16(file + 140 + 52 + 6 * i + 2 * k, wall[i][k]);   /* part 0's corners */
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    Nfs3Model m;
    CHECK(nfs2_model_make(&geo, bank, bank_size, &m, &err));
    if (m.high == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    double y[64], v[64];
    int ny = 0, nv = 0, low = 0, high = 0, wrong = 0;
    const char *end = strstr(m.high, "o wheel");
    CHECK(end != NULL);
    for (const char *p = m.high; p != NULL && end != NULL && p < end; p = strchr(p, '\n') != NULL ? strchr(p, '\n') + 1 : NULL) {
        double x, a, b;
        int p0, t0, p1, t1, p2, t2;
        if (ny < 64 && sscanf(p, "v %lf %lf", &x, &a) == 2) y[ny++] = a;
        else if (nv < 64 && sscanf(p, "vt %lf %lf", &a, &b) == 2) v[nv++] = b;
        else if (sscanf(p, "f %d/%d %d/%d %d/%d", &p0, &t0, &p1, &t1, &p2, &t2) == 6) {
            const int at[3][2] = { { p0, t0 }, { p1, t1 }, { p2, t2 } };
            double least = 1e9, most = -1e9, under = 1e9, over = -1e9;
            for (int k = 0; k < 3; k++) {
                const double up = y[at[k][0] - 1], row = v[at[k][1] - 1];
                least = up < least ? up : least, most = up > most ? up : most;
                under = row < under ? row : under, over = row > over ? row : over;
            }
            for (int k = 0; k < 3; k++) {
                const int top = y[at[k][0] - 1] > (least + most) / 2;
                top ? high++ : low++;
                wrong += top != (v[at[k][1] - 1] > (under + over) / 2);
            }
        }
    }
    CHECK(low > 0 && high > 0);
    CHECK_EQ_INT(wrong, 0);
    nfs3_model_free(&m);
}

static void test_traffic(void)
{
    static uint8_t file[8000], bank[4000];
    const size_t size = make_traffic_geo(file, sizeof file), bank_size = make_bank(bank, sizeof bank);
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    Nfs3Model m;
    CHECK(nfs2_model_make(&geo, bank, bank_size, &m, &err));
    if (m.high == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    CHECK_EQ_INT(count(m.high, "o "), 5);   /* body and four wheels */
    CHECK(object_x(m.high, "o wheel_fl\n") < -0.5 && object_x(m.high, "o wheel_rl\n") < -0.5);
    CHECK(object_x(m.high, "o wheel_fr\n") > 0.5 && object_x(m.high, "o wheel_rr\n") > 0.5);
    CHECK_EQ_INT(count(m.high, "f "), 1 * 2 + 4);   /* the body's quad, and a face a wheel */
    CHECK_EQ_INT(count(m.low, "f "), 1 * 2 + 4);
    /* its wheels are painted on its sides, the disc's wheel part is only a black backing: the wheel drawn over them is clear */
    PngImage wheel = { 0 };
    CHECK(m.wheel != NULL && png_read(m.wheel, m.wheel_len, &wheel) == PNG_OK);
    int solid = 0;
    for (size_t i = 0; wheel.pixels != NULL && i < (size_t)wheel.width * wheel.height; i++) solid += wheel.pixels[4 * i + 3] != 0;
    CHECK(wheel.pixels != NULL);
    CHECK_EQ_INT(solid, 0);
    png_free(wheel.pixels);
    nfs3_model_free(&m);
}

static void test_wide_texture(void)
{
    static uint8_t file[8000], bank[8000];
    const size_t size = make_geo(file, sizeof file, "a000"), bank_size = make_bank_wide(bank, sizeof bank, 512);   /* wider than the first sheet tried */
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    Nfs3Model m;
    CHECK(nfs2_model_make(&geo, bank, bank_size, &m, &err));
    PngImage picture;
    CHECK(png_read(m.png, m.png_len, &picture) == PNG_OK);
    CHECK(picture.width >= 512);
    png_free(picture.pixels);
    nfs3_model_free(&m);
}

static void test_broken(void)
{
    static uint8_t file[8000], bank[4000];
    const size_t size = make_geo(file, sizeof file, "zzzz"), bank_size = make_bank(bank, sizeof bank);
    Nfs2Geo geo;
    ExchangeError err = { { 0 } };
    CHECK(nfs2_geo_read(file, size, &geo, &err));
    Nfs3Model m;
    CHECK(!nfs2_model_make(&geo, bank, bank_size, &m, &err));   /* a texture the bank does not have */
    CHECK(strstr(err.message, "zzzz") != NULL);
    const size_t good = make_geo(file, sizeof file, "a000");
    CHECK(nfs2_geo_read(file, good, &geo, &err));
    CHECK(!nfs2_model_make(&geo, (const uint8_t *)"junk of no bank at all", 22, &m, &err));
    for (size_t cut = 0; cut < bank_size; cut += 13) {   /* a cut bank is refused, and never read outside (ASan) */
        uint8_t *only = malloc(cut + 1);
        CHECK(only != NULL);
        if (only == NULL) return;
        memcpy(only, bank, cut);
        memset(&err, 0, sizeof err);
        CHECK(!nfs2_model_make(&geo, only, cut, &m, &err));
        free(only);
    }
    memset(&geo.part[12], 0, sizeof geo.part[12]);
    memset(&geo.part[13], 0, sizeof geo.part[13]);
    CHECK(!nfs2_model_make(&geo, bank, bank_size, &m, &err));   /* a car with no front left wheel */
}

static void put_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }

static int write_file(const char *dir, const char *rel, const uint8_t *data, size_t size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    FILE *to = fopen(path, "wb");
    if (to == NULL) return 0;
    const int ok = fwrite(data, 1, size, to) == size;
    return fclose(to) == 0 && ok;
}

/* a disc's folder with the one car: its archive (the .dat and the mesh) and its packed textures */
static int write_disc(const char *dir)
{
    static const char *const FOLDERS[] = { "disc", "disc/GameData", "disc/GameData/Sim", "disc/GameData/Sim/CarData", "disc/GameData/CarModel", "disc/GameData/CarModel/PC" };
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    static uint8_t geo[8000], bus[8000], bank[4000], packed[8000], viv[20000];
    const size_t geo_size = make_geo(geo, sizeof geo, "a000"), bank_size = make_bank(bank, sizeof bank);
    size_t packed_size = 0;
    if (qfs_compress_bound(bank_size) > sizeof packed || qfs_compress(bank, bank_size, packed, sizeof packed, &packed_size) != QFS_OK) return 0;
    const size_t bus_size = make_traffic_geo(bus, sizeof bus);
    static const char *const NAMES[4] = { "f355.dat", "f355.geo", "strd.dat", "sbus.geo" };   /* strd has no mesh; the school bus is traffic: a mesh alone */
    const size_t sizes[4] = { 524, geo_size, 524, bus_size };
    uint8_t dat[524] = { 0 };   /* 6000 rpm, gears at 20, 30, 40 and 60 m/s */
    static const unsigned TOP[4] = { 20, 30, 40, 60 };
    put_le32(dat + 4, 6000u << 16);
    for (int g = 0; g < 4; g++) put_le32(dat + 8 + 4 * g, TOP[g] << 16);
    for (int k = 0; k < 30; k++) put_le32(dat + 0x24 + 4 * k, 800u << 16);
    memcpy(viv, "BIGF", 4);
    put_be32(viv + 8, 4);
    size_t at = 16, data = 16 + 4 * (8 + sizeof "f355.dat");
    for (int i = 0; i < 4; i++, at += 8 + sizeof "f355.dat") {
        put_be32(viv + at, (uint32_t)data), put_be32(viv + at + 4, (uint32_t)sizes[i]);
        memcpy(viv + at + 8, NAMES[i], sizeof "f355.dat");
        memcpy(viv + data, i == 1 ? geo : i == 3 ? bus : dat, sizes[i]);
        data += sizes[i];
    }
    put_be32(viv + 4, (uint32_t)data);
    return write_file(dir, "disc/GameData/Sim/CarData/CarData.viv", viv, data) && write_file(dir, "disc/GameData/CarModel/PC/F355.QFS", packed, packed_size) &&
           write_file(dir, "disc/GameData/CarModel/PC/SBUS.QFS", packed, packed_size);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_disc(argv[2]) ? 0 : 1;
    test_model();
    test_upright();
    test_traffic();
    test_wide_texture();
    test_broken();
    return TEST_REPORT();
}
