/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pop-up headlights drawn on a car that has none (core/formats/car_popup.h): the line that says which faces are the lid, and the mesh it makes of them. */
#include "formats/car_popup.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void a_line_is_angle_hinge_and_faces(void)
{
    CarPopup p;
    CHECK(car_popup_parse("30,0;4", &p));
    CHECK_EQ_INT(p.angle, 30);
    CHECK_EQ_INT(p.hinge, 0);
    CHECK_EQ_INT(p.count, 1);
    CHECK_EQ_INT(p.face[0], 4);
    CHECK(car_popup_parse(" 45 , 100 ; 7,2-4 , 9", &p));
    CHECK_EQ_INT(p.count, 5);
    CHECK_EQ_INT(p.face[1], 2);
    CHECK_EQ_INT(p.face[3], 4);
    char text[CAR_POPUP_TEXT_MAX];
    CHECK(car_popup_format(&p, text, sizeof text));
    CHECK(strcmp(text, "45,100;7,2-4,9") == 0);
}

static void what_is_not_a_line_is_refused(void)
{
    static const char *const bad[] = { "", "30", "30,0", "30,0;", "4,0;1", "61,0;1", "30,-1;1", "30,101;1", "30,0;1,1", "30,0;3-2", "30,0;1,", "30,0;a", "30,0;5000", "30,0;0-64" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CarPopup p = { .count = 7 };
        CHECK(!car_popup_parse(bad[i], &p));
        CHECK_EQ_INT(p.count, 7);
    }
}

static void a_file_has_a_popup_line(void)
{
    static const char TEXT[] = "# the lids\r\n popup = 30,0;4\r\n";
    CarPopup p;
    CHECK(car_popup_file(TEXT, sizeof TEXT - 1, &p));
    CHECK_EQ_INT(p.face[0], 4);
    CHECK(!car_popup_file("pipes=1", 7, &p));
}

/* a flat bonnet of two squares side by side at y 100, from z 0 (rear) to z 1000 (front): polygon 0 the left, 1 the right */
static MeshDesc bonnet(void)
{
    static const MeshVertex V[6] = { { 0, 100, 0 }, { 500, 100, 0 }, { 1000, 100, 0 }, { 0, 100, 1000 }, { 500, 100, 1000 }, { 1000, 100, 1000 } };
    MeshDesc m = { 0 };
    m.vertex_count = m.real_vertices = 6, m.uv_count = 4, m.polygon_count = 2, m.group_count = 1;
    m.vertices = malloc(sizeof V), m.uvs = calloc(4, sizeof *m.uvs), m.polygons = calloc(2, sizeof *m.polygons), m.groups = calloc(1, sizeof *m.groups);
    memcpy(m.vertices, V, sizeof V);
    m.texture_count = 6, m.textures = calloc(6, sizeof *m.textures);   /* 3 the paint, 5 the dark one */
    m.polygons[0] = (MeshDescPolygon){ .flags = 0x84, .texture = 3, .has_uv = 1, .vertex = { 0, 1, 4, 3 }, .uv = { 0, 1, 2, 3 } };
    m.polygons[1] = (MeshDescPolygon){ .flags = 0x84, .texture = 3, .has_uv = 1, .vertex = { 1, 2, 5, 4 }, .uv = { 0, 1, 2, 3 } };
    memcpy(m.groups[0].name, "surface", 8);
    m.groups[0].count = 2, m.groups[0].polygons = malloc(2 * sizeof(uint32_t));
    m.groups[0].polygons[0] = 0, m.groups[0].polygons[1] = 1;
    return m;
}

/* vertex `v` of the part with the lids `up` */
static MeshVertex at(const MeshDesc *m, uint32_t v, int up)
{
    MeshVertex p = m->vertices[v];
    const MeshDescPart *part = &m->parts[0];
    for (uint32_t k = 0; up && k < part->count; k++)
        if (part->vertices[k] == v) {
            const MeshVertex o = m->vertices[part->first_offset_vertex + k];
            p.x += o.x, p.y += o.y, p.z += o.z;
        }
    return p;
}

static int same(MeshVertex a, int x, int y, int z) { return a.x == x && a.y == y && a.z == z; }

