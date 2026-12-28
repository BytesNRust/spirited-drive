/* The choice of a Need for Speed II track's objects. */
#include <math.h>
#include "formats/nfs2_pick.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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
    Nfs2Placement at[] = { { { 5, 0, 0 }, 0, 0, 0 }, { { 5, 0, 21 }, 1, 0, 0 }, { { 5, 0, 10 }, 2, 0, 0 } };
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

/* a stretch of a wall or a roof (its anchor a node) meets the next one: a model half a metre off would open a slit to the sky between them,
 * where a thing standing alone may share one */
static void test_stretches_share_a_model_only_when_they_match(void)
{
    static float panel[4][3] = { { 0, 6, 0 }, { 6, 6, 0 }, { 6, 6, 8 }, { 0, 6, 8 } };
    static float bent[4][3] = { { 0, 6, 0 }, { 6, 6, 0 }, { 6, 6, 8 }, { -0.5f, 6, 8 } };
    static float again[4][3] = { { 0, 6, 0 }, { 6, 6, 0 }, { 6, 6, 8 }, { 0, 6, 8 } };
    Nfs2Shape roof[3] = { { panel, one, 4, 1 }, { bent, one, 4, 1 }, { again, one, 4, 1 } };
    Nfs2Placement cut[] = { { { 5, 0, 0 }, 0, 1, 0 }, { { 5, 0, 10 }, 1, 2, 0 }, { { 5, 0, 20 }, 2, 3, 0 } };
    Nfs2Placement alone[] = { { { 5, 0, 0 }, 0, 0, 0 }, { { 5, 0, 10 }, 1, 0, 0 } };
    const Nfs2Objects stretches = { roof, cut, 3, 3 }, things = { roof, alone, 3, 2 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&stretches, road, 3, 30, 30, &p, &err));
    CHECK_EQ_INT(p.kind_count, 2);   /* the two that match, and the bent one */
    CHECK_EQ_INT(p.chosen_count, 3);
    nfs2_pick_free(&p);
    CHECK(nfs2_pick(&things, road, 3, 30, 30, &p, &err));
    CHECK_EQ_INT(p.kind_count, 1);
    nfs2_pick_free(&p);
}

/* a thing goes with the stretch of road it stands on, the node at or behind it: with the nearest, one just short of a node is painted before the ground
 * around it, which then hides its lower half */
static void test_a_thing_goes_with_the_stretch_it_stands_on(void)
{
    Nfs2Placement at[] = { { { 5, 0, 9 }, 3, 0, 0 }, { { 5, 0, 11 }, 3, 0, 0 }, { { 5, 0, -1 }, 3, 0, 0 } };
    const Nfs2Objects o = { shapes, at, 5, 3 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 30, 30, &p, &err));
    CHECK_EQ_INT(p.chosen_count, 3);
    if (p.chosen_count == 3) {
        CHECK_EQ_INT(p.chosen[0].node, 0);
        CHECK_EQ_INT(p.chosen[1].node, 1);
        CHECK_EQ_INT(p.chosen[2].node, 0);   /* before the road's first point */
    }
    nfs2_pick_free(&p);
}

