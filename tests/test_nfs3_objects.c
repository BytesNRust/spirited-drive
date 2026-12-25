/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Need for Speed III track's objects as the shapes and placements a stage is dressed with (formats/nfs3_objects.h). */
#include "formats/nfs3_objects.h"

#include "test.h"

#include <string.h>

int main(void)
{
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
        /* a structure (a covered bridge, a house) is seen from inside too; a sheet of far scenery only from the road */
        CHECK(s->polygons[0].back == s->polygons[0].texture && s->polygons[1].back == s->polygons[1].texture);
        CHECK(o.shapes[1].polygons[0].back == NFS2_NO_BACK);
        CHECK(s->polygons[1].texture == 2);
        CHECK(s->polygons[0].corners == NFS2_CORNERS(0, 1, 2, 3));
        CHECK(o.shapes[1].vertex_count == 300 && o.shapes[1].polygons[0].vertex[2] == 299);
    }
    nfs2_objects_free(&o);
    return TEST_REPORT();
}
