/* The road of an NFS III track (core/formats/nfs3_road.c): a .COL made here (a banked, climbing circle) is read, and its nodes keep its length, heading, grade,
 * bank side and walls. No NFS III data. */
#include "formats/chunk.h"
#include "formats/fam_spec.h"
#include "formats/nfs3_road.h"
#include "formats/track_frame.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "test.h"
#include "disc_track_checks.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { POINTS = 400, HEADER = 16 + 8, VROAD = 8 + 36 * POINTS, BLOCK0 = 16 };
#define RADIUS 400.0
#define BANK_DEGREES 10.0

static void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void put_fixed(uint8_t *p, double v) { put_u32(p, (uint32_t)(int32_t)lround(v * 65536)); }
static void put_unit(uint8_t *p, double x, double y, double z) { p[0] = (uint8_t)(int8_t)lround(x * 127); p[1] = (uint8_t)(int8_t)lround(y * 127); p[2] = (uint8_t)(int8_t)lround(z * 127); }

static uint8_t *next_u32(uint8_t *p, uint32_t v) { return put_u32(p, v), p + 4; }
static uint8_t *next_float(uint8_t *p, float v) { uint32_t bits; memcpy(&bits, &v, 4); return next_u32(p, bits); }

static int write_file(const char *dir, const char *name, const uint8_t *data, size_t size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/GAMEDATA/TRACKS/TRK002/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/* a right-hand circle of radius RADIUS from (100, 20, 300), its height a wave of 8 m, the right side (the inside) tilted `tilt` (the y of the right vector) */
static uint8_t *circle(double tilt, size_t *size)
{
    *size = HEADER + BLOCK0 + VROAD;
    uint8_t *d = calloc(1, *size);
    memcpy(d, "COLL", 4);
    put_u32(d + 4, 11);
    put_u32(d + 8, (uint32_t)*size);
    put_u32(d + 12, 2);
    put_u32(d + 16, 8);                 /* block 0: another one, not the road's */
    put_u32(d + 20, 8 + BLOCK0);
    put_u32(d + 24, BLOCK0);
    d[28] = 2;
    uint8_t *block = d + 24 + BLOCK0;
    put_u32(block, VROAD);
    block[4] = 15;
    block[6] = (uint8_t)(POINTS & 0xff), block[7] = (uint8_t)(POINTS >> 8);
    for (int i = 0; i < POINTS; ++i) {
        uint8_t *r = block + 8 + 36 * i;
        const double a = 2 * M_PI * i / POINTS;
        put_fixed(r, 100 + RADIUS - RADIUS * cos(a));
        put_fixed(r + 4, 20 + 8 * sin(a));
        put_fixed(r + 8, 300 + RADIUS * sin(a));
        put_unit(r + 16, 0, 1, 0);
        put_unit(r + 20, sin(a), 0, cos(a));
        put_unit(r + 24, cos(a) * sqrt(1 - tilt * tilt), tilt, -sin(a) * sqrt(1 - tilt * tilt));
        put_fixed(r + 28, 9);           /* walls: 9 m left, 14 m right */
        put_fixed(r + 32, 14);
    }
    return d;
}

static void check_read_and_nodes(double tilt)
{
    size_t size = 0;
    uint8_t *data = circle(tilt, &size);
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_read(data, size, &points, &count, &err));
    CHECK_EQ_INT(count, POINTS);
    free(data);
    if (points == NULL) return;
    CHECK(fabs(points[0].position[0] - 100) < 1e-4 && fabs(points[0].position[2] - 300) < 1e-4);
    CHECK(fabs(points[0].wall_left - 9) < 1e-4 && fabs(points[0].wall_right - 14) < 1e-4);
    TrackGenNode *nodes = NULL;
    int made = 0;
    CHECK(nfs3_road_nodes(points, count, 128, &nodes, &made, &err));
    free(points);
    if (nodes == NULL) { fprintf(stderr, "%s\n", err.message); return; }
    CHECK_EQ_INT(made, 513);
    double length = 0;
    for (int i = 0; i + 1 < made; ++i) {
        const double dx = (nodes[i + 1].position[0] - nodes[i].position[0]) / 65536.0, dz = (nodes[i + 1].position[2] - nodes[i].position[2]) / 65536.0;
        length += hypot(dx, dz);
    }
    CHECK(fabs(length - 2 * M_PI * RADIUS) < 5);
    CHECK_EQ_INT(nodes[0].position[0], 0);
    CHECK_EQ_INT(memcmp(nodes[made - 1].position, nodes[0].position, sizeof nodes[0].position), 0);
    const TrackGenNode *quarter = &nodes[128];                     /* a quarter round: heading east (a right turn from +z) */
    CHECK(fabs(quarter->heading - 0x1000) < 30);
    CHECK(fabs(nodes[0].grade - 100 * 8 / RADIUS) < 0.2);           /* dy/ds at the start of the wave */
    CHECK(fabs(nodes[0].width - 48) < 0.01);                        /* 6 m, the walls being further */
    CHECK(fabs(nodes[0].side[TRACK_GEN_LEFT].barrier - 24) < 0.1 && fabs(nodes[0].side[TRACK_GEN_RIGHT].barrier - 64) < 0.1);   /* past the road edge, 1/8 m */
    /* the bank's side: the generator's right axis at the node goes up or down as the road's right vector does */
    TrackFrame frame;
    track_frame_make((int32_t)lround(nodes[0].heading), 0, (int32_t)lround(nodes[0].bank / 360 * 0x4000), &frame);
    CHECK((frame.axis[0][1] > 0) == (tilt > 0));
    CHECK(fabs(fabs(nodes[0].bank) - BANK_DEGREES) < 0.3);
    uint8_t *tmpl = NULL, *out = NULL;
    size_t tsize = 0, len = 0;
    CHECK(track_template_generic(&tmpl, &tsize, &err));
    CHECK(tmpl != NULL && track_generate_ring_turned(nodes, made, tmpl, tsize, &out, &len, &err));
    if (out == NULL) fprintf(stderr, "%s\n", err.message);
    free(out), free(tmpl), free(nodes);
}

