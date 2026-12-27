/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Need for Speed III track's objects as the shapes and placements a stage is dressed with (formats/nfs3_objects.h). */
#include "formats/nfs3_objects.h"

#include "formats/nfs2_pick.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* a quad across x (a wall along the road: dx 0) or lying flat (dy 0) */
static void quad(Nfs3Quad *q, float x, float y, float z, float dx, float dy, float dz)
{
    const float c[4][3] = { { x, y, z }, { x, y, z + dz }, { x + dx, y + dy, z + dz }, { x + dx, y + dy, z } };
    memcpy(q->corner, c, sizeof c);
    q->texture = 0;
}

/* what the ground's dressing leaves of the disc's faces: the roofs over the road and the low rows standing beyond its verges */
static void test_faces(void)
{
    Nfs3Texture texture = { .bitmap = 3, .uv = { 0, 0, 1, 0, 1, 1, 0, 1 } };
    Nfs3Quad quads[11] = {0};
    quad(&quads[0], -4, 0, 0, 8, 0, 8);      /* the road */
    quad(&quads[1], -4, 6, 0, 8, 0, 8);      /* a roof, two faces */
    quad(&quads[2], -4, 6, 8, 8, 0, 8);
    quad(&quads[3], 20, 0, 0, 0, 5, 8);      /* a cornfield's edge, two faces */
    quad(&quads[4], 20, 0, 8, 0, 5, 8);
    quad(&quads[5], 24, 0, 0, 0, 18, 8);     /* a forest's wall */
    quad(&quads[6], 5, 0, 0, 0, 3, 8);       /* by the verge: the fence's or the ground's business */
    quad(&quads[7], 20, 0, 16, 0, 5, 8);     /* the dressing took it */
    quad(&quads[8], 20, 0, 600, 0, 5, 8);    /* alone: a flat picture would turn to face the road */
    quad(&quads[9], 20, 0, 300, 0, 5, 8);    /* a second field, far up the road */
    quad(&quads[10], 20, 0, 340, 0, 5, 8);
    static const uint8_t TAKEN[11] = { [7] = 1 };
    static double road[120][3];
    for (int i = 0; i < 120; ++i) road[i][2] = 6.0 * i;
    const Nfs3Frd frd = { .quads = quads, .quad_count = 11, .textures = &texture, .texture_count = 1 };

    Nfs2Objects o = {0};
    ExchangeError err = {{0}};
    CHECK(nfs3_objects_faces(&frd, TAKEN, (const double (*)[3])road, 120, &o, &err));
    /* one shape for a stretch of road, its roof and its rows together: the kinds a track may hold are few */
    CHECK_EQ_INT(o.shape_count, 2);
    CHECK_EQ_INT(o.placement_count, 2);
    if (o.placement_count != 2) { nfs2_objects_free(&o); return; }
    const Nfs2Shape *near = &o.shapes[o.placements[0].shape], *far = &o.shapes[o.placements[1].shape];
    CHECK(near->polygon_count == 4 && near->vertex_count == 16 && near->polygons[0].back == near->polygons[0].texture);
    CHECK_EQ_INT(far->polygon_count, 2);
    int roof = 0, row = 0;
    for (int v = 0; v < near->vertex_count; v += 4) {
        roof += o.placements[0].position[1] + near->vertices[v][1] == 6;
        row += o.placements[0].position[0] + near->vertices[v][0] == 20;
    }
    CHECK(roof == 2 && row == 2);
    /* a shape is drawn from its node on: the last one its faces reach, or it would vanish while half of it is ahead */
    CHECK_EQ_INT(o.placements[0].anchor, 1 + 2);
    CHECK_EQ_INT(o.placements[1].anchor, 1 + 57);
    /* and it stands at that end: the race drops a whole model whose own place is behind the car */
    for (int i = 0; i < 2; ++i) CHECK(fabs(o.placements[i].position[2] - road[o.placements[i].anchor - 1][2]) <= 6);
    Nfs2Pick pick = {0};
    CHECK(nfs2_join(&o, &err));
    CHECK_EQ_INT(o.placement_count, 2);
    CHECK(nfs2_pick(&o, (const double (*)[3])road, 120, 8, 8, &pick, &err));
    CHECK_EQ_INT(pick.chosen_count, 2);
    for (int i = 0; i < pick.chosen_count; ++i) CHECK_EQ_INT(pick.chosen[i].node, o.placements[pick.chosen[i].placement].anchor - 1);
    nfs2_pick_free(&pick);
    nfs2_objects_free(&o);
}