static void test_billboards_and_limits(void)
{
    Nfs2Placement at[] = { { { 40, 0, 0 }, 0, 0, 0 }, { { 3, 0, 0 }, 4, 0, 0 }, { { 4, 0, 10 }, 3, 0, 0 } };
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

/* a stage has few flat pictures: a kind past them stands as a model instead of being left out, turned as the disc has it */
static void test_a_picture_past_the_limit_is_a_model(void)
{
    static float quarter[4][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 0, 3, -1 }, { 0, 3, 1 } };
    static Nfs2Polygon post[1] = { { 5, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    Nfs2Shape shape[3] = { { upright, one, 4, 1 }, { upright, post, 4, 1 }, { quarter, post, 4, 1 } };
    Nfs2Placement at[] = { { { 5, 0, 0 }, 0, 0, 0 }, { { 40, 0, 10 }, 1, 0, 0 }, { { 40, 0, 19 }, 2, 0, 0 } };
    const Nfs2Objects o = { shape, at, 3, 3 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 30, 1, &p, &err));
    CHECK_EQ_INT(p.kind_count, 2);
    CHECK_EQ_INT(p.chosen_count, 3);
    if (p.kind_count == 2 && p.chosen_count == 3) {
        CHECK(p.kinds[0].shape == 0 && p.kinds[0].billboard);
        CHECK(p.kinds[1].shape == 1 && !p.kinds[1].billboard);
        CHECK(p.chosen[1].turn == 0 && p.chosen[2].turn == 64);
    }
    nfs2_pick_free(&p);
}

/* a road's file holds 2048 descriptors, one per kind shown (High Stakes meets 1399 kinds): the two sorts share them, and what is past them is counted */
static void test_no_more_kinds_than_the_road_holds(void)
{
    enum { KINDS = 2100 };
    static Nfs2Polygon polygon[KINDS];
    static Nfs2Shape shape[KINDS];
    static Nfs2Placement at[KINDS];
    for (int i = 0; i < KINDS; ++i) {
        polygon[i] = (Nfs2Polygon){ (uint16_t)(100 + i), NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 };   /* its own picture: its own kind */
        shape[i] = i % 2 ? (Nfs2Shape){ upright, &polygon[i], 4, 1 } : (Nfs2Shape){ ground, &polygon[i], 4, 1 };
        at[i] = (Nfs2Placement){ { 5 + i, 0, 0 }, i, 0, 0 };
    }
    const Nfs2Objects o = { shape, at, KINDS, KINDS };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 2048, 2048, &p, &err));
    CHECK_EQ_INT(p.kind_count, 2048);
    CHECK_EQ_INT(p.chosen_count, 2048);
    CHECK_EQ_INT(p.left_out, KINDS - 2048);
    nfs2_pick_free(&p);
}

/* a tree as the discs make one: three upright planes crossing at the trunk, 4 m wide and 6 m high; and the same a little and much taller */
#define TREE(h) { { -2, 0, 0 }, { 2, 0, 0 }, { 2, h, 0 }, { -2, h, 0 }, \
                  { -1, 0, -1.7f }, { 1, 0, 1.7f }, { 1, h, 1.7f }, { -1, h, -1.7f }, \
                  { 1, 0, -1.7f }, { -1, 0, 1.7f }, { -1, h, 1.7f }, { 1, h, -1.7f } }
static float tree[12][3] = TREE(6), taller[12][3] = TREE(7), giant[12][3] = TREE(18);
static Nfs2Polygon leaves[3] = { { 9, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 9, NFS2_NO_BACK, { 4, 5, 6, 7 }, 0 }, { 9, NFS2_NO_BACK, { 8, 9, 10, 11 }, 0 } };

static void test_crossed_trees_are_billboards_by_picture_and_height(void)
{
    static Nfs2Shape wood[4] = { { tree, leaves, 12, 3 }, { taller, leaves, 12, 3 }, { giant, leaves, 12, 3 }, { corner_a, two, 5, 2 } };
    Nfs2Placement at[] = { { { 5, 0, 0 }, 0, 0, 0 }, { { 5, 0, 10 }, 1, 0, 0 }, { { 5, 0, 19 }, 2, 0, 0 }, { { 8, 0, 10 }, 3, 0, 0 } };
    const Nfs2Objects o = { wood, at, 4, 4 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 30, 30, &p, &err));
    CHECK_EQ_INT(p.kind_count, 3);   /* the two near in height, the giant, the walls */
    CHECK_EQ_INT(p.chosen_count, 4);
    int boards = 0;
    for (int k = 0; k < p.kind_count; ++k) boards += p.kinds[k].billboard;
    CHECK_EQ_INT(boards, 2);
    CHECK(nfs2_is_billboard(&wood[0]) && !nfs2_is_billboard(&wood[3]));   /* walls that only touch are a building's */
    nfs2_pick_free(&p);
}