/* a wall further than a node holds (31.875 m from the centre) comes in as far as it can: the track is still built */
static void check_far_walls(void)
{
    size_t size = 0;
    uint8_t *data = circle(0, &size);
    for (int i = 0; i < POINTS; ++i) put_fixed(data + 24 + BLOCK0 + 8 + 36 * i + 32, 40);   /* the right wall */
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *nodes = NULL;
    int count = 0, made = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_read(data, size, &points, &count, &err));
    free(data);
    if (points != NULL) for (int i = 0; i < count; ++i) points[i].half = 14;   /* a wide road (NFS II gives its own): 14 m and 20 m more is past 31.875 */
    if (points == NULL || !nfs3_road_nodes(points, count, 128, &nodes, &made, &err)) { free(points); return; }
    CHECK(fabs(nodes[0].width + nodes[0].side[TRACK_GEN_RIGHT].barrier - 240) < 0.1);   /* 30 m from the centre */
    uint8_t *tmpl = NULL, *out = NULL;
    size_t tsize = 0, len = 0;
    CHECK(track_template_generic(&tmpl, &tsize, &err));
    CHECK(tmpl != NULL && track_generate_ring_turned(nodes, made, tmpl, tsize, &out, &len, &err));
    free(out), free(tmpl), free(points), free(nodes);
}

static void check_refusals(void)
{
    size_t size = 0;
    uint8_t *data = circle(0, &size);
    Nfs3RoadPoint *points = NULL;
    int count = 0;
    ExchangeError err = {0};
    CHECK(!nfs3_road_read(data, 12, &points, &count, &err));            /* too short */
    CHECK(!nfs3_road_read(data, size - 40, &points, &count, &err));     /* the road's records past the end */
    put_u32(data + 20, 0xfffffff0u);
    CHECK(!nfs3_road_read(data, size, &points, &count, &err));          /* a block offset past the end */
    put_u32(data + 20, 8 + BLOCK0);
    data[0] = 'X';
    CHECK(!nfs3_road_read(data, size, &points, &count, &err));
    CHECK(points == NULL);
    free(data);
}

/* the fewest segments (a power of two, as a circuit needs) that keep the nodes no further apart than the CD's */
static void check_segments(void)
{
    static Nfs3RoadPoint p[5];
    const double sides[] = { 100, 2513.0 / 4, 7982.0 / 4, 40000.0 / 4 };
    const int want[] = { 32, 128, 512, 512 };
    for (int s = 0; s < 4; ++s) {   /* a square of that side */
        for (int i = 0; i < 4; ++i) p[i] = (Nfs3RoadPoint){ .position = { (i == 1 || i == 2) ? sides[s] : 0, 0, i >= 2 ? sides[s] : 0 } };
        CHECK_EQ_INT(nfs3_road_segments(p, 4), want[s]);
    }
}

/* the speeds the computer drives at, a segment's 3 bytes: the CD's by how much the road turns in the next 145 m, round the ring */
static void check_speeds(void)
{
    enum { SEGMENTS = 64, NODES = 4 * SEGMENTS + 1 };
    static TrackGenNode n[NODES];
    static uint8_t got[3 * SEGMENTS];
    for (int i = 0; i < NODES; ++i) n[i] = (TrackGenNode){ .position = { 0, 0, i * (6 << 16) } };   /* 6 m apart */
    nfs3_road_speeds(n, NODES, got);
    CHECK_EQ_INT(got[0], 67);
    CHECK_EQ_INT(got[1], 27);
    CHECK_EQ_INT(got[2], 44);
    for (int i = 2; i < NODES; ++i) n[i].heading = 0x4000 / 11;   /* 33 degrees between node 1 and 2 */
    nfs3_road_speeds(n, NODES, got);
    CHECK_EQ_INT(got[0], 33);
    CHECK_EQ_INT(got[2], 20);
    CHECK_EQ_INT(got[3 * 32], 67);                    /* far from the bend */
    CHECK_EQ_INT(got[3 * (SEGMENTS - 3)], 33);        /* braking before the ring comes round to it */
    for (int i = 2; i < NODES; ++i) n[i].heading = 0x4000 - 0x4000 / 11;   /* the same bend to the left */
    nfs3_road_speeds(n, NODES, got);
    CHECK_EQ_INT(got[0], 33);
}

