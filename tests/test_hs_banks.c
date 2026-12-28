/* The cliffs of a High Stakes track taken out of its ground (core/formats/hs_banks.c), on quads made here. No High Stakes data. */
#include "formats/hs_banks.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { ROAD = 100, MOST = 16 };

/* a lying quad from (x0, z) to (x1, z + 6) at height y */
static Nfs3Quad flat(float x0, float x1, float z, float y, uint16_t texture)
{
    Nfs3Quad q = { { { x0, y, z }, { x1, y, z }, { x1, y, z + 6 }, { x0, y, z + 6 } }, 0, 0, 0, 0, {0} };
    q.texture = texture;
    return q;
}

/* a standing one along the road at x, in the disc's order: its picture's top left first */
static Nfs3Quad wall(float x, float z, float foot, float top, uint16_t texture)
{
    Nfs3Quad q = { { { x, top, z }, { x, top, z + 6 }, { x, foot, z + 6 }, { x, foot, z } }, 0, 0, 0, 0, {0} };
    q.texture = texture;
    return q;
}

static Nfs3Frd make(const Nfs3Quad *quads, int count)
{
    Nfs3Frd frd;
    memset(&frd, 0, sizeof frd);
    frd.quads = malloc((size_t)count * sizeof *quads);
    memcpy(frd.quads, quads, (size_t)count * sizeof *quads);
    frd.quad_count = count;
    return frd;
}

static double road[ROAD][3];
static int solid(void *context, unsigned texture) { return context == NULL || texture != *(const unsigned *)context; }

static void test_split(void)
{
    const Nfs3Quad in[] = {
        flat(-5, 5, 12, 0, 1),            /* the road */
        flat(5, 12, 12, 0.3f, 2),         /* its verge */
        wall(12, 12, 0, 8, 3),            /* a cliff */
        flat(12, 20, 12, 8, 4),           /* the ledge on it */
        flat(-30, -12, 12, -9, 5),        /* a drop: stays ground */
        wall(-12, 12, -9, 0, 6),          /* its side: stays ground */
        wall(200, 12, 0, 30, 7),          /* far: stays */
        flat(-6, -0.5f, 12, 6, 8),        /* a bridge over the road */
        flat(-6, -0.5f, 18, 6, 8),
        wall(12, 18, 0, 8, 3),
    };
    Nfs3Frd frd = make(in, (int)(sizeof in / sizeof *in));
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 5);
    int left = 0;
    for (int i = 0; i < frd.quad_count; ++i) left |= 1 << frd.quads[i].texture;
    CHECK_EQ_INT(left, 1 << 1 | 1 << 2 | 1 << 5 | 1 << 6 | 1 << 7);
    CHECK_EQ_INT(frd.object_count, 2);    /* one a side: the cliff with its ledge, and the bridge's middle to the other */
    nfs3_frd_free(&frd);
}

/* a flat face high over the road and far from it: a ledge when a cliff stands in front of it, a hill's top (ground) when none does */
static void test_hill_top(void)
{
    const Nfs3Quad alone[] = { flat(12, 20, 12, 8, 1), flat(12, 20, 18, 8, 1) };
    Nfs3Frd frd = make(alone, 2);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    CHECK_EQ_INT(frd.object_count, 0);
    nfs3_frd_free(&frd);
    const Nfs3Quad backed[] = { wall(12, 12, 0, 8, 2), flat(12, 20, 12, 8, 1) };
    frd = make(backed, 2);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 0);
    nfs3_frd_free(&frd);
}

/* what a ledge rests on is a wall that reaches it: a gentle bank in front, or a low kerb wall under a high top, leaves the top in the ground */
static void test_ledge_needs_a_wall(void)
{
    Nfs3Quad bank = flat(9, 12, 12, 0, 2);
    bank.corner[1][0] = bank.corner[2][0] = 10.5f, bank.corner[1][1] = bank.corner[2][1] = 3;   /* |ny| 0.45 */
    Nfs3Quad bank2 = bank;
    for (int v = 0; v < 4; ++v) bank2.corner[v][2] += 6;
    const Nfs3Quad gentle[] = { bank, bank2, flat(12, 20, 12, 3, 1), flat(12, 20, 18, 3, 1) };
    Nfs3Frd frd = make(gentle, 4);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    nfs3_frd_free(&frd);
    const Nfs3Quad low[] = { wall(12, 12, 0, 3, 2), wall(12, 18, 0, 3, 2), flat(12, 20, 12, 8, 1), flat(12, 20, 18, 8, 1) };
    frd = make(low, 4);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    nfs3_frd_free(&frd);
}

/* a wall, a leaning bank on it and the ledge on the bank leave the ground together: a ledge left behind made the ground climb to it at the rows where it
 * was seen and not at the ones beside them, wedges of ground between them */