/* Need for Speed III's: three planes standing out from the trunk at (1, z 0), a third of a turn apart, each one half of the tree */
static void test_a_star_of_half_planes_is_a_tree(void)
{
    static float star[8][3] = { { 1, 0, 0 }, { 1, 9, 0 }, { 5, 9, 0 }, { 5, 0, 0 }, { -1, 9, 3.5f }, { -1, 0, 3.5f }, { -1, 9, -3.5f }, { -1, 0, -3.5f } };
    static Nfs2Polygon halves[3] = { { 9, NFS2_NO_BACK, { 2, 1, 0, 3 }, 0 }, { 9, NFS2_NO_BACK, { 1, 4, 5, 0 }, 0 }, { 9, NFS2_NO_BACK, { 6, 1, 0, 7 }, 0 } };
    static Nfs2Polygon walls[3] = { { 9, NFS2_NO_BACK, { 2, 1, 0, 3 }, 0 }, { 9, NFS2_NO_BACK, { 1, 4, 5, 0 }, 0 }, { 9, NFS2_NO_BACK, { 4, 6, 7, 5 }, 0 } };
    const Nfs2Shape tree_star = { star, halves, 8, 3 }, shed = { star, walls, 8, 3 };
    const int trunk = nfs2_trunk(&tree_star);
    CHECK(trunk == 0 || trunk == 1);
    CHECK(nfs2_is_billboard(&tree_star));
    CHECK(nfs2_trunk(&shed) == -1 && !nfs2_is_billboard(&shed));   /* walls round a corner share no one edge */
}