/* walls brought in to what stands there (a High Stakes cliff's foot): the barriers move, the road keeps its width */
static void check_walls_brought_in(void)
{
    size_t size = 0;
    uint8_t *data = circle(0, &size);
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *before = NULL, *after = NULL;
    int count = 0, made = 0, made_after = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_read(data, size, &points, &count, &err));
    free(data);
    if (points == NULL || !nfs3_road_nodes(points, count, 128, &before, &made, &err)) { free(points); return; }
    double (*feet)[2] = malloc((size_t)count * sizeof *feet);
    for (int i = 0; i < count; ++i) feet[i][0] = 4, feet[i][1] = INFINITY;
    nfs3_road_walls_to(points, count, (const double (*)[2])feet);
    CHECK(points[0].wall_left == 4);
    CHECK(nfs3_road_nodes(points, count, 128, &after, &made_after, &err) && made_after == made);
    if (after != NULL) {
        CHECK(fabs(after[0].width - before[0].width) < 1e-6);
        CHECK(after[0].side[TRACK_GEN_LEFT].barrier < before[0].side[TRACK_GEN_LEFT].barrier);
        CHECK(fabs(after[0].side[TRACK_GEN_RIGHT].barrier - before[0].side[TRACK_GEN_RIGHT].barrier) < 1e-6);
    }
    /* the road's nodes fall between points: a foot holds at the points beside it too, so no node stands looser than it */
    for (int i = 0; i < count; ++i) feet[i][0] = feet[i][1] = INFINITY;
    for (int i = 0; i < count; ++i) points[i].wall_left = points[i].wall_right = 12;
    feet[5][0] = 4, feet[0][1] = 5;
    nfs3_road_walls_to(points, count, (const double (*)[2])feet);
    CHECK(points[4].wall_left == 4 && points[5].wall_left == 4 && points[6].wall_left == 4);
    CHECK(points[5].wall_right == 9 && points[count / 2].wall_right == 12);
    /* no step: a car on the wide side would be left behind the barrier, so it closes in a metre a point, both ways */
    CHECK(points[3].wall_left == 5 && points[2].wall_left == 6 && points[7].wall_left == 5 && points[8].wall_left == 6);
    CHECK(points[13].wall_left == 11 && points[14].wall_left == 12);
    CHECK(points[count - 2].wall_right == 6 && points[2].wall_right == 6);   /* over the circuit's end too */
    CHECK(points[count - 1].wall_right == 5 && points[1].wall_right == 5);   /* a circuit: the ends are neighbours */
    free(feet), free(points), free(before), free(after);
}

/* the nodes of an NFS III road do not change: NFS II shares nfs3_road_nodes and adds its own half road (Nfs3RoadPoint.half), 0 here */
static void check_nodes_pinned(void)
{
    size_t size = 0;
    uint8_t *data = circle(sin(BANK_DEGREES * M_PI / 180), &size);
    Nfs3RoadPoint *points = NULL;
    TrackGenNode *nodes = NULL;
    int count = 0, made = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_read(data, size, &points, &count, &err));
    free(data);
    if (points == NULL || !nfs3_road_nodes(points, count, 128, &nodes, &made, &err)) { free(points); return; }
    long long sum = 0;
    for (int i = 0; i < made; ++i) {
        const TrackGenNode *n = &nodes[i];
        sum = sum * 31 % 1000000007 + llround(n->heading + n->grade * 100 + n->bank * 100 + n->width * 100 + n->side[0].barrier * 100 + n->side[1].barrier * 100)
              + n->position[0] + n->position[1] + n->position[2];
    }
    CHECK_EQ_INT((int)(sum % 1000000007), 643728858);
    free(points), free(nodes);
}