static void test_ledge_over_a_bank_on_a_wall(void)
{
    Nfs3Quad bank = flat(12, 14, 12, 8, 2);
    bank.corner[1][1] = bank.corner[2][1] = 12;   /* |ny| 0.45 */
    Nfs3Quad bank2 = bank;
    for (int v = 0; v < 4; ++v) bank2.corner[v][2] += 6;
    const Nfs3Quad in[] = { wall(12, 12, 0, 8, 3), wall(12, 18, 0, 8, 3), bank, bank2, flat(14, 22, 12, 12, 1), flat(14, 22, 18, 12, 1) };
    Nfs3Frd frd = make(in, 6);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 0);
    nfs3_frd_free(&frd);
}

static void test_shape(void)
{
    const Nfs3Quad in[] = { wall(12, 12, 0, 8, 3), wall(12, 18, 0, 8, 9) };
    Nfs3Frd frd = make(in, 2);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 0);
    CHECK_EQ_INT(frd.object_count, 1);
    if (frd.object_count != 1) return;
    const Nfs3Object *o = &frd.objects[0];
    CHECK_EQ_INT(o->polygon_count, 2);
    CHECK_EQ_INT(o->vertex_count, 8);
    /* each face with the disc's shape and its picture as the disc lays it: the vertices come in the picture's order */
    for (int i = 0; i < 2; ++i)
        for (int v = 0; v < 4; ++v)
            for (int k = 0; k < 3; ++k)
                CHECK(fabs(o->position[k] + o->vertices[o->polygons[i].vertex[v]][k] - in[i].corner[v][k]) < 1e-4);
    CHECK_EQ_INT(o->polygons[0].texture, 4 * 3);
    CHECK_EQ_INT(o->polygons[1].texture, 4 * 9);
    CHECK(fabs(o->position[2] - 21) < 1e-6);   /* it stands at its far end: a model behind the car is dropped whole */
    CHECK(fabs(o->position[1]) < 1e-6);
    nfs3_frd_free(&frd);
}

/* a sloped bank whose highest edge is not its first: its picture stays in the disc's order, never turned to put that edge on top */
static void test_bank_order(void)
{
    const Nfs3Quad bank = { { { 10, 0, 18 }, { 11, 3, 18 }, { 11, 3, 12 }, { 10, 0, 12 } }, 3, 0, 0, 0, {0} };
    const Nfs3Quad in[] = { bank, bank };
    Nfs3Frd frd = make(in, 2);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.object_count, 1);
    if (frd.object_count == 1) CHECK_EQ_INT(frd.objects[0].polygons[0].texture, 4 * 3);
    nfs3_frd_free(&frd);
}

static void test_alone(void)
{
    const Nfs3Quad in[] = { wall(12, 12, 0, 8, 3) };
    Nfs3Frd frd = make(in, 1);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 1);      /* one face alone would be a picture that turns to face the road */
    CHECK_EQ_INT(frd.object_count, 0);
    nfs3_frd_free(&frd);
}

/* a forest's wall (a picture with gaps between its trees) is no cliff: it stays with the ground */
static void test_see_through(void)
{
    const Nfs3Quad in[] = { wall(12, 12, 0, 8, 5), wall(12, 18, 0, 8, 5) };
    Nfs3Frd frd = make(in, 2);
    unsigned trees = 5;
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, &trees, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    CHECK_EQ_INT(frd.object_count, 0);
    nfs3_frd_free(&frd);
}

/* one standing high over the road (on a hill, gaps and all) is no ground either: the ground's heights would climb to its top. Tall, it is a model */
static void test_high_see_through(void)
{
    const Nfs3Quad in[] = { wall(14, 12, 30, 55, 5), wall(14, 18, 30, 55, 5) };
    Nfs3Frd frd = make(in, 2);
    unsigned trees = 5;
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, &trees, NULL));
    CHECK_EQ_INT(frd.quad_count, 0);
    CHECK_EQ_INT(frd.object_count, 1);   /* drawn: a forest up a hill */
    nfs3_frd_free(&frd);
}

/* a forest's wall stands a little beyond the reach of the banks and ledges: the ground never draws a wall, so without a model the hill is bare */
static void test_far_forest_wall(void)
{
    const Nfs3Quad in[] = {
        wall(46, 12, 16, 40, 5), wall(46, 18, 16, 40, 5),   /* the forest */
        wall(60, 36, 16, 40, 5), wall(60, 42, 16, 40, 5),   /* too far */
        wall(46, 72, 0, 5, 3), wall(46, 78, 0, 5, 3),       /* that far, a low wall is left */
    };
    Nfs3Frd frd = make(in, 6);
    unsigned trees = 5;
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, &trees, NULL));
    CHECK_EQ_INT(frd.quad_count, 4);
    CHECK_EQ_INT(frd.object_count, 1);
    nfs3_frd_free(&frd);
}

