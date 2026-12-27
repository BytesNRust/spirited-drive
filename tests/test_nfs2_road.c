/* The road of an NFS II track (core/formats/nfs2_road.c): a .COL made here (a level circle with lanes) is read; the road is centred on its lanes, its walls
 * move with it, a change of lanes is eased, and a file that is not one is refused. No NFS II data. */
#include "formats/chunk.h"
#include "formats/fam_spec.h"
#include "formats/fsh.h"
#include "formats/nfs2_road.h"
#include "formats/tri.h"
#include "test.h"
#include "disc_track_checks.h"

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
    circle(data, opens);
    for (int i = 0; i < POINTS; ++i) put_wall(data + TABLE + 8 + 36 * i + 28, 30);   /* room for the lanes that open */
    Nfs3RoadPoint *p = NULL;
    int count = 0;
    ExchangeError read_err = {0};
    CHECK(nfs2_road_read(data, SIZE, &p, &count, &read_err));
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

/* a wall nearer than the lanes reach: the road is as wide as to the wall, and no narrower than a lane */
static void check_inside_walls(void)
{
    static const double AT[2][2] = { { 4, 4 }, { 0.5, 3 } };   /* the left wall, the half road made of it */
    for (int k = 0; k < 2; ++k) {
        circle(data, both_two);
        for (int i = 0; i < POINTS; ++i) put_wall(data + TABLE + 8 + 36 * i + 26, AT[k][0]);
        Nfs3RoadPoint *p = NULL;
        int count = 0;
        ExchangeError err = {0};
        CHECK(nfs2_road_read(data, SIZE, &p, &count, &err));
        if (p == NULL) return;
        CHECK(fabs(p[0].half - AT[k][1]) < 0.01);
        free(p);
    }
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

/* a ramp of 90 % over sixteen records: its height is spread to the neighbours until no step is steeper than asked; the ring stays closed, the plan and the
 * mean height do not move, and a road that was within the limit is left as it was */
static void check_grades(void)
{
    Nfs3RoadPoint *p = read_circle(both_two);
    if (p == NULL) return;
    CHECK_EQ_INT(nfs2_road_tame_grades(p, POINTS, 62), 0);
    const double step = 2 * M_PI * RADIUS / POINTS;
    for (int i = 100; i < POINTS; ++i) {
        double up = i < 116 ? (i - 99) * step * 0.9 : 16 * step * 0.9 - (i - 115) * step * 0.9 * 16 / (POINTS - 115);
        p[i].position[1] += up;
    }
    double before = 0, after = 0, x = p[108].position[0];
    for (int i = 0; i < POINTS; ++i) before += p[i].position[1];
    CHECK(nfs2_road_tame_grades(p, POINTS, 62) > 0);
    for (int i = 0; i < POINTS; ++i) {
        const double *a = p[i].position, *b = p[(i + 1) % POINTS].position;
        CHECK(fabs(b[1] - a[1]) <= 0.6201 * hypot(b[0] - a[0], b[2] - a[2]));
        after += a[1];
    }
    CHECK(fabs(before - after) < 1e-3 && p[108].position[0] == x);
    free(p);
}

/* two parts of the road nearer than 30 m in plan and far apart along it: the two names of the nodes; a round track has none */
static void check_crossing(void)
{
    enum { N = 401 };
    static TrackGenNode nodes[N];
    int a = -1, b = -1;
    for (int eight = 0; eight < 2; ++eight) {
        for (int i = 0; i < N; ++i) {
            const double t = 2 * M_PI * (i % (N - 1)) / (N - 1);
            const double x = 300 * sin(t), z = eight ? 200 * sin(2 * t) : 300 * (1 - cos(t));
            nodes[i].position[0] = (int32_t)lround(x * 65536), nodes[i].position[2] = (int32_t)lround(z * 65536);
            nodes[i].position[1] = i < (N - 1) / 2 ? 0 : 20 * 65536;   /* a bridge is a crossing too */
        }
        const int found = nfs2_road_crossing(nodes, N, &a, &b);
        CHECK_EQ_INT(found, eight);
    }
    CHECK(a >= 0 && b > a && b - a > 40 && N - 1 - (b - a) > 40);
}

/* the made-up disc of studio_nfs2_track.sh: TR02 a level circle, TR04 the circle with a ramp steeper than the game takes, TR03 a figure of eight that goes
 * over itself */
static void shape(uint8_t d[SIZE], int which)
{
    circle(d, both_two);
    for (int i = 0; i < POINTS; ++i) {
        uint8_t *r = d + TABLE + 8 + 36 * i;
        const double t = 2 * M_PI * i / POINTS;
        if (which == 4) {
            const double step = 2 * M_PI * RADIUS / POINTS, up = i < 100 || i >= 116 ? 0 : (i - 99) * step * 0.9;
            put_fixed(r + 4, 20 + (i >= 116 ? 16 * step * 0.9 * (POINTS - i) / (POINTS - 115.0) : up));
        } else if (which == 3) {
            const double dx = 300 * cos(t), dz = 400 * cos(2 * t), length = hypot(dx, dz);
            put_fixed(r, 100 + 300 * sin(t)), put_fixed(r + 4, 20 + 10 * (1 - cos(t))), put_fixed(r + 8, 300 + 200 * sin(2 * t));
            put_unit(r + 15, dx / length, 0, dz / length);
            put_unit(r + 18, dz / length, 0, -dx / length);
        }
    }
}

/* a signed distance in 1/256 m */
static void put_metres(uint8_t *p, int metres) { const uint16_t v = (uint16_t)(int16_t)(metres * 256); p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* TR02's objects, in the extra blocks of its one block: a flat upright picture 4 x 6 m and a corner of two walls, placed 15 m either side of the first point, and
 * one more of the corner in the middle of the road */
enum { SHAPE_ONE = 8 + 4 * 6 + 8, SHAPE_TWO = 8 + 6 * 6 + 2 * 8, SHAPES = 8 + SHAPE_ONE + SHAPE_TWO, PLACED_HEAD = 8, TABLE_SIZE = 2 * 4, MANY = 1200 };

/* TR02's placements: 3, or MANY for a track of more objects than a road's file of the CD holds */
static int placed = 3;
static size_t objects_size(void) { return TABLE_SIZE + SHAPES + PLACED_HEAD + 16 * (size_t)placed; }

static void put_shape(uint8_t *r, int size, const int (*v)[3], int vertices, const uint8_t (*quads)[4], int polygons)
{
    put_u32(r, (uint32_t)size);
    r[4] = (uint8_t)vertices, r[6] = (uint8_t)polygons;
    for (int i = 0; i < vertices; ++i)
        for (int k = 0; k < 3; ++k) put_metres(r + 8 + 6 * i + 2 * k, v[i][k]);
    for (int p = 0; p < polygons; ++p) {
        uint8_t *q = r + 8 + 6 * vertices + 8 * p;
        q[2] = q[3] = 0xff;   /* texture 0, no back */
        memcpy(q + 4, quads[p], 4);
    }
}

static void put_objects(uint8_t *block, size_t table_at)
{
    static const int BOARD[4][3] = { { -2, 6, 0 }, { 2, 6, 0 }, { 2, 0, 0 }, { -2, 0, 0 } };
    static const int WALLS[6][3] = { { -2, 3, 0 }, { 2, 3, 0 }, { 2, 0, 0 }, { -2, 0, 0 }, { 2, 3, 4 }, { 2, 0, 4 } };
    static const uint8_t BOARD_QUADS[1][4] = { { 0, 1, 2, 3 } }, WALL_QUADS[2][4] = { { 0, 1, 2, 3 }, { 1, 4, 5, 2 } };
    static const int AT[3][3] = { { 115, 20, 300 }, { 85, 20, 330 }, { 101, 20, 340 } }, SHAPE[3] = { 0, 1, 1 };
    block[8] = 2;
    put_u32(block + 64, (uint32_t)(table_at - 64));
    put_u32(block + table_at, (uint32_t)(table_at + TABLE_SIZE)), put_u32(block + table_at + 4, (uint32_t)(table_at + TABLE_SIZE + SHAPES));
    uint8_t *e = block + table_at + TABLE_SIZE;
    put_u32(e, SHAPES), e[4] = 8, e[6] = 2;
    put_shape(e + 8, SHAPE_ONE, BOARD, 4, BOARD_QUADS, 1);
    put_shape(e + 8 + SHAPE_ONE, SHAPE_TWO, WALLS, 6, WALL_QUADS, 2);
    e += SHAPES;
    put_u32(e, (uint32_t)(PLACED_HEAD + 16 * placed)), e[4] = 7, e[6] = (uint8_t)placed, e[7] = (uint8_t)(placed >> 8);
    for (int i = 0; i < placed; ++i) {
        /* past the third: the two beside the road again, a little further along */
        const int at = i < 3 ? i : i % 2, on = i < 3 ? 0 : i % 40;
        uint8_t *r = e + 8 + 16 * i;
        r[0] = 16, r[2] = 1, r[3] = (uint8_t)SHAPE[at];
        for (int k = 0; k < 3; ++k) put_fixed(r + 4 + 4 * k, AT[at][k] + (k == 2 ? on : 0));
    }
}

/* TR02's ground: one flat square 5 m above the road, 200 m wide, round the first point (100, 20, 300) */
static int write_ground(const char *dir)
{
    enum { REF_AT = 0x20 + 4, SUPER_AT = REF_AT + 12, BLOCK_AT = 16, BLOCK = 88 + 4 * 6 + 8, GROUND_MOST = SUPER_AT + BLOCK_AT + BLOCK + TABLE_SIZE + SHAPES + PLACED_HEAD + 16 * MANY };
    static uint8_t d[GROUND_MOST] = { 'T', 'R', 'A', 'C' };
    const size_t ground = SUPER_AT + BLOCK_AT + BLOCK + objects_size();
    put_u32(d + 0x18, 1), put_u32(d + 0x1c, 1), put_u32(d + 0x20, SUPER_AT);
    put_fixed(d + REF_AT, 100), put_fixed(d + REF_AT + 4, 25), put_fixed(d + REF_AT + 8, 300);
    put_u32(d + SUPER_AT, (uint32_t)(BLOCK_AT + BLOCK + objects_size())), put_u32(d + SUPER_AT + 4, 1), put_u32(d + SUPER_AT + 12, BLOCK_AT);
    uint8_t *block = d + SUPER_AT + BLOCK_AT;
    block[74] = 4, block[84] = 1;   /* four vertices of its own, one high polygon */
    static const int CORNER[4][2] = { { -100, -100 }, { -100, 100 }, { 100, 100 }, { 100, -100 } };
    for (int i = 0; i < 4; ++i) {
        put_metres(block + 88 + 6 * i, CORNER[i][0]), put_metres(block + 88 + 6 * i + 4, CORNER[i][1]);
        block[88 + 4 * 6 + 4 + i] = (uint8_t)i;
    }
    put_objects(block, BLOCK);
    char path[1024];
    snprintf(path, sizeof path, "%s/GAMEDATA/TRACKS/SE/TR02.TRK", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(d, 1, ground, f) == ground;
    return fclose(f) == 0 && ok;
}

/* a colour each for the horizon's pieces */
static const uint8_t HORIZON_RGB[8][3] = { { 252, 0, 0 }, { 0, 252, 0 }, { 0, 0, 252 }, { 252, 252, 0 }, { 0, 252, 252 }, { 252, 252, 252 }, { 128, 128, 128 }, { 128, 64, 0 } };

/* TR02's pictures: the eight 128 x 256 pieces of its horizon, one colour each (HORIZON_RGB), then the ground's 64 x 64 of GROUND_RGB; the ground's polygon
 * wears it through the .COL's texture table (record 0, number GROUND_PLACE) */
enum { PIECES = 8, GROUND_PLACE = PIECES, ENTRIES = PIECES + 2, PIECE = 16 + 128 * 256, PIXELS = 64 * 64, PAL_AT = 16 + ENTRIES * 8,
       PIC_AT = PAL_AT + 16 + 3 * (PIECES + 1), GROUND_AT = PIC_AT + PIECES * PIECE, PICTURES = GROUND_AT + 16 + PIXELS };

static void put_picture(uint8_t *d, int place, const char *name, uint32_t at, unsigned width, unsigned height, int colour)
{
    memcpy(d + 16 + 8 * place, name, 4), put_u32(d + 20 + 8 * place, at);
    d[at] = FSH_TYPE_BITMAP, d[at + 4] = (uint8_t)width, d[at + 5] = (uint8_t)(width >> 8), d[at + 6] = (uint8_t)height, d[at + 7] = (uint8_t)(height >> 8);
    memset(d + at + 16, colour, (size_t)width * height);
}

/* the track's .HRZ: the panorama stands from 73 to 164 of the sky's rows, over flat colours */
static int write_horizon(const char *dir)
{
    static const char HRZ[] = "/* The radius of the horizon */\n1500,\n/* How high in the air the base of the flat shaded area is (world offset). */\n-700,\n"
                              "/* Height of the horizon (offset from base) */\n1043,\n/* Location of pixmap base in horizon (percentage) */\n60,\n"
                              "/* r,g,b value for flat shaded sky area */\n0,0,0,\n/* r,g,b value for flat shaded horizon base area */\n0,248,0,\n";
    char path[1024];
    snprintf(path, sizeof path, "%s/GAMEDATA/TRACKS/PC/TR02.HRZ", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(HRZ, 1, sizeof HRZ - 1, f) == sizeof HRZ - 1;
    return fclose(f) == 0 && ok;
}

/* `wide` x `high`: the size of the panorama's eight pictures, which differs from track to track */
static int write_pictures(const char *dir, unsigned wide, unsigned high)
{
    static uint8_t d[PICTURES] = { 'S', 'H', 'P', 'I' };
    put_u32(d + 4, PICTURES), put_u32(d + 8, ENTRIES);
    for (int k = 0; k < PIECES; ++k) {
        char name[8];
        snprintf(name, sizeof name, "%04d", k);
        put_picture(d, k, name, (uint32_t)(PIC_AT + k * PIECE), wide, high, k);
        memcpy(d + PAL_AT + 16 + 3 * k, HORIZON_RGB[k], 3);
    }
    put_picture(d, GROUND_PLACE, "0007", GROUND_AT, 64, 64, PIECES);   /* the table names it by its place, not its name */
    /* drawn across the picture: the texture table's record says it lies turned a quarter (write_col) */
    memset(d + GROUND_AT + 16 + 64 * STRIPE_FROM, 0, 64 * (STRIPE_TO - STRIPE_FROM));   /* the palette's red */
    memcpy(d + 16 + 8 * (PIECES + 1), "!pal", 4), put_u32(d + 20 + 8 * (PIECES + 1), PAL_AT);
    d[PAL_AT] = FSH_TYPE_PALETTE_8BIT, d[PAL_AT + 4] = PIECES + 1, d[PAL_AT + 6] = 1;
    memcpy(d + PAL_AT + 16 + 3 * PIECES, GROUND_RGB, 3);
    char path[1024];
    snprintf(path, sizeof path, "%s/GAMEDATA/TRACKS/PC/TR020.QFS", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(d, 1, PICTURES, f) == PICTURES;
    return fclose(f) == 0 && ok;
}

/* a .COL of `road` (one block) with a texture table of one record added */
static int write_col(const char *path, const uint8_t road[SIZE])
{
    enum { BOTH = 16 + 8 + VROAD + 8 + 10 };
    static uint8_t d[BOTH];
    memcpy(d, road, 16);
    put_u32(d + 8, BOTH), put_u32(d + 12, 2);
    put_u32(d + 16, 8), put_u32(d + 20, 8 + VROAD);
    memcpy(d + 24, road + TABLE, VROAD);
    put_u32(d + 24 + VROAD, 8 + 10);
    d[24 + VROAD + 4] = 2, d[24 + VROAD + 6] = 1;
    d[24 + VROAD + 8] = 8;   /* the ground's place in the .QFS */
    d[24 + VROAD + 11] = 3;  /* laid with its rows along the polygon's first side */
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(d, 1, BOTH, f) == BOTH;
    return fclose(f) == 0 && ok;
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
        || chunk_child(&root, FAM_CHILD_OBJECTS, &objects) != CHUNK_OK || scenery.count != 1 || objects.count != 1 || tri.scenery_count != 2)
        return fprintf(stderr, "%u placements\n", (unsigned)tri.scenery_count), 0;
    int flat = 0, model = 0;
    for (uint32_t i = 0; i < 2; ++i) {
        TriScenery s;
        TriDescriptor d;
        if (tri_scenery(&tri, i, &s) != TRI_OK || tri_descriptor(&tri, s.descriptor, &d) != TRI_OK) return 0;
        /* 15 m to the right or the left of the road, on it */
        if (d.type == 4) flat += s.x > 14 * 256 && s.x < 16 * 256 && d.resource_id == 0 && abs(s.y) < 256;
        if (d.type == 1) model += s.x < -13 * 256 && s.x > -17 * 256 && d.resource_id == 0;
    }
    return flat == 1 && model == 1;
}

/* whether the road holds all of a crowded track's objects (but the one in the middle of the road) */
static int check_crowd(const char *road_path)
{
    static uint8_t road[1 << 23];
    FILE *f = fopen(road_path, "rb");
    if (f == NULL) return 0;
    const size_t road_size = fread(road, 1, sizeof road, f);
    fclose(f);
    Tri tri;
    if (tri_open(&tri, road, road_size) != TRI_OK) return 0;
    if (tri.scenery_count != MANY - 1) return fprintf(stderr, "%u placements\n", (unsigned)tri.scenery_count), 0;
    return 1;
}

/* whether the FAM's horizon is the disc's eight pieces side by side */
static int check_sky(const char *path)
{
    static uint8_t art[1 << 22];
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t size = fread(art, 1, sizeof art, f);
    fclose(f);
    Chunk root, horizon;
    Fsh fsh;
    FshEntry pal, pic;
    uint32_t i;
    uint8_t rgb[768];
    if (chunk_open(&root, art, size) != CHUNK_OK || chunk_child(&root, FAM_CHILD_HORIZON, &horizon) != CHUNK_OK || chunk_bitmaps(&horizon, &fsh) != FSH_OK
        || fsh_find(&fsh, "!pal", &i) != FSH_OK || fsh_entry(&fsh, i, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK
        || fsh_find(&fsh, "horz", &i) != FSH_OK || fsh_entry(&fsh, i, &pic) != FSH_OK || pic.width != 1024 || pic.height != 256)
        return 0;
    for (int k = 0; k < 8; ++k)
        for (int c = 0; c < 3; ++c)
            if (abs(rgb[3 * pic.payload[128 * 1024 + 128 * k + 64] + c] - HORIZON_RGB[k][c]) > 8) return 0;
    /* the .HRZ's ground colour under the panorama */
    const uint8_t *const under = rgb + 3 * pic.payload[200 * 1024 + 64];
    if (under[0] > 16 || under[1] < 200 || under[2] > 16) return 0;
    /* one colour along the top, the one the game fills the rest of the sky with */
    for (int x = 1; x < 1024; ++x)
        if (pic.payload[x] != pic.payload[0]) return 0;
    return 1;
}

static int write_disc(const char *dir)
{
    static const int TRACKS[] = { 2, 3, 4 };
    for (int k = 0; k < 3; ++k) {
        char path[1024];
        snprintf(path, sizeof path, "%s/GAMEDATA/TRACKS/SE/TR%02d.COL", dir, TRACKS[k]);
        shape(data, TRACKS[k]);
        if (!write_col(path, data)) return 0;
    }
    return write_ground(dir) && write_pictures(dir, 128, 256) && write_horizon(dir);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--disc") == 0) return write_disc(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--crowded") == 0) return placed = MANY, write_disc(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--crowd-placed") == 0) return check_crowd(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--raised") == 0) return check_raised(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--dressed") == 0) return check_dressed(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--small-sky") == 0) return write_pictures(argv[2], 85, 150) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--sky") == 0) return check_sky(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--placed") == 0) return check_placed(argv[2], argv[3]) ? 0 : 1;
    check_grades();
    check_crossing();
    check_symmetric();
    check_recentred();
    check_eased();
    check_axis_eased();
    check_inside_walls();
    check_refusals();
    check_damaged();
    return TEST_REPORT();
}
