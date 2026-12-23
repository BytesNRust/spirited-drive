/* The choice of a Need for Speed II track's objects. */
#include "formats/nfs2_pick.h"
#include "test.h"

/* an upright 2 x 3 m quadrilateral on the x axis, the same turned a quarter, a flat one on the ground, and a box-like pair of faces */
static float upright[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 1, 3, 0 }, { -1, 3, 0 } };
static float corner_a[5][3] = { { 0, 0, 0 }, { 4, 0, 0 }, { 4, 2, 0 }, { 0, 2, 0 }, { 0, 0, 2 } };
static float corner_b[5][3] = { { 0, 0, 0 }, { 0, 0, -4 }, { 0, 2, -4 }, { 0, 2, 0 }, { 2, 0, 0 } };   /* corner_a turned a quarter */
static float ground[4][3] = { { 0, 0, 0 }, { 2, 0, 0 }, { 2, 0, 2 }, { 0, 0, 2 } };
static Nfs2Polygon two[2] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 2, NFS2_NO_BACK, { 0, 3, 4, 4 }, 0 } };
static Nfs2Polygon other[2] = { { 7, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 2, NFS2_NO_BACK, { 0, 3, 4, 4 }, 0 } };
static Nfs2Polygon one[1] = { { 3, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };

/* shapes: 0 corner_a, 1 the same turned, 2 corner_a in other pictures, 3 upright, 4 on the ground */
static Nfs2Shape shapes[5] = {
    { corner_a, two, 5, 2 }, { corner_b, two, 5, 2 }, { corner_a, other, 5, 2 }, { upright, one, 4, 1 }, { ground, one, 4, 1 },
};
static const double road[3][3] = { { 0, 0, 0 }, { 0, 0, 10 }, { 0, 0, 20 } };

static void test_turned_shapes_are_one_kind(void)
{
    Nfs2Placement at[] = { { { 5, 0, 0 }, 0 }, { { 5, 0, 19 }, 1 }, { { 5, 0, 10 }, 2 } };
    const Nfs2Objects o = { shapes, at, 5, 3 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 30, 30, &p, &err));
    CHECK(p.kind_count == 2 && p.chosen_count == 3);
    if (p.kind_count == 2 && p.chosen_count == 3) {
        CHECK(p.kinds[0].shape == 0 && !p.kinds[0].billboard);   /* seen twice: first */
        CHECK(p.chosen[0].kind == 0 && p.chosen[0].turn == 0 && p.chosen[0].node == 0);
        CHECK(p.chosen[1].kind == 0 && p.chosen[1].turn == 64 && p.chosen[1].node == 2);
        CHECK(p.chosen[2].kind == 1 && p.chosen[2].node == 1);
    }
    nfs2_pick_free(&p);
}

static void test_billboards_and_limits(void)
{
    Nfs2Placement at[] = { { { 40, 0, 0 }, 0 }, { { 3, 0, 0 }, 4 }, { { 4, 0, 10 }, 3 } };
    const Nfs2Objects o = { shapes, at, 5, 3 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 30, 30, &p, &err));
    CHECK(p.kind_count == 3);
    if (p.kind_count == 3) {
        int billboards = 0;
        for (int k = 0; k < 3; ++k) billboards += p.kinds[k].billboard && p.kinds[k].shape == 3;
        CHECK(billboards == 1);   /* only the upright one; the quadrilateral on the ground is a model */
    }
    nfs2_pick_free(&p);
    CHECK(nfs2_pick(&o, road, 3, 1, 0, &p, &err));
    CHECK(p.kind_count == 1 && p.chosen_count == 1);
    if (p.kind_count == 1 && p.chosen_count == 1) CHECK(p.kinds[0].shape == 4 && p.chosen[0].placement == 1);   /* near beats big and far */
    nfs2_pick_free(&p);
}

/* a road's file has 64 descriptors, one per kind shown: the two sorts share them */
static void test_no_more_kinds_than_the_road_holds(void)
{
    enum { KINDS = 70 };
    static Nfs2Polygon polygon[KINDS];
    static Nfs2Shape shape[KINDS];
    static Nfs2Placement at[KINDS];
    for (int i = 0; i < KINDS; ++i) {
        polygon[i] = (Nfs2Polygon){ (uint16_t)(100 + i), NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 };   /* its own picture: its own kind */
        shape[i] = i % 2 ? (Nfs2Shape){ upright, &polygon[i], 4, 1 } : (Nfs2Shape){ ground, &polygon[i], 4, 1 };
        at[i] = (Nfs2Placement){ { 5 + i, 0, 0 }, i };
    }
    const Nfs2Objects o = { shape, at, KINDS, KINDS };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 64, 64, &p, &err));
    CHECK_EQ_INT(p.kind_count, 64);
    CHECK_EQ_INT(p.chosen_count, 64);
    nfs2_pick_free(&p);
}

int main(void)
{
    test_turned_shapes_are_one_kind();
    test_billboards_and_limits();
    test_no_more_kinds_than_the_road_holds();
    return TEST_REPORT();
}
