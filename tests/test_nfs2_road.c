/* The road of an NFS II track (core/formats/nfs2_road.c): a .COL made here (a level circle with lanes) is read; the road is centred on its lanes, its walls
 * move with it, a change of lanes is eased, and a file that is not one is refused. No NFS II data. */
#include "formats/nfs2_road.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { POINTS = 400, TABLE = 16 + 4, VROAD = 8 + 36 * POINTS, SIZE = TABLE + VROAD };
#define RADIUS 400.0

static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void put_fixed(uint8_t *p, double v) { put_u32(p, (uint32_t)(int32_t)lround(v * 65536)); }
static void put_wall(uint8_t *p, double metres) { const unsigned v = (unsigned)lround(metres * 256); p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put_unit(uint8_t *p, double x, double y, double z) { p[0] = (uint8_t)(int8_t)lround(x * 127), p[1] = (uint8_t)(int8_t)lround(y * 127), p[2] = (uint8_t)(int8_t)lround(z * 127); }

typedef struct { int left, right; } Lanes;

/* a right-hand circle of RADIUS from (100, 20, 300): 3 m lanes, `lanes(i)` of them on each side, walls 8 m left and 12 m right */
static void circle(uint8_t d[SIZE], Lanes (*lanes)(int))
{
    memset(d, 0, SIZE);
    memcpy(d, "COLL", 4);
    put_u32(d + 4, 11), put_u32(d + 8, SIZE), put_u32(d + 12, 1), put_u32(d + 16, TABLE - 16);
    put_u32(d + TABLE, VROAD);
    d[TABLE + 4] = 15, d[TABLE + 6] = (uint8_t)(POINTS & 0xff), d[TABLE + 7] = (uint8_t)(POINTS >> 8);
    for (int i = 0; i < POINTS; ++i) {
        uint8_t *r = d + TABLE + 8 + 36 * i;
        const double a = 2 * M_PI * i / POINTS;
        put_fixed(r, 100 + RADIUS - RADIUS * cos(a)), put_fixed(r + 4, 20), put_fixed(r + 8, 300 + RADIUS * sin(a));
        put_unit(r + 12, 0, 1, 0);
        put_unit(r + 15, sin(a), 0, cos(a));
        put_unit(r + 18, cos(a), 0, -sin(a));
        put_wall(r + 26, 8), put_wall(r + 28, 12);
        r[31] = (uint8_t)(lanes(i).left << 4 | lanes(i).right);
        r[32] = r[33] = 6;   /* half metres */
    }
}

static Lanes both_two(int i) { (void)i; return (Lanes){ 2, 2 }; }
static Lanes wider_right(int i) { (void)i; return (Lanes){ 1, 3 }; }
static Lanes all_right(int i) { (void)i; return (Lanes){ 0, 4 }; }
static Lanes opens(int i) { return (Lanes){ 1, i >= 100 && i < 300 ? 5 : 1 }; }

static uint8_t data[SIZE];

static Nfs3RoadPoint *read_circle(Lanes (*lanes)(int))
{
    circle(data, lanes);
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {0};
    CHECK(nfs2_road_read(data, SIZE, &points, &count, &err));
    if (points == NULL) fprintf(stderr, "%s\n", err.message);
    else CHECK_EQ_INT(count, POINTS);
    return points;
}

static void check_symmetric(void)
{
    Nfs3RoadPoint *p = read_circle(both_two);
    if (p == NULL) return;
    CHECK(fabs(p[0].position[0] - 100) < 0.15 && fabs(p[0].position[1] - 20) < 1e-3 && fabs(p[0].position[2] - 300) < 0.15);
    CHECK(fabs(p[0].forward[2] - 1) < 0.01 && fabs(p[0].right[0] - 1) < 0.01);
    CHECK(fabs(p[0].half - 6) < 1e-6);
    CHECK(fabs(p[0].wall_left - 8) < 1e-3 && fabs(p[0].wall_right - 12) < 1e-3);
    TrackGenNode *nodes = NULL;
    int made = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_nodes(p, POINTS, 128, &nodes, &made, &err));
    free(p);
    if (nodes == NULL) return;
    CHECK(fabs(nodes[0].width - 48) < 0.01);   /* the file's own 6 m, not the walls' */
    CHECK(fabs(nodes[0].side[TRACK_GEN_LEFT].barrier - 16) < 0.1 && fabs(nodes[0].side[TRACK_GEN_RIGHT].barrier - 48) < 0.1);
    free(nodes);
}