/* a stadium whose ends turn on 12 m: tighter than the game takes (16.5 degrees a node), so the ends are eased and the straights stay where they are */
static void check_hairpins_eased(void)
{
    enum { SIDE = 40, END = 8, ALL = 2 * (SIDE + END) };
    static Nfs3RoadPoint p[ALL];
    const double radius = 12, step = M_PI * radius / END;
    for (int i = 0; i < ALL; ++i) {
        const int k = i % (SIDE + END), half = i / (SIDE + END);
        double x = k < SIDE ? 0 : radius - radius * cos(M_PI * (k - SIDE) / END);
        double z = k < SIDE ? k * step : SIDE * step + radius * sin(M_PI * (k - SIDE) / END);
        if (half) x = 2 * radius - x, z = SIDE * step - z;
        p[i] = (Nfs3RoadPoint){ .position = { x, 0, z }, .forward = { 0, 0, 1 }, .right = { 1, 0, 0 }, .wall_left = 8, .wall_right = 8 };
    }
    TrackGenNode *nodes = NULL;
    int made = 0;
    ExchangeError err = {0};
    CHECK(nfs3_road_nodes(p, ALL, nfs3_road_segments(p, ALL), &nodes, &made, &err));
    if (nodes == NULL) return;
    double most = 0;
    for (int i = 1; i < made; ++i) {
        double turn = fabs(nodes[i].heading - nodes[i - 1].heading) * 360 / 0x4000;
        if (turn > 180) turn = 360 - turn;
        if (turn > most) most = turn;
    }
    CHECK(most <= 16.5);
    CHECK(most > 10);
    /* the middle of the first straight */
    CHECK(fabs(nodes[made / 8].position[0] / 65536.0) < 0.05);
    free(nodes);
}

/* TR02's ground: one flat square 5 m above the road, 200 m wide, round the first point (100, 20, 300), in one block of one finest polygon and a texture whose
 * picture is the .QFS's first */
enum { TOWN_SHAPES = 90 };

/* `shapes`: that many more corners of walls, each of its own size and placed twice (so none is joined into another).
 * `roof`: two polygons of the road's chunk that lie 6 m over it, as a covered bridge's roof does */