/* where a cliff stands, how near its foot comes to the road on each side (the car has to hit it there) */
static void test_feet(void)
{
    const Nfs3Quad in[] = { wall(12, 12, 0, 8, 3), wall(9, 18, 0, 8, 3), wall(-14, 60, 0, 8, 3), wall(-14, 66, 0, 8, 3), flat(-9, -2, 120, 6, 4), flat(-9, -2, 126, 6, 4) };
    Nfs3Frd frd = make(in, 6);
    static double feet[ROAD][2];
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, feet));
    CHECK(fabs(feet[2][1] - 12) < 1e-6);      /* right of the road: x > 0, going along +z (the left is [0]) */
    CHECK(fabs(feet[3][1] - 9) < 1e-6);
    CHECK(isinf(feet[3][0]));
    CHECK(fabs(feet[10][0] - 14) < 1e-6);
    CHECK(isinf(feet[20][0]) && isinf(feet[21][0]));   /* a roof over the road has no foot */
    CHECK(isinf(feet[50][0]) && isinf(feet[50][1]));
    nfs3_frd_free(&frd);
}

/* a forest's wall is see-through and stands many metres: it is drawn as a model. A see-through fence beside the road stays with the ground's dressing */
static void test_see_through_forest_wall(void)
{
    const unsigned glass = 9;
    const Nfs3Quad in[] = { wall(24, 12, 3, 23, 9), wall(24, 18, 3, 23, 9), wall(12, 12, 0, 3, 9), wall(12, 18, 0, 3, 9) };
    Nfs3Frd frd = make(in, 4);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, (void *)&glass, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    CHECK_EQ_INT(frd.object_count, 1);
    nfs3_frd_free(&frd);
}

/* the guard rails the ground's dressing did not find a fence for: objects with the disc's shape. One it did show, in that stretch and side, stays its */
static void test_rails(void)
{
    const Nfs3Quad in[] = {
        wall(12, 12, -0.1f, 1.0f, 9), wall(12, 18, -0.1f, 1.0f, 9),     /* a rail on the left */
        wall(-12, 12, -0.1f, 1.0f, 8), wall(-12, 18, -0.1f, 1.0f, 8),   /* one the dressing showed, by its first face */
        wall(12, 300, 0, 8, 9), wall(12, 306, 0, 8, 9),                 /* tall: the banks' business */
        flat(12, 20, 312, 0.8f, 9), flat(12, 20, 318, 0.8f, 9),         /* lying */
        wall(30, 400, -0.1f, 1.0f, 9), wall(30, 406, -0.1f, 1.0f, 9),   /* far from the road */
        wall(12, 450, -9, -7.5f, 9), wall(12, 456, -9, -7.5f, 9),       /* under the road */
    };
    const uint8_t shown[sizeof in / sizeof *in] = { [2] = 1 };
    Nfs3Frd frd = make(in, (int)(sizeof in / sizeof *in)), out;
    memset(&out, 0, sizeof out);
    CHECK(hs_rails(&out, &frd, shown, (const double (*)[3])road, ROAD));
    CHECK_EQ_INT(out.object_count, 1);
    CHECK(out.object_count == 1 && out.objects[0].polygon_count == 2 && out.objects[0].polygons[0].texture == 4 * 9);
    CHECK_EQ_INT(frd.quad_count, (int)(sizeof in / sizeof *in));   /* the ground keeps them */
    nfs3_frd_free(&out);
    nfs3_frd_free(&frd);
}

/* a quad the disc marks as turned half round (both bits, 0x30: its vertices start at the picture's foot) keeps its picture turned; one bit alone does not */
static void test_turned_rails(void)
{
    static const uint16_t FLAGS[3] = { 0x30, 0x10, 0x20 };
    static const int TURN[3] = { 2, 0, 0 };
    for (int f = 0; f < 3; ++f) {
        Nfs3Quad in[] = { wall(12, 12, -0.1f, 1.0f, 9), wall(12, 18, -0.1f, 1.0f, 9) };
        for (int i = 0; i < 2; ++i) in[i].texture_flags = FLAGS[f];
        const uint8_t shown[2] = { 0 };
        Nfs3Frd frd = make(in, 2), out;
        memset(&out, 0, sizeof out);
        CHECK(hs_rails(&out, &frd, shown, (const double (*)[3])road, ROAD));
        CHECK(out.object_count == 1 && out.objects[0].polygon_count == 2);
        for (int i = 0; out.object_count == 1 && i < out.objects[0].polygon_count; ++i)
            CHECK_EQ_INT(out.objects[0].polygons[i].texture, 4 * 9 + TURN[f]);
        nfs3_frd_free(&out);
        nfs3_frd_free(&frd);
    }
}

