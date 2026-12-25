/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Need for Speed III track's objects as the shapes and placements a stage is dressed with (formats/nfs3_objects.h). */
#include "formats/nfs3_objects.h"

#include "test.h"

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
    Nfs3Quad quads[9] = {0};
    quad(&quads[0], -4, 0, 0, 8, 0, 8);      /* the road */
    quad(&quads[1], -4, 6, 0, 8, 0, 8);      /* a roof, two faces */
    quad(&quads[2], -4, 6, 8, 8, 0, 8);
    quad(&quads[3], 20, 0, 0, 0, 5, 8);      /* a cornfield's edge, two faces */
    quad(&quads[4], 20, 0, 8, 0, 5, 8);
    quad(&quads[5], 24, 0, 0, 0, 18, 8);     /* a forest's wall */
    quad(&quads[6], 5, 0, 0, 0, 3, 8);       /* by the verge: the fence's or the ground's business */
    quad(&quads[7], 20, 0, 16, 0, 5, 8);     /* the dressing took it */
    quad(&quads[8], 20, 0, 96, 0, 5, 8);     /* alone: a flat picture would turn to face the road */
    static const uint8_t TAKEN[9] = { [7] = 1 };
    static const double ROAD[5][3] = { { 0, 0, 0 }, { 0, 0, 6 }, { 0, 0, 12 }, { 0, 0, 18 }, { 0, 0, 24 } };
    const Nfs3Frd frd = { .quads = quads, .quad_count = 9, .textures = &texture, .texture_count = 1 };

    Nfs2Objects o = {0};
    ExchangeError err = {{0}};
    CHECK(nfs3_objects_faces(&frd, TAKEN, ROAD, 5, &o, &err));
    CHECK(o.shape_count == 2 && o.placement_count == 2);
    int roofs = 0, rows = 0;
    for (int i = 0; i < o.placement_count; ++i) {
        const Nfs2Placement *at = &o.placements[i];
        const Nfs2Shape *s = &o.shapes[at->shape];
        CHECK(s->polygon_count == 2 && s->vertex_count == 8 && s->polygons[0].back == s->polygons[0].texture);
        const double x = at->position[0] + s->vertices[0][0], y = at->position[1] + s->vertices[0][1];
        roofs += y == 6;
        rows += x == 20;
    }
    CHECK(roofs == 1 && rows == 1);
    nfs2_objects_free(&o);
}

int main(void)
{
    test_faces();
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