static int write_ground(const char *dir, int shapes, int roof)
{
    static uint8_t d[1 << 16];
    uint8_t *p = d + 28;
    p = next_u32(p, 0);                          /* one block */
    p += 12 + 4 * 12;
    p = next_u32(p, roof ? 16 : 8);              /* its vertices: the square's four, a lane mark's and the roof's */
    p += 5 * 4;
    static const int CORNER[4][2] = { { -100, -100 }, { -100, 100 }, { 100, 100 }, { 100, -100 } };
    for (int k = 0; k < 4; ++k) p = next_float(p, 100 + (float)CORNER[k][0]), p = next_float(p, 25), p = next_float(p, 300 + (float)CORNER[k][1]);
    /* the mark: on the road, 40 m along it and 0.6 m wide, its middle at the first point */
    static const float MARK[4][2] = { { -0.3f, -20 }, { 0.3f, -20 }, { 0.3f, 20 }, { -0.3f, 20 } };
    for (int k = 0; k < 4; ++k) p = next_float(p, 100 + MARK[k][0]), p = next_float(p, 20), p = next_float(p, 300 + MARK[k][1]);
    for (int k = 0; roof && k < 8; ++k)         /* 8 m wide, from 30 to 38 m past the first point */
        p = next_float(p, k % 4 < 2 ? 96 : 104), p = next_float(p, 26), p = next_float(p, 330 + (float)(4 * (k / 4) + (k % 4 == 1 || k % 4 == 2 ? 4 : 0)));
    for (int k = 0; k < (roof ? 16 : 8); ++k) memset(p, 128, 3), p[3] = 255, p += 4;   /* each vertex's baked light: half */
    p += 0x12C * 4;
    static const uint32_t COUNTS[8] = { 0, 0, 1, 1, 1, 1, 1, 1 };   /* start, positions, polygons, road, xobj, polyobj, sound, light */
    for (int i = 0; i < 8; ++i) p = next_u32(p, i == 2 && roof ? 3 : COUNTS[i]);
    p[1] = 1;                                    /* the polygon is road */
    p += (roof ? 3 : 1) * 8 + 12 + 20 + 20 + 16 + 16;
    for (int c = 0; c < 7; ++c) {
        if (c != 4 && c != 6) { p = next_u32(p, 0); continue; }
        const uint32_t count = c == 4 && roof ? 3 : 1;
        p = next_u32(next_u32(p, count), count);
        for (uint32_t q = 0; q < count; ++q) {
            for (int k = 0; k < 4; ++k) p[2 * k] = (uint8_t)(c == 6 ? 4 + k : q == 0 ? k : 4 * (q + 1) + k);
            if (c == 6) p[8] = 1;                /* the mark's texture is 1, the ground's 0 */
            p += 14;
        }
    }
    for (int list = 0; list < 4 + 4; ++list) p = next_u32(p, 0);
    p = next_u32(p, (uint32_t)(3 + 2 * shapes));   /* what stands beside the road: a flat picture right of it, a corner of walls left of it, a tree */
    static const float FLAT[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 1, 2, 0 }, { -1, 2, 0 } };
    static const float SIDE_ON[4][3] = { { 1, 0, -1 }, { 1, 0, 1 }, { 1, 2, 1 }, { 1, 2, -1 } };
    for (int walls = 1; walls <= 2; ++walls) {
        p = next_u32(p, 4) + 8;                  /* placed */
        p = next_float(next_float(next_float(p, walls == 1 ? 115 : 85), 20), 300) + 4;
        p = next_u32(p, (uint32_t)(4 * walls));
        for (int w = 0; w < walls; ++w)
            for (int k = 0; k < 4; ++k)
                for (int axis = 0; axis < 3; ++axis) p = next_float(p, w == 0 ? FLAT[k][axis] : SIDE_ON[k][axis]);
        p += 4 * 4 * walls;                      /* their colours */
        p = next_u32(p, (uint32_t)walls);
        for (int w = 0; w < walls; ++w) {
            for (int k = 0; k < 4; ++k) p[2 * k] = (uint8_t)(4 * w + k);
            p += 14;                             /* texture 0 */
        }
    }
    /* the tree as the discs make one: three planes of half a tree standing out from the trunk, 2 m each and 6 m high, 12 m right of the road */
    static const float TREE[8][3] = { { 0, 0, 0 }, { 0, 6, 0 }, { 2, 6, 0 }, { 2, 0, 0 }, { -1, 6, 1.7f }, { -1, 0, 1.7f }, { -1, 6, -1.7f }, { -1, 0, -1.7f } };
    static const uint8_t HALVES[3][4] = { { 2, 1, 0, 3 }, { 1, 4, 5, 0 }, { 6, 1, 0, 7 } };
    p = next_u32(p, 4) + 8;
    p = next_float(next_float(next_float(p, 112), 20), 300) + 4;
    p = next_u32(p, 8);
    for (int k = 0; k < 8; ++k)
        for (int axis = 0; axis < 3; ++axis) p = next_float(p, TREE[k][axis]);
    p += 4 * 8;
    p = next_u32(p, 3);
    for (int w = 0; w < 3; ++w) {
        for (int k = 0; k < 4; ++k) p[2 * k] = HALVES[w][k];
        p += 14;
    }
    for (int i = 0; i < 2 * shapes; ++i) {
        const int kind = i / 2;
        /* each a metre or more wider or taller than the others, or they are one kind */
        const float wide = 1 + 1.2f * (float)(kind % 9), high = 1 + 0.65f * (float)(kind / 9);
        p = next_u32(p, 4) + 8;
        const float ahead = 130 + (float)(i / 4), bend = (float)(RADIUS - sqrt((double)RADIUS * RADIUS - (double)ahead * ahead));
        p = next_float(next_float(next_float(p, 100 + bend + (i % 2 == 0 ? 28 : -28)), 20), 300 + ahead) + 4;   /* past the grid's place, beside the road */
        p = next_u32(p, 8);
        for (int w = 0; w < 2; ++w)
            for (int k = 0; k < 4; ++k)
                for (int axis = 0; axis < 3; ++axis) p = next_float(p, (w == 0 ? FLAT[k][axis] : SIDE_ON[k][axis]) * (axis == 1 ? high : wide));
        p += 4 * 8;
        p = next_u32(p, 2);
        for (int w = 0; w < 2; ++w) {
            for (int k = 0; k < 4; ++k) p[2 * k] = (uint8_t)(4 * w + k);
            p += 14;
        }
    }
    p = next_u32(p, 2);                          /* the textures: 64 x 64, the four corners; the ground's picture 0 and a lane mark's "lin0" */
    for (int t = 0; t < 2; ++t) {
        p[0] = 64, p[2] = 64;
        p[45] = t == 0 ? 8 : 0;                  /* the ground's picture stands after the sky's eight */
        static const float CORNERS[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
        memcpy(p + 8, CORNERS, sizeof CORNERS);  /* the whole picture */
        p[8 + 32 + 4] = (uint8_t)t;              /* a lane mark */
        p += 8 + 32 + 4 + 1 + 2;
    }
    return write_file(dir, "TR02.FRD", d, (size_t)(p - d));
}

/* its pictures, 16 bits: the eight of far land the sky starts with (black above, of one colour below), then the ground's, all of GROUND_RGB */
static int write_pictures(const char *dir, int sky_side)
{
    enum { PICTURES = 9, SIDE = 64, MOST = 128, HEAD = 16 + 8 * PICTURES, SIZE = HEAD + PICTURES * (16 + 2 * MOST * MOST) };
    static uint8_t d[SIZE] = { 'S', 'H', 'P', 'I' };
    put_u32(d + 4, SIZE), put_u32(d + 8, PICTURES);
    for (int k = 0, at = HEAD; k < PICTURES; ++k) {
        const int side = k < PICTURES - 1 ? sky_side : SIDE;
        memcpy(d + 16 + 8 * k, "GRND", 4), put_u32(d + 20 + 8 * k, (uint32_t)at);
        d[at] = 0x7e, d[at + 4] = (uint8_t)side, d[at + 6] = (uint8_t)side;
        for (int i = 0; i < side * side; ++i) {
            const int stripe = i % side >= STRIPE_FROM && i % side < STRIPE_TO, land = i / side >= side / 2;
            const unsigned pixel = k == PICTURES - 1 ? (stripe ? 0xfc00u : 0xfc1fu) : (land ? 0x8300u : 0);
            d[at + 16 + 2 * i] = (uint8_t)pixel, d[at + 17 + 2 * i] = (uint8_t)(pixel >> 8);
        }
        at += 16 + 2 * side * side;
    }
    static const char HRZ[] = "/* r,g,b value at top of Gourad shaded SKY area */\n120,182,239,\n"
                              "/* r,g,b values for base of Gourad shaded SKY area */\n223,210,151,\n120,171,204,\n";
    return write_file(dir, "TR020.QFS", d, SIZE) && write_file(dir, "3TR02.HRZ", (const uint8_t *)HRZ, sizeof HRZ - 1);
}