/* a tree standing behind a roofed stretch's walls is drawn before them: the race paints whole models, the farthest node first, and the walls' model
 * stands at its far end, so the tree takes a node past it */
static void test_behind_a_roof(void)
{
    Nfs3Texture texture = { .bitmap = 3, .uv = { 0, 0, 1, 0, 1, 1, 0, 1 } };
    Nfs3Quad quads[4] = {0};
    for (int i = 0; i < 4; ++i) quad(&quads[i], -4, 6, 8 * i, 8, 0, 8);   /* a roof over nodes 1 to 5 */
    static const uint8_t TAKEN[4] = {0};
    static double road[120][3];
    for (int i = 0; i < 120; ++i) road[i][2] = 6.0 * i;
    const Nfs3Frd frd = { .quads = quads, .quad_count = 4, .textures = &texture, .texture_count = 1 };

    Nfs2Objects o = { calloc(1, sizeof(Nfs2Shape)), calloc(3, sizeof(Nfs2Placement)), 1, 3 };
    o.placements[0] = (Nfs2Placement){ { 14, 0, 6 }, 0, 0, 0 };     /* beside the roof */
    o.placements[1] = (Nfs2Placement){ { 2, 0, 6 }, 0, 0, 0 };      /* under it */
    o.placements[2] = (Nfs2Placement){ { 14, 0, 300 }, 0, 0, 0 };   /* far up the road */
    ExchangeError err = {{0}};
    CHECK(nfs3_objects_faces(&frd, TAKEN, (const double (*)[3])road, 120, &o, &err));
    CHECK_EQ_INT(o.placement_count, 4);
    if (o.placement_count == 4) {
        CHECK_EQ_INT(o.placements[0].anchor, o.placements[3].anchor + 1);
        CHECK_EQ_INT(o.placements[1].anchor, 0);
        CHECK_EQ_INT(o.placements[2].anchor, 0);
    }
    nfs2_objects_free(&o);

    /* a long roofed stretch is made of shorter models, so a tree is not placed out of its own node's reach (100 m) */
    quad(&quads[2], -4, 6, 160, 8, 0, 8);
    quad(&quads[3], -4, 6, 168, 8, 0, 8);
    Nfs2Objects q = {0};
    CHECK(nfs3_objects_faces(&frd, TAKEN, (const double (*)[3])road, 120, &q, &err));
    CHECK_EQ_INT(q.placement_count, 2);
    nfs2_objects_free(&q);
}

/* a High Stakes track's faces carry no table of pictures, and only those seen from below are missing from its ground: the lamps of an overhang. A raised
 * bank, seen from above, and a wall out to the side are not taken. */
static void test_ceilings(void)
{
    Nfs3Quad quads[6] = {0};
    for (int i = 0; i < 2; ++i) {
        quad(&quads[i], -12, 8, 8 * i, 8, 0, 8);        /* seen from below, beside the road */
        quad(&quads[2 + i], 12, 8, 8 * i, -8, 0, 8);    /* the same height, seen from above */
        quad(&quads[4 + i], 20, 0, 8 * i, 0, 4, 8);     /* standing */
        quads[i].texture = 5;
    }
    static double road[120][3];
    for (int i = 0; i < 120; ++i) road[i][2] = 6.0 * i;
    const Nfs3Frd frd = { .quads = quads, .quad_count = 6 };

    Nfs2Objects o = {0};
    ExchangeError err = {{0}};
    CHECK(nfs3_objects_ceilings(&frd, 6, (const double (*)[3])road, 120, &o, &err));
    CHECK_EQ_INT(o.shape_count, 1);
    if (o.shape_count == 1) {
        CHECK_EQ_INT(o.shapes[0].polygon_count, 2);
        CHECK_EQ_INT(o.shapes[0].polygons[0].texture, 5);
    }
    nfs2_objects_free(&o);
}