static void the_marked_face_becomes_a_lid(void)
{
    MeshDesc m = bonnet();
    const CarPopup p = { .angle = 30, .hinge = 0, .count = 1, .face = { 0 } };
    ExchangeError err = { { 0 } };
    CHECK(car_popup_apply(&m, &p, 5, 7, 9, &err));
    CHECK_EQ_INT(m.part_count, 1);
    CHECK(strcmp(m.parts[0].name, "popup") == 0);
    CHECK_EQ_INT(m.real_vertices, 6);

    /* the lid: closed it is where the face was, raised its front edge is up and its rear edge stays */
    const MeshDescPolygon *lid = &m.polygons[0];
    CHECK_EQ_INT(lid->texture, 3);
    CHECK(same(at(&m, lid->vertex[0], 0), 0, 100, 0) && same(at(&m, lid->vertex[2], 0), 500, 100, 1000));
    CHECK(same(at(&m, lid->vertex[0], 1), 0, 100, 0));
    CHECK(same(at(&m, lid->vertex[2], 1), 500, 600, 866));

    /* the hole under it: a dark face that is nothing while the lid is closed */
    const MeshDescPolygon *hole = &m.polygons[2];
    CHECK_EQ_INT(hole->texture, 5);
    CHECK_EQ_INT(m.uvs[hole->uv[0]].u, 7);
    CHECK_EQ_INT(m.uvs[hole->uv[2]].v, 9);
    for (int k = 0; k < 4; k++) CHECK_EQ_INT(at(&m, hole->vertex[k], 0).z, 0);
    CHECK(same(at(&m, hole->vertex[2], 1), 500, 100, 1000));

    /* walls on the three edges that leave the hinge: front and both sides */
    CHECK_EQ_INT(m.polygon_count, 6);
    for (uint32_t i = 3; i < 6; i++) {
        const MeshDescPolygon *w = &m.polygons[i];
        CHECK(same(at(&m, w->vertex[0], 0), at(&m, w->vertex[3], 0).x, at(&m, w->vertex[3], 0).y, at(&m, w->vertex[3], 0).z));
        CHECK(same(at(&m, w->vertex[1], 0), at(&m, w->vertex[2], 0).x, at(&m, w->vertex[2], 0).y, at(&m, w->vertex[2], 0).z));
    }
    CHECK_EQ_INT(m.groups[0].count, 6);

    uint8_t *bytes = NULL;
    size_t len = 0;
    CHECK(mesh_build(&m, &bytes, &len, &err));
    free(bytes);
    mesh_desc_free(&m);
}

static void two_lids_share_no_wall_and_the_hinge_moves(void)
{
    MeshDesc m = bonnet();
    const CarPopup p = { .angle = 30, .hinge = 50, .count = 2, .face = { 0, 1 } };
    ExchangeError err = { { 0 } };
    CHECK(car_popup_apply(&m, &p, -1, 0, 0, &err));
    CHECK_EQ_INT(m.polygon_count, 2 + 2 + 6);   /* two holes; six edges round the two, none between them */
    CHECK_EQ_INT(m.polygons[2].texture, 3);
    CHECK(same(at(&m, m.polygons[0].vertex[2], 1), 500, 350, 933));
    mesh_desc_free(&m);
}

static void a_car_it_cannot_be_done_to_is_left_as_it_was(void)
{
    MeshDesc m = bonnet();
    const CarPopup missing = { .angle = 30, .count = 1, .face = { 9 } }, lid = { .angle = 30, .count = 1, .face = { 0 } };
    ExchangeError err = { { 0 } };
    CHECK(!car_popup_apply(&m, &missing, -1, 0, 0, &err));
    CHECK_EQ_INT(m.polygon_count, 2);
    CHECK_EQ_INT(m.vertex_count, 6);
    CHECK_EQ_INT(m.part_count, 0);
    CHECK(car_popup_apply(&m, &lid, -1, 0, 0, &err));
    CHECK(!car_popup_apply(&m, &lid, -1, 0, 0, &err));   /* it has lids already */
    CHECK_EQ_INT(m.part_count, 1);
    mesh_desc_free(&m);
}

int main(void)
{
    a_line_is_angle_hinge_and_faces();
    what_is_not_a_line_is_refused();
    a_file_has_a_popup_line();
    the_marked_face_becomes_a_lid();
    two_lids_share_no_wall_and_the_hinge_moves();
    a_car_it_cannot_be_done_to_is_left_as_it_was();
    return TEST_REPORT();
}