/* its cloud noise, "CLDD" of SKY.FSH: 64 x 64 of 32 bits, the upper half white and the lower black */
static int write_clouds(const char *dir)
{
    enum { AT = 16 + 8, SIDE = 64, SIZE = AT + 16 + 4 * SIDE * SIDE };
    static uint8_t d[SIZE] = { 'S', 'H', 'P', 'I' };
    put_u32(d + 4, SIZE), put_u32(d + 8, 1), memcpy(d + 16, "CLDD", 4), put_u32(d + 20, AT);
    d[AT] = 0x7d, d[AT + 4] = SIDE, d[AT + 6] = SIDE;
    for (int i = 0; i < SIDE * SIDE; ++i) memset(d + AT + 16 + 4 * i, i < SIDE * SIDE / 2 ? 255 : 0, 3), d[AT + 16 + 4 * i + 3] = 255;
    return write_file(dir, "SKY.FSH", d, SIZE);
}

/* whether the FAM's horizon is the disc's sky: its colour at the top, its far land under the eye */
static int check_sky(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    static uint8_t file[1 << 22];
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    Chunk root, child;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t n;
    uint8_t rgb[768];
    if (chunk_open(&root, file, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_HORIZON, &child) != CHUNK_OK || chunk_bitmaps(&child, &fsh) != FSH_OK
        || fsh_find(&fsh, "!pal", &n) != FSH_OK || fsh_entry(&fsh, n, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK
        || fsh_find(&fsh, "horz", &n) != FSH_OK || fsh_entry(&fsh, n, &pic) != FSH_OK || pic.width != 1024 || pic.height != 256)
        return 0;
    const uint8_t *const land = rgb + 3 * pic.payload[(size_t)157 * pic.width + 64];
    int clear = 0, cloud = 0;   /* along a row high in the sky: the colour of its top, and white clouds */
    for (int x = 0; x < 1024; ++x) {
        const uint8_t *const c = rgb + 3 * pic.payload[(size_t)40 * pic.width + x];
        clear += c[0] <= 160;
        cloud += c[0] >= 200;
    }
    return clear > 0 && cloud > 0 && land[0] <= 16 && abs(land[1] - 192) <= 16 && land[2] <= 16;
}

static const uint8_t LINE_RGB[3] = { 0, 255, 0 };   /* a lane mark's */

/* the lane marks' pictures, as SFX.FSH has them: "lin0", 16 x 16 of 32-bit blue-green-red-alpha, columns 5 to 10 of LINE_RGB and the rest see-through */
static int write_lines(const char *dir)
{
    enum { AT = 16 + 8, SIDE = 16, SIZE = AT + 16 + 4 * SIDE * SIDE };
    static uint8_t d[SIZE] = { 'S', 'H', 'P', 'I' };
    put_u32(d + 4, SIZE), put_u32(d + 8, 1), memcpy(d + 16, "lin0", 4), put_u32(d + 20, AT);
    d[AT] = 0x7d, d[AT + 4] = SIDE, d[AT + 6] = SIDE;
    for (int y = 0; y < SIDE; ++y)
        for (int x = 5; x <= 10; ++x) {
            uint8_t *px = d + AT + 16 + 4 * (y * SIDE + x);
            px[0] = LINE_RGB[2], px[1] = LINE_RGB[1], px[2] = LINE_RGB[0], px[3] = 255;
        }
    return write_file(dir, "SFX.FSH", d, SIZE);
}

/* whether the road file places the flat picture and the corner of walls (not the one on the road) and the art has them */
static int check_placed(const char *tri_path, const char *fam_path)
{
    static uint8_t road[1 << 22], art[1 << 22];
    FILE *f = fopen(tri_path, "rb");
    if (f == NULL) return 0;
    const size_t road_size = fread(road, 1, sizeof road, f);
    fclose(f);
    if ((f = fopen(fam_path, "rb")) == NULL) return 0;
    const size_t art_size = fread(art, 1, sizeof art, f);
    fclose(f);
    Tri tri;
    Chunk root, scenery, objects;
    if (tri_open(&tri, road, road_size) != TRI_OK || chunk_open(&root, art, art_size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_SCENERY, &scenery) != CHUNK_OK
        || chunk_child(&root, FAM_CHILD_OBJECTS, &objects) != CHUNK_OK || scenery.count != 2 || objects.count != 1 || tri.scenery_count != 3)
        return fprintf(stderr, "%u placements\n", (unsigned)tri.scenery_count), 0;
    int flat = 0, model = 0, tree = 0;
    for (uint32_t i = 0; i < 3; ++i) {
        TriScenery s;
        TriDescriptor d;
        if (tri_scenery(&tri, i, &s) != TRI_OK || tri_descriptor(&tri, s.descriptor, &d) != TRI_OK) return 0;
        /* 15 m to the right or the left of the road, on it */
        if (d.type == 4) flat += s.x > 14 * 256 && s.x < 16 * 256 && abs(s.y) < 256;
        if (d.type == 1) model += s.x < -13 * 256 && s.x > -17 * 256 && d.resource_id == 0;
        /* the tree, 12 m to the right: a flat picture of both halves, 4 x 6 m (a descriptor's size is in metres) */
        if (d.type == 4) tree += s.x > 11 * 256 && s.x < 13 * 256 && d.width == 4 && d.height == 6;
    }
    return flat == 1 && model == 1 && tree == 1;
}

/* whether the road file places a model high over the road: the roof */
static int check_roofed(const char *tri_path)
{
    static uint8_t road[1 << 22];
    FILE *f = fopen(tri_path, "rb");
    if (f == NULL) return 0;
    const size_t size = fread(road, 1, sizeof road, f);
    fclose(f);
    Tri tri;
    if (tri_open(&tri, road, size) != TRI_OK) return 0;
    for (uint32_t i = 0; i < tri.scenery_count; ++i) {
        TriScenery s;
        TriDescriptor d;
        if (tri_scenery(&tri, i, &s) != TRI_OK || tri_descriptor(&tri, s.descriptor, &d) != TRI_OK) return 0;
        if (d.type == 1 && s.y > 3 * 256) return 1;
    }
    return fprintf(stderr, "nothing over the road in %u placements\n", (unsigned)tri.scenery_count), 0;
}

/* whether a terrain picture of the FAM's first bank has a lane mark of LINE_RGB along it, and its largest is the CD's size */
static int check_marked(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    static uint8_t file[1 << 22];
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    Chunk root, terrain, bank;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t n;
    uint8_t rgb[768];
    if (chunk_open(&root, file, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_TERRAIN, &terrain) != CHUNK_OK || chunk_child(&terrain, 0, &bank) != CHUNK_OK
        || chunk_bitmaps(&bank, &fsh) != FSH_OK || fsh_find(&fsh, "!pal", &n) != FSH_OK || fsh_entry(&fsh, n, &pal) != FSH_OK
        || fsh_palette_rgb(&pal, rgb) != FSH_OK)
        return 0;
    int biggest = 0;
    for (uint32_t i = 0; i < fsh.count; ++i) {
        if (fsh_entry(&fsh, i, &pic) != FSH_OK || pic.type != FSH_TYPE_BITMAP) continue;
        if (biggest == 0) biggest = pic.width == 128 && pic.height == 256 ? 1 : -1;
        if (biggest < 0) return fprintf(stderr, "the ground's picture is %u x %u, not the CD's 128 x 256\n", (unsigned)pic.width, (unsigned)pic.height), 0;
        /* the line runs along the road: the picture's width, so a whole row of it; on the road's middle, the picture's lower half (its inner edge) */
        for (uint32_t y = pic.height / 2; y < pic.height; ++y) {
            uint32_t of_line = 0;
            for (uint32_t x = 0; x < pic.width; ++x) {
                const uint8_t *c = rgb + 3 * pic.payload[(size_t)y * pic.width + x];
                of_line += abs(c[0] - LINE_RGB[0]) <= 24 && abs(c[1] - LINE_RGB[1]) <= 24 && abs(c[2] - LINE_RGB[2]) <= 24;
            }
            if (of_line == pic.width) return 1;
        }
    }
    return 0;
}

/* whether the ground's picture, worn by the two sides of the road, is laid both ways: its red stripe (off the middle) on the inner half in one and the outer
 * half in another, so that neither side is mirrored */
static int check_mirrored(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    static uint8_t file[1 << 22];
    const size_t size = fread(file, 1, sizeof file, f);
    fclose(f);
    Chunk root, terrain, bank;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t n;
    uint8_t rgb[768];
    int inner = 0, outer = 0;
    if (chunk_open(&root, file, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_TERRAIN, &terrain) != CHUNK_OK) return 0;
    for (uint32_t b = 0; b < terrain.count; ++b) {
        if (chunk_child(&terrain, b, &bank) != CHUNK_OK || chunk_bitmaps(&bank, &fsh) != FSH_OK || fsh_find(&fsh, "!pal", &n) != FSH_OK
            || fsh_entry(&fsh, n, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK)
            continue;
        for (uint32_t i = 0; i < fsh.count; ++i) {
            if (fsh_entry(&fsh, i, &pic) != FSH_OK || pic.type != FSH_TYPE_BITMAP) continue;
            for (uint32_t y = 0; y < pic.height; ++y) {
                uint32_t red = 0;
                for (uint32_t x = 0; x < pic.width; ++x) {
                    const uint8_t *c = rgb + 3 * pic.payload[(size_t)y * pic.width + x];
                    red += c[0] >= 228 && c[1] <= 24 && c[2] <= 24;
                }
                if (red == pic.width) *(y >= pic.height / 2 ? &inner : &outer) = 1;
            }
        }
    }
    if (!inner || !outer) fprintf(stderr, "the stripe is on the %s half only\n", inner ? "inner" : outer ? "outer" : "neither");
    return inner && outer;
}

/* whether the road file shows every one of the town's shapes: more than the 64 descriptors of a track of the CD, each with its model in the art */
static int check_many(const char *tri_path, const char *fam_path)
{
    static uint8_t road[1 << 22], art[1 << 22];
    FILE *f = fopen(tri_path, "rb");
    if (f == NULL) return 0;
    const size_t road_size = fread(road, 1, sizeof road, f);
    fclose(f);
    if ((f = fopen(fam_path, "rb")) == NULL) return 0;
    const size_t art_size = fread(art, 1, sizeof art, f);
    fclose(f);
    Tri tri;
    Chunk root, objects;
    if (tri_open(&tri, road, road_size) != TRI_OK || chunk_open(&root, art, art_size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_OBJECTS, &objects) != CHUNK_OK)
        return 0;
    static uint8_t shown[256];
    uint32_t kinds = 0;
    for (uint32_t i = 0; i < tri.scenery_count; ++i) {
        TriScenery s;
        TriDescriptor d;
        if (tri_scenery(&tri, i, &s) != TRI_OK || tri_descriptor(&tri, s.descriptor, &d) != TRI_OK) return 0;
        if (d.type == 1 && d.resource_id < objects.count && !shown[d.resource_id]) shown[d.resource_id] = 1, ++kinds;
    }
    if (tri.descriptor_count <= 64 || kinds < TOWN_SHAPES)
        return fprintf(stderr, "%u descriptors, %u models shown\n", (unsigned)tri.descriptor_count, (unsigned)kinds), 0;
    return 1;
}

/* the road file's models from the 65th on shown as one the art does not hold, so none of them is drawn: a picture that changes shows they were */
static int hide_high_models(const char *tri_path)
{
    static uint8_t road[1 << 22];
    FILE *f = fopen(tri_path, "rb");
    if (f == NULL) return 0;
    const size_t size = fread(road, 1, sizeof road, f);
    fclose(f);
    Tri tri;
    if (tri_open(&tri, road, size) != TRI_OK) return 0;
    int hidden = 0;
    for (uint32_t d = 0; d < tri.descriptor_count; ++d) {
        uint8_t *const r = road + tri.descriptors_offset + (size_t)d * TRI_DESCRIPTOR_SIZE;
        if (r[1] == 1 && r[2] >= 64 && r[2] != 255) r[2] = r[3] = 255, ++hidden;
    }
    if (hidden == 0 || (f = fopen(tri_path, "wb")) == NULL) return 0;
    const int ok = fwrite(road, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/* a made-up disc: the folder DIR with one track, a level circle, for tests/studio_nfs3_track.sh */
static int write_disc(const char *dir, int shapes, int roof)
{
    size_t size = 0;
    uint8_t *d = circle(0, &size);
    const int ok = write_file(dir, "TR02.COL", d, size) && write_ground(dir, shapes, roof) && write_pictures(dir, 64) && write_clouds(dir) && write_lines(dir);
    free(d);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--disc") == 0) return write_disc(argv[2], 0, 0);
    if (argc == 3 && strcmp(argv[1], "--roof-disc") == 0) return write_disc(argv[2], 0, 1);
    if (argc == 3 && strcmp(argv[1], "--roofed") == 0) return check_roofed(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--town") == 0) return write_disc(argv[2], TOWN_SHAPES, 0);
    if (argc == 3 && strcmp(argv[1], "--hide-high") == 0) return hide_high_models(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--big-sky") == 0) return write_pictures(argv[2], 128) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--sky") == 0) return check_sky(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--many") == 0) return check_many(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--raised") == 0) return check_raised(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--dressed") == 0) return check_dressed(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--marked") == 0) return check_marked(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--mirrored") == 0) return check_mirrored(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--placed") == 0) return check_placed(argv[2], argv[3]) ? 0 : 1;
    check_segments();
    check_speeds();
    check_read_and_nodes(sin(BANK_DEGREES * M_PI / 180));
    check_read_and_nodes(-sin(BANK_DEGREES * M_PI / 180));
    check_far_walls();
    check_refusals();
    check_nodes_pinned();
    check_walls_brought_in();
    check_hairpins_eased();
    return TEST_REPORT();
}