/* 3 m on the left and 9 on the right: the middle of the road is 3 m to the right (+x at the start), 6 m from each edge */
static void check_recentred(void)
{
    Nfs3RoadPoint *p = read_circle(wider_right);
    if (p == NULL) return;
    CHECK(fabs(p[0].position[0] - 103) < 0.15 && fabs(p[0].position[2] - 300) < 0.15);
    CHECK(fabs(p[0].half - 6) < 1e-6);
    CHECK(fabs(p[0].wall_left - 11) < 0.01 && fabs(p[0].wall_right - 9) < 0.01);
    free(p);
    p = read_circle(all_right);
    if (p == NULL) return;
    CHECK(fabs(p[0].position[0] - 106) < 0.15 && fabs(p[0].half - 6) < 1e-6);
    CHECK(fabs(p[0].wall_left - 14) < 0.01 && fabs(p[0].wall_right - 6) < 0.01);
    free(p);
}

/* four lanes open on the right at once: the middle moves over five records and not in one step, and the road past 12 m wide is as wide as the file says */
static void check_eased(void)
{
    Nfs3RoadPoint *p = read_circle(opens);
    if (p == NULL) return;
    double most = 0;
    for (int i = 0; i < POINTS; ++i) {
        const double step = fabs((p[(i + 1) % POINTS].half) - p[i].half);
        if (step > most) most = step;
    }
    CHECK(most > 0 && most < 1.3);   /* 6 m in five steps */
    CHECK(fabs(p[200].half - 9) < 1e-6 && fabs(p[0].half - 3) < 1e-6);
    TrackGenNode *nodes = NULL;
    int made = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_nodes(p, POINTS, 128, &nodes, &made, &err));
    free(p);
    if (nodes == NULL) return;
    CHECK(fabs(nodes[(made - 1) / 2].width - 72) < 0.01);
    free(nodes);
}

/* one record 3 m to the side of its road: the axis is a mean of five records, so the kink is eased and the road stays round */
static void check_axis_eased(void)
{
    circle(data, both_two);
    put_fixed(data + TABLE + 8, 100 + 3);   /* record 0's x */
    Nfs3RoadPoint *p = NULL;
    int count = 0;
    ExchangeError err = {0};
    CHECK(nfs2_road_read(data, SIZE, &p, &count, &err));
    if (p == NULL) return;
    CHECK(p[0].position[0] - 100 < 0.8 && p[2].position[0] - p[3].position[0] < 1);
    CHECK(fabs(p[200].position[0] - 900) < 0.15);   /* elsewhere the circle is where it was */
    free(p);
}

static void check_refusals(void)
{
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {0};
    circle(data, both_two);
    CHECK(!nfs2_road_read(data, 12, &points, &count, &err));
    CHECK(!nfs2_road_read(data, SIZE - 40, &points, &count, &err));
    data[TABLE + 8 + 36 * 7 + 31] = 0;   /* a record with no lane on either side */
    CHECK(!nfs2_road_read(data, SIZE, &points, &count, &err));
    circle(data, both_two);
    data[TABLE + 8 + 36 * 7 + 32] = data[TABLE + 8 + 36 * 7 + 33] = 0;
    CHECK(!nfs2_road_read(data, SIZE, &points, &count, &err));
    /* NFS III's record has 4 bytes and then each vector with a pad: read as NFS II's, the vectors are not unit ones */
    circle(data, both_two);
    for (int i = 0; i < POINTS; ++i) {
        uint8_t *r = data + TABLE + 8 + 36 * i;
        memset(r + 12, 0, 24);
        r[17] = 127, r[22] = 127, r[24] = 127;
        put_fixed(r + 28, 9), put_fixed(r + 32, 9);
    }
    CHECK(!nfs2_road_read(data, SIZE, &points, &count, &err));
    CHECK(strstr(err.message, "Need for Speed II") != NULL);
    CHECK(points == NULL);
}

/* made-up damage: no read or write outside the file, whatever it holds (run under ASan) */
static void check_damaged(void)
{
    uint32_t seed = 1;
    for (int round = 0; round < 400; ++round) {
        circle(data, opens);
        for (int k = 0; k < 8; ++k) {
            seed = seed * 1103515245u + 12345u;
            const size_t at = (seed >> 8) % (round & 1 ? (size_t)TABLE + 8 : (size_t)SIZE);
            seed = seed * 1103515245u + 12345u;
            data[at] = (uint8_t)(seed >> 16);
        }
        seed = seed * 1103515245u + 12345u;
        const size_t size = round % 4 == 0 ? (seed >> 8) % SIZE : SIZE;
        uint8_t *exact = malloc(size ? size : 1);
        if (exact == NULL) return;
        memcpy(exact, data, size);
        Nfs3RoadPoint *points = NULL;
        int count = 0;
        ExchangeError err = {0};
        if (nfs2_road_read(exact, size, &points, &count, &err)) free(points);
        free(exact);
    }
}

int main(void)
{
    check_symmetric();
    check_recentred();
    check_eased();
    check_axis_eased();
    check_refusals();
    check_damaged();
    return TEST_REPORT();
}