/* a barrier on a banked road goes down with the road's low side, under the middle: the panels that carry it on stay with it */
static void test_rails_on_a_bank(void)
{
    Nfs3Quad in[] = {
        wall(12, 12, -0.1f, 1.0f, 9), wall(12, 18, -0.1f, 1.0f, 9),
        wall(12, 24, -0.1f, 1.0f, 9), wall(12, 30, -0.9f, 0.2f, 9), wall(12, 36, -0.9f, 0.2f, 9),   /* goes down, then stays low */
        wall(12, 450, -0.9f, 0.2f, 9), wall(12, 456, -0.9f, 0.2f, 9),                               /* as low, and no rail leads to it */
    };
    in[2].corner[1][1] = 0.2f, in[2].corner[2][1] = -0.9f;   /* its far end meets the low panel's */
    for (int i = 0; i < (int)(sizeof in / sizeof *in); ++i)   /* a barrier's face leans; its last panel a touch more than a board does */
        for (int v = 0; v < 2; ++v) in[i].corner[v][0] += i == 4 ? 0.45f : 0.40f;
    const uint8_t shown[sizeof in / sizeof *in] = { 0 };
    Nfs3Frd frd = make(in, (int)(sizeof in / sizeof *in)), out;
    memset(&out, 0, sizeof out);
    CHECK(hs_rails(&out, &frd, shown, (const double (*)[3])road, ROAD));
    int polygons = 0;
    for (int i = 0; i < out.object_count; ++i) polygons += out.objects[i].polygon_count;
    CHECK_EQ_INT(polygons, 5);
    nfs3_frd_free(&out);
    nfs3_frd_free(&frd);
}

/* the boards along a wall lean back a little and stand no higher than a fence: not a bank's, not the ground's, but drawn as pieces of their own */
static void test_leaning_boards(void)
{
    Nfs3Quad in[2];
    for (int i = 0; i < 2; ++i) {
        const float z = 12.0f + 6.0f * (float)i;
        in[i] = wall(12, z, 0, 2, 9);
        in[i].corner[0][0] = in[i].corner[1][0] = 12.7f;   /* the top, farther from the road */
    }
    CHECK(hs_board(&in[0]));
    const Nfs3Quad upright = wall(12, 12, 0, 2, 9), ground = flat(3, 9, 12, 0, 9);
    CHECK(!hs_board(&upright));
    CHECK(!hs_board(&ground));
    /* the ground's walls leave boards out (hs_board), so one of the same picture that does not lean does not take them with it */
    const uint8_t shown[3] = { 0, 0, 1 };
    Nfs3Quad with_upright[3] = { in[0], in[1], wall(12, 24, 0, 2, 9) };
    Nfs3Frd mixed = make(with_upright, 3), own;
    memset(&own, 0, sizeof own);
    CHECK(hs_rails(&own, &mixed, shown, (const double (*)[3])road, ROAD));
    CHECK_EQ_INT(own.object_count, 1);
    nfs3_frd_free(&own);
    nfs3_frd_free(&mixed);
    Nfs3Frd frd = make(in, 2), out;
    memset(&out, 0, sizeof out);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 2);
    CHECK_EQ_INT(frd.object_count, 0);
    CHECK(hs_rails(&out, &frd, shown + 0, (const double (*)[3])road, ROAD));
    CHECK_EQ_INT(out.object_count, 1);
    nfs3_frd_free(&out);
    nfs3_frd_free(&frd);
}

/* a model is painted at its far end, so what is nearer covers it: a long run of cliff is several models, each of eight road points at most */
static void test_long_cliff(void)
{
    Nfs3Quad in[24];
    for (int i = 0; i < 24; ++i) in[i] = wall(12, 6.0f * (float)i, 0, 8, 3);
    Nfs3Frd frd = make(in, 24);
    CHECK(hs_banks(&frd, (const double (*)[3])road, ROAD, solid, NULL, NULL));
    CHECK_EQ_INT(frd.quad_count, 0);
    CHECK_EQ_INT(frd.object_count, 3);
    nfs3_frd_free(&frd);
}

int main(void)
{
    for (int i = 0; i < ROAD; ++i) road[i][0] = 0, road[i][1] = 0, road[i][2] = 6.0 * i;
    test_split();
    test_ledge_needs_a_wall();
    test_hill_top();
    test_ledge_over_a_bank_on_a_wall();
    test_see_through_forest_wall();
    test_rails();
    test_rails_on_a_bank();
    test_leaning_boards();
    test_turned_rails();
    test_long_cliff();
    test_shape();
    test_bank_order();
    test_alone();
    test_see_through();
    test_high_see_through();
    test_far_forest_wall();
    test_feet();
    return TEST_REPORT();
}
