/* The virtual road of a High Stakes track (core/formats/hs_road.c): an .FRD's head made here is read; cut short, of another game or with numbers that are not
 * numbers, it is refused. No High Stakes data.
 * `--disc DIR` writes a made-up disc's DIR/DATA/TRACKS/PARK/TR.FRD (DIR/DATA/TRACKS/PARK must exist): a flat circle, for studio_hs_track.sh. */
#include "formats/hs_road.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RECORDS = 12, HEAD = 36, RECORD = 84, SIZE = HEAD + RECORDS * RECORD };

static uint8_t file[SIZE];

static void put_u32(size_t at, uint32_t v) { for (int i = 0; i < 4; ++i) file[at + i] = (uint8_t)(v >> (8 * i)); }
static void put_float(size_t at, float v) { uint32_t bits; memcpy(&bits, &v, 4); put_u32(at, bits); }

/* record i: at (i, 2i, 3i), going along z, right along -x... walls 10 + i and 20 + i metres out */
static void make(void)
{
    memset(file, 0, sizeof file);
    put_u32(0, 0xbeef0058u);
    put_u32(28, 1);              /* two blocks of 8 */
    put_u32(32, RECORDS);
    for (int i = 0; i < RECORDS; ++i) {
        const size_t at = HEAD + (size_t)i * RECORD;
        const float v[14] = { (float)i, (float)(2 * i), (float)(3 * i), 0, 1, 0, 0, 0, 1, 1, 0, 0, (float)(10 + i), (float)(20 + i) };
        for (int k = 0; k < 14; ++k) put_float(at + 4 * (size_t)k, v[k]);
    }
}

static int refused(size_t size)
{
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {{0}};
    const int ok = hs_road_read(file, size, &points, &count, &err);
    free(points);
    return !ok && err.message[0] != '\0';
}

/* a circle of 400 m, a record every 4.6 m or so, walls 12 m out; right = up x forward */
static int write_disc(const char *dir)
{
    enum { N = 544 };
    static uint8_t circle[HEAD + N * RECORD];
    uint8_t *out = circle;
    const uint32_t head[2] = { (N - 1) / 8, N };
    memcpy(out, "\x58\x00\xef\xbe", 4);
    for (int i = 0; i < 2; ++i)
        for (int k = 0; k < 4; ++k) out[28 + 4 * i + k] = (uint8_t)(head[i] >> (8 * k));
    for (int i = 0; i < N; ++i) {
        const double t = 6.283185307179586 * i / N, c = cos(t), s = sin(t);
        const float v[14] = { (float)(400 * c), 0, (float)(400 * s), 0, 1, 0, (float)-s, 0, (float)c, (float)c, 0, (float)s, 12, 12 };
        for (int k = 0; k < 14; ++k) {
            uint32_t bits;
            memcpy(&bits, &v[k], 4);
            for (int b = 0; b < 4; ++b) out[HEAD + i * RECORD + 4 * k + b] = (uint8_t)(bits >> (8 * b));
        }
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/DATA/TRACKS/PARK/TR.FRD", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 1;
    const int ok = fwrite(circle, 1, sizeof circle, f) == sizeof circle;
    return fclose(f) == 0 && ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--disc") == 0) return write_disc(argv[2]);
    make();
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {{0}};
    CHECK(hs_road_read(file, sizeof file, &points, &count, &err));
    CHECK_EQ_INT(count, RECORDS);
    if (count == RECORDS) {
        const Nfs3RoadPoint *p = &points[5];
        CHECK(p->position[0] == 5 && p->position[1] == 10 && p->position[2] == 15);
        CHECK(p->forward[2] == 1 && p->right[0] == 1);
        CHECK(p->wall_left == 15 && p->wall_right == 25 && p->half == 0);
    }
    free(points);

    CHECK(refused(sizeof file - 1));
    CHECK(refused(20));
    make(), put_u32(0, 0x4c4c4f43u);          CHECK(refused(sizeof file));
    make(), put_u32(28, 7);                   CHECK(refused(sizeof file));   /* the blocks do not match the records */
    make(), put_u32(32, 3), put_u32(28, 0);   CHECK(refused(sizeof file));   /* too short a road */
    make(), put_u32(32, 0xffffffffu);         CHECK(refused(sizeof file));
    make(), put_float(HEAD + 4, NAN);         CHECK(refused(sizeof file));
    make(), put_float(HEAD + 48, INFINITY);   CHECK(refused(sizeof file));
    return TEST_REPORT();
}