/* High Stakes' objects have no table of pictures: a polygon's texture is its picture times four plus the turn, and the disc goes round a face the way
 * that reads from its front, as NFS II does (top right first). The other way round, the signs read mirrored */
static void test_numbered_pictures(void)
{
    float square[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 1, 2, 0 }, { -1, 2, 0 } };
    Nfs3Polygon faces[2] = { { { 0, 1, 2, 3 }, 4 * 5 }, { { 0, 1, 2, 3 }, 4 * 5 + 1 } };
    Nfs3Object object = { { 1, 2, 3 }, square, faces, 4, 2 };
    const Nfs3Frd frd = { .objects = &object, .object_count = 1 };
    Nfs2Objects o;
    ExchangeError err = {{0}};
    CHECK(nfs3_objects_numbered(&frd, 6, &o, &err));
    if (o.shape_count == 1 && o.shapes[0].polygon_count == 2) {
        const Nfs2Polygon *p = o.shapes[0].polygons;
        CHECK(p[0].texture == 5 && p[0].back == 5);
        CHECK(p[0].corners == NFS2_CORNERS(1, 0, 3, 2));
        CHECK(p[1].corners == NFS2_CORNERS(2, 1, 0, 3));
    } else {
        CHECK(!"one shape of two faces");
    }
    nfs2_objects_free(&o);
}

int main(void)
{
    test_numbered_pictures();
    test_ceilings();
    test_faces();
    test_behind_a_roof();
    float square[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 1, 2, 0 }, { -1, 2, 0 } };
    Nfs3Polygon faces[3] = { { { 0, 1, 2, 3 }, 1 },
                             { { 0, 1, 1, 0 }, 1 },     /* two corners: nothing to draw */
                             { { 0, 1, 2, 2 }, 2 } };   /* a triangle; its texture is a lane mark's */
    Nfs3Texture textures[3] = { { .bitmap = 7 }, { .bitmap = 7 }, { .lane = 1, .bitmap = 7 } };
    /* the .FRD says where on the picture each vertex is: u to the right, v down */
    static const float UV[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    for (int i = 0; i < 3; ++i) memcpy(textures[i].uv, UV, sizeof UV);
    /* more vertices than a byte numbers */
    static float many[300][3];
    for (int i = 0; i < 300; ++i) many[i][0] = (float)i;
    Nfs3Polygon far_face = { { 0, 298, 299, 1 }, 0 };
    Nfs3Object objects[2] = { { { 10, 20, 30 }, square, faces, 4, 3 }, { { 1, 2, 3 }, many, &far_face, 300, 1 } };
    const Nfs3Frd frd = { .textures = textures, .texture_count = 3, .objects = objects, .object_count = 2 };

    Nfs2Objects o;
    ExchangeError err = {{0}};
    CHECK(nfs3_objects(&frd, &o, &err));
    CHECK(o.shape_count == 2 && o.placement_count == 2);
    if (o.shape_count == 2 && o.placement_count == 2) {
        CHECK(o.placements[0].shape == 0 && o.placements[0].position[0] == 10 && o.placements[0].position[1] == 20 && o.placements[0].position[2] == 30);
        CHECK(o.placements[1].shape == 1 && o.placements[1].position[2] == 3);
        const Nfs2Shape *s = &o.shapes[0];
        CHECK(s->vertex_count == 4 && s->vertices[2][1] == 2);
        CHECK(s->polygon_count == 2);
        /* one picture, one number: the first texture that shows it; a lane mark's is not the track's */
        CHECK(s->polygons[0].texture == 0 && s->polygons[0].vertex[3] == 3);
        /* seen from both sides: a house's long wall, a covered bridge from inside */
        CHECK(s->polygons[0].back == s->polygons[0].texture && s->polygons[1].back == s->polygons[1].texture);
        CHECK(o.shapes[1].polygons[0].back == o.shapes[1].polygons[0].texture);
        CHECK(s->polygons[1].texture == 2);
        CHECK(s->polygons[0].corners == NFS2_CORNERS(0, 1, 2, 3));
        CHECK(o.shapes[1].vertex_count == 300 && o.shapes[1].polygons[0].vertex[2] == 299);
    }
    nfs2_objects_free(&o);
    return TEST_REPORT();
}