/* a landmark seen once outranks a small thing repeated beside the road */
static void test_a_landmark_beats_repeated_small_things(void)
{
    static float hall[4][3] = { { 0, 0, 0 }, { 30, 0, 0 }, { 30, 0, 30 }, { 0, 0, 30 } };
    static Nfs2Polygon roof[1] = { { 11, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static Nfs2Shape town[2] = { { ground, one, 4, 1 }, { hall, roof, 4, 1 } };
    Nfs2Placement at[] = { { { 5, 0, 0 }, 0, 0, 0 }, { { 5, 0, 5 }, 0, 0, 0 }, { { 5, 0, 10 }, 0, 0, 0 }, { { 5, 0, 15 }, 0, 0, 0 }, { { 5, 0, 20 }, 0, 0, 0 }, { { 60, 0, 10 }, 1, 0, 0 } };
    const Nfs2Objects o = { town, at, 2, 6 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 1, 0, &p, &err));
    CHECK(p.kind_count == 1 && p.kinds[0].shape == 1);
    nfs2_pick_free(&p);
}

/* a covered bridge is pieces: a roof or beam over the road and the posts beside it. With few places they go before anything off the road, however big */
static void test_what_stands_over_the_road_goes_first(void)
{
    static float beam[4][3] = { { -8, 5, 0 }, { 8, 5, 0 }, { 8, 6, 0 }, { -8, 6, 0 } };
    static float post[4][3] = { { -0.5f, 0, 0 }, { 0.5f, 0, 0 }, { 0.5f, 5, 0 }, { -0.5f, 5, 0 } };
    static float shed[5][3] = { { 0, 0, 0 }, { 30, 0, 0 }, { 30, 10, 0 }, { 0, 10, 0 }, { 0, 0, 30 } };
    static Nfs2Polygon beam_face[2] = { { 20, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 22, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static Nfs2Polygon post_face[2] = { { 21, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 23, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    Nfs2Shape shape[3] = { { beam, beam_face, 4, 2 }, { post, post_face, 4, 2 }, { shed, two, 5, 2 } };
    Nfs2Placement at[] = { { { 0, 0, 10 }, 0, 0, 0 }, { { 9, 0, 10 }, 1, 0, 0 }, { { 25, 0, 0 }, 2, 0, 0 } };
    const Nfs2Objects o = { shape, at, 3, 3 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 2, 0, &p, &err));
    CHECK_EQ_INT(p.kind_count, 2);
    if (p.kind_count == 2) CHECK(p.kinds[0].shape != 2 && p.kinds[1].shape != 2);
    nfs2_pick_free(&p);
}

/* wires over the road are long and show next to nothing: with one place it is the gateway's, not theirs */
static void test_a_wire_is_not_a_landmark(void)
{
    static float wire[4][3] = { { 0, 8, -40 }, { 0.1f, 8, -40 }, { 0.1f, 8, 40 }, { 0, 8, 40 } };
    static float gate[4][3] = { { -5, 4, 0 }, { 5, 4, 0 }, { 5, 7, 0 }, { -5, 7, 0 } };
    static Nfs2Polygon wire_face[2] = { { 30, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 31, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static Nfs2Polygon gate_face[2] = { { 32, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 33, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    Nfs2Shape shape[2] = { { wire, wire_face, 4, 2 }, { gate, gate_face, 4, 2 } };
    Nfs2Placement at[] = { { { 0, 0, 10 }, 0, 0, 0 }, { { 0, 0, 10 }, 1, 0, 0 } };
    const Nfs2Objects o = { shape, at, 2, 2 };
    Nfs2Pick p;
    ExchangeError err = {{0}};
    CHECK(nfs2_pick(&o, road, 3, 1, 0, &p, &err));
    CHECK_EQ_INT(p.kind_count, 1);
    if (p.kind_count == 1) CHECK_EQ_INT(p.kinds[0].shape, 1);
    nfs2_pick_free(&p);
}

/* an upright 2 x 3 m piece of a house, `polygons` times over, in its own picture: owned, as the reader leaves them */
static Nfs2Shape piece(int picture, int polygons)
{
    Nfs2Shape s = { malloc(sizeof upright), malloc((size_t)polygons * sizeof *s.polygons), 4, polygons };
    memcpy(s.vertices, upright, sizeof upright);
    for (int i = 0; i < polygons; ++i) s.polygons[i] = (Nfs2Polygon){ (uint16_t)(picture + i % 2 * 100), NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 };
    return s;
}

static Nfs2Objects town_of(const Nfs2Shape *shape, int shapes_count, const Nfs2Placement *at, int count)
{
    Nfs2Objects o = { malloc((size_t)shapes_count * sizeof *o.shapes), malloc((size_t)count * sizeof *o.placements), shapes_count, count };
    memcpy(o.shapes, shape, (size_t)shapes_count * sizeof *o.shapes);
    memcpy(o.placements, at, (size_t)count * sizeof *o.placements);
    return o;
}

/* a house is many pieces, each its own shape: they would take a model each, so neighbours are one */
static void test_neighbouring_pieces_are_one_model(void)
{
    const Nfs2Shape shape[5] = { piece(40, 2), piece(41, 2), piece(42, 2), piece(43, 2), piece(44, 1) };
    const Nfs2Placement at[] = { { { 20, 1, 0 }, 0, 0, 0 }, { { 28, 2, 4 }, 1, 0, 0 }, { { 120, 0, 0 }, 2, 0, 0 },
                                 { { 20, 0, 6 }, 3, 0, 0 }, { { 24, 0, 6 }, 3, 0, 0 },   /* one shape twice: a kind of its own already */
                                 { { 22, 0, 2 }, 4, 0, 0 } };                      /* one upright quadrilateral: a billboard */
    Nfs2Objects o = town_of(shape, 5, at, 6);
    ExchangeError err = {{0}};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 5);
    const Nfs2Shape *house = NULL;
    for (int i = 0; i < o.placement_count; ++i)
        if (o.placements[i].position[0] == 20 && o.placements[i].position[2] == 0) house = &o.shapes[o.placements[i].shape];
    CHECK(house != NULL && house->polygon_count == 4 && house->vertex_count == 8);
    if (house != NULL && house->vertex_count == 8) {
        CHECK_EQ_INT(house->polygons[2].texture, 41);
        const float *v = house->vertices[house->polygons[2].vertex[0]];
        CHECK(v[0] == 7 && v[1] == 1 && v[2] == 4);   /* where it stood, from the first one's place */
    }
    nfs2_objects_free(&o);
}

/* a low barrier stays a mesh of its own: joined to the bank beside it, it would be drawn from the bank's place and the nearer ground paint over it */
static void test_a_barrier_is_joined_to_nothing(void)
{
    const Nfs2Shape shape[2] = { piece(40, 2), piece(41, 2) };
    const Nfs2Placement at[] = { { { 20, 1, 0 }, 0, 0, 0 }, { { 28, 2, 4 }, 1, 0, 1 } };
    Nfs2Objects o = town_of(shape, 2, at, 2);
    ExchangeError err = {{0}};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 2);
    nfs2_objects_free(&o);
}

/* a polygon with a back is two faces to the model's limit */
static void test_backs_count_as_faces(void)
{
    Nfs2Shape shape[2] = { piece(60, 300), piece(61, 300) };
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < 300; ++i) shape[s].polygons[i].back = 62;
    const Nfs2Placement at[] = { { { 20, 0, 0 }, 0, 0, 0 }, { { 24, 0, 0 }, 1, 0, 0 } };
    Nfs2Objects o = town_of(shape, 2, at, 2);
    ExchangeError err = {{0}};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 2);
    nfs2_objects_free(&o);
}

/* what the race sorts is 1000 polygons to a model, and a wire shows next to nothing however near */
static void test_joined_pieces_keep_within_a_model(void)
{
    static float wire[4][3] = { { 0, 8, -10 }, { 0.1f, 8, -10 }, { 0.1f, 8, 10 }, { 0, 8, 10 } };
    Nfs2Shape shape[3] = { piece(50, 600), piece(51, 600), piece(52, 2) };
    memcpy(shape[2].vertices, wire, sizeof wire);
    const Nfs2Placement at[] = { { { 20, 0, 0 }, 0, 0, 0 }, { { 24, 0, 0 }, 1, 0, 0 }, { { 22, 0, 0 }, 2, 0, 0 } };
    Nfs2Objects o = town_of(shape, 3, at, 3);
    ExchangeError err = {{0}};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 3);
    nfs2_objects_free(&o);
}

/* a guardrail of `quads` 5 m stretches, 1.2 m tall, going up `rise` m each, in one picture: owned, as the reader leaves them */
static Nfs2Shape rail(int quads, float rise)
{
    Nfs2Shape s = { malloc((size_t)(2 * quads + 2) * sizeof *s.vertices), malloc((size_t)quads * sizeof *s.polygons), 2 * quads + 2, quads };
    for (int i = 0; i <= quads; ++i)
        for (int k = 0; k < 2; ++k) {
            float *v = s.vertices[2 * i + k];
            v[0] = 5.0f * (float)i - 2.5f * (float)quads, v[1] = rise * (float)i + 1.2f * (float)k, v[2] = 0;
        }
    for (int i = 0; i < quads; ++i)
        s.polygons[i] = (Nfs2Polygon){ 79, NFS2_NO_BACK, { (uint16_t)(2 * i), (uint16_t)(2 * i + 2), (uint16_t)(2 * i + 3), (uint16_t)(2 * i + 1) }, 0 };
    return s;
}

/* one stretch of guardrail is a single upright quadrilateral too, but it runs along the road: facing the camera it is no rail, and the few billboards a stage
 * holds are the trees' */
static void test_a_low_long_quad_is_a_fence_not_a_billboard(void)
{
    Nfs2Shape fence = rail(1, 0.6f), house_front = piece(40, 1);
    CHECK(!nfs2_is_billboard(&fence));
    CHECK(nfs2_is_billboard(&house_front));
    free(fence.vertices), free(fence.polygons), free(house_front.vertices), free(house_front.polygons);
}

static void test_a_fence_is_joined_to_nothing(void)
{
    const Nfs2Shape shape[2] = { piece(40, 2), rail(6, 0) };
    const Nfs2Placement at[] = { { { 20, 0, 0 }, 0, 0, 0 }, { { 22, 0, 3 }, 1, 0, 0 } };
    Nfs2Objects o = town_of(shape, 2, at, 2);
    ExchangeError err = {{0}};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 2);
    nfs2_objects_free(&o);
}

/* a piece is drawn from its own place on the road, and not at all once that is behind the camera: a long fence is cut into short ones, each at its own */
static void test_a_long_fence_is_cut_into_short_pieces(void)
{
    const Nfs2Shape shape[2] = { rail(6, 0.5f), piece(40, 2) };
    const Nfs2Placement at[] = { { { 100, 3, 8 }, 0, 0, 0 }, { { 200, 0, 0 }, 1, 0, 0 } };
    Nfs2Objects o = town_of(shape, 2, at, 2);
    ExchangeError err = {{0}};
    CHECK(nfs2_split_fences(&o, &err));
    CHECK_EQ_INT(o.placement_count, 4);
    int quads = 0;
    double first = 1e9, last = -1e9, top = -1e9;
    for (int i = 0; i < o.placement_count; ++i) {
        const Nfs2Shape *s = &o.shapes[o.placements[i].shape];
        if (s->polygons[0].texture != 79) continue;
        quads += s->polygon_count;
        for (int p = 0; p < s->polygon_count; ++p)
            for (int k = 0; k < 4; ++k) {
                const float *v = s->vertices[s->polygons[p].vertex[k]];
                const double x = o.placements[i].position[0] + v[0], y = o.placements[i].position[1] + v[1];
                CHECK(fabsf(v[0]) <= 5.01f);   /* about its own place */
                CHECK(fabs(o.placements[i].position[2] + v[2] - 8) < 0.01);
                if (x < first) first = x;
                if (x > last) last = x;
                if (y > top) top = y;
            }
    }
    CHECK_EQ_INT(quads, 6);
    CHECK(fabs(first - 85) < 0.01 && fabs(last - 115) < 0.01 && fabs(top - 7.2) < 0.01);   /* where it stood */
    nfs2_objects_free(&o);
}

/* a tunnel's wall, roof and the house over it come as one long piece: the race drops a whole model once its place is behind the car, and paints it with
 * one node, so a piece beside the road is cut into short stretches, each at its far end */
static void test_a_long_piece_beside_the_road_is_cut_into_stretches(void)
{
    double along[16][3] = { { 0 } };
    for (int i = 0; i < 16; ++i) along[i][2] = 5.0 * i;
    Nfs2Shape shape[3] = { { 0 }, piece(90, 2), piece(91, 1) };
    shape[0].vertex_count = 18, shape[0].polygon_count = 8;   /* eight panels of 5 m, each sharing an edge with the next */
    shape[0].vertices = malloc(18 * sizeof *shape[0].vertices);
    shape[0].polygons = malloc(8 * sizeof *shape[0].polygons);
    for (int i = 0; i < 9; ++i) {
        float *low = shape[0].vertices[2 * i], *high = shape[0].vertices[2 * i + 1];
        low[0] = high[0] = 0, low[1] = 0, high[1] = 3, low[2] = high[2] = 5.0f * i;
    }
    for (int i = 0; i < 8; ++i) {
        const uint16_t v = (uint16_t)(2 * i);
        shape[0].polygons[i] = (Nfs2Polygon){ (uint16_t)(80 + i), NFS2_NO_BACK, { v, (uint16_t)(v + 2), (uint16_t)(v + 3), (uint16_t)(v + 1) }, 0 };
    }
    const Nfs2Placement at[] = { { { -6, 0, 0 }, 0, 0, 1 }, { { 200, 0, 0 }, 1, 0, 0 }, { { 6, 0, 12 }, 2, 0, 0 } };
    Nfs2Objects o = town_of(shape, 3, at, 3);
    ExchangeError err = {{0}};
    CHECK(nfs2_stretch(&o, (const double (*)[3])along, 16, &err));
    CHECK_EQ_INT(o.placement_count, 4);   /* the wall in two; the far house and the lone board (a flat picture) as they were */
    int panels = 0, far_end = 0;
    for (int i = 0; i < o.placement_count; ++i) {
        const Nfs2Placement *p = &o.placements[i];
        const Nfs2Shape *s = &o.shapes[p->shape];
        if (p->anchor == 0) {
            CHECK(p->position[0] == 200 || p->position[0] == 6);
            continue;
        }
        panels += s->polygon_count;
        CHECK_EQ_INT(p->apart, 1);   /* a barrier cut into stretches is one still */
        double rear = 1e9;
        for (int k = 0; k < s->vertex_count; ++k)
            if (p->position[2] + s->vertices[k][2] < rear) rear = p->position[2] + s->vertices[k][2];
        /* a panel stays while the camera is in its own segment (four rows, 20 m): its piece is not filed
           under an earlier one because of a panel that starts there */
        for (int k = 0; k < s->polygon_count; ++k)
            CHECK_EQ_INT((int)(5.0 * (s->polygons[k].texture - 80)) / 20, (int)rear / 20);
        CHECK(p->position[2] == along[p->anchor - 1][2]);   /* its place is the far end: it stays while any of it is ahead */
        for (int k = 0; k < s->polygon_count; ++k) {
            const float *v = s->vertices[s->polygons[k].vertex[0]];
            CHECK(p->position[0] + v[0] == -6 && p->position[2] + v[2] == 5.0 * (s->polygons[k].texture - 80));   /* where it stood */
        }
        CHECK_EQ_INT(s->vertex_count, 2 * s->polygon_count + 2);   /* the edges stay shared */
        if (p->anchor == 9) far_end = s->polygon_count;
    }
    CHECK_EQ_INT(panels, 8);
    CHECK_EQ_INT(far_end, 4);
    /* a lone upright panel of a stretch is a wall, not a picture that turns to the road */
    Nfs2Pick pick;
    CHECK(nfs2_pick(&o, (const double (*)[3])along, 16, 8, 1, &pick, &err));
    int models = 0;
    for (int i = 0; i < pick.kind_count; ++i) models += !pick.kinds[i].billboard;
    CHECK_EQ_INT(models, 3);
    nfs2_pick_free(&pick);
    nfs2_objects_free(&o);
}

/* a circuit of 16 rows: a wall over the line goes with the lap's last stretch, not with the first one, whose place it would drag to the lap's end */
static void test_a_wall_over_the_line_stays_with_the_last_stretch(void)
{
    double ring[16][3] = { { 0 } };
    for (int i = 0; i < 16; ++i) ring[i][0] = 40 * cos(i * 0.3926990817), ring[i][2] = 40 * sin(i * 0.3926990817);
    const int rows[2][4] = { { 15, 0, 0, 15 }, { 1, 2, 2, 1 } };   /* over the line; in the first stretch */
    Nfs2Shape shape[1] = { { 0 } };
    shape[0].vertex_count = 8, shape[0].polygon_count = 2;
    shape[0].vertices = malloc(8 * sizeof *shape[0].vertices);
    shape[0].polygons = malloc(2 * sizeof *shape[0].polygons);
    for (int i = 0; i < 2; ++i) {
        for (int k = 0; k < 4; ++k) {
            float *v = shape[0].vertices[4 * i + k];
            v[0] = (float)ring[rows[i][k]][0], v[1] = k > 1 ? 3.0f : 0.0f, v[2] = (float)ring[rows[i][k]][2];
        }
        const uint16_t v = (uint16_t)(4 * i);
        shape[0].polygons[i] = (Nfs2Polygon){ 90, NFS2_NO_BACK, { v, (uint16_t)(v + 1), (uint16_t)(v + 2), (uint16_t)(v + 3) }, 0 };
    }
    const Nfs2Placement at[] = { { { 0, 0, 0 }, 0, 0, 0 } };
    Nfs2Objects o = town_of(shape, 1, at, 1);
    ExchangeError err = {{0}};
    CHECK(nfs2_stretch(&o, (const double (*)[3])ring, 16, &err));
    CHECK_EQ_INT(o.placement_count, 2);
    for (int i = 0; i < o.placement_count; ++i) CHECK(o.placements[i].anchor <= 4 || o.placements[i].anchor > 12);
    CHECK(o.placement_count == 2 && (o.placements[0].anchor <= 4) != (o.placements[1].anchor <= 4));
    nfs2_objects_free(&o);
}

int main(void)
{
    test_a_low_long_quad_is_a_fence_not_a_billboard();
    test_a_fence_is_joined_to_nothing();
    test_a_long_fence_is_cut_into_short_pieces();
    test_a_long_piece_beside_the_road_is_cut_into_stretches();
    test_a_wall_over_the_line_stays_with_the_last_stretch();
    test_neighbouring_pieces_are_one_model();
    test_a_barrier_is_joined_to_nothing();
    test_joined_pieces_keep_within_a_model();
    test_backs_count_as_faces();
    test_a_wire_is_not_a_landmark();
    test_what_stands_over_the_road_goes_first();
    test_crossed_trees_are_billboards_by_picture_and_height();
    test_a_star_of_half_planes_is_a_tree();
    test_a_landmark_beats_repeated_small_things();
    test_turned_shapes_are_one_kind();
    test_stretches_share_a_model_only_when_they_match();
    test_a_thing_goes_with_the_stretch_it_stands_on();
    test_billboards_and_limits();
    test_a_picture_past_the_limit_is_a_model();
    test_no_more_kinds_than_the_road_holds();
    return TEST_REPORT();
}
