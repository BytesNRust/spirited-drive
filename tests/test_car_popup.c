/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pop-up headlights drawn on a car that has none (core/formats/car_popup.h): the line that says which faces are the lid, and the mesh it makes of them. */
#include "formats/car_popup.h"
#include "raster/object3d.h"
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

static void a_box_and_a_lamp_follow_the_faces(void)
{
    CarPopup p;
    CHECK(car_popup_parse("30,0;4;20-80,40-90", &p));
    CHECK(p.has_box && p.box[0] == 20 && p.box[1] == 80 && p.box[2] == 40 && p.box[3] == 90 && p.lamp_name[0] == '\0');
    CHECK(car_popup_parse("30,0;4;20-80,40-90;frnt,41,20,51,22", &p));
    CHECK(strcmp(p.lamp_name, "frnt") == 0 && p.lamp[0] == 41 && p.lamp[3] == 22);
    char text[CAR_POPUP_TEXT_MAX];
    CHECK(car_popup_format(&p, text, sizeof text));
    CHECK(strcmp(text, "30,0;4;20-80,40-90;frnt,41,20,51,22") == 0);
    static const char *const bad[] = { "30,0;4;", "30,0;4;80-20,40-90", "30,0;4;20-101,40-90", "30,0;4;20-80", "30,0;4;20-80,40-90;", "30,0;4;20-80,40-90;frnt,1,2,3",
                                       "30,0;4;20-80,40-90;toolong,1,2,3,4" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(!car_popup_parse(bad[i], &p));
}

/* the y of the normal (v1 - v0) x (v2 - v0) of polygon `i`, lids `up`, and its x and z */
static void normal(const MeshDesc *m, uint32_t i, int up, double n[3])
{
    const MeshDescPolygon *q = &m->polygons[i];
    const MeshVertex a = at(m, q->vertex[0], up), b = at(m, q->vertex[1], up), c = at(m, q->vertex[2], up);
    const double u[3] = { b.x - a.x, b.y - a.y, b.z - a.z }, w[3] = { c.x - a.x, c.y - a.y, c.z - a.z };
    n[0] = u[1] * w[2] - u[2] * w[1], n[1] = u[2] * w[0] - u[0] * w[2], n[2] = u[0] * w[1] - u[1] * w[0];
}

/* a box cut in face 0: the face stays as it is, and a lid, the dark floor, a front with the lamp and two sides grow out of the box's rear edge */
static void a_box_is_cut_into_its_own_lid(void)
{
    MeshDesc m = bonnet();
    memcpy(m.textures[2].name, "frnt", 4);
    CarPopup p;
    CHECK(car_popup_parse("30,0;0;20-80,40-90;frnt,41,20,51,22", &p));
    ExchangeError err = { { 0 } };
    CHECK(car_popup_apply(&m, &p, 5, 7, 9, &err));
    CHECK_EQ_INT(m.polygon_count, 6);   /* a closed pod: nothing under it is ever seen */
    CHECK_EQ_INT(m.polygons[0].texture, 3);
    CHECK(m.polygons[0].vertex[0] == 0 && m.polygons[0].vertex[2] == 4);
    double up_side[3];
    normal(&m, 0, 0, up_side);
    int top = 0, front = 0, sides = 0;
    for (uint32_t i = 2; i < m.polygon_count; i++) {
        const MeshDescPolygon *q = &m.polygons[i];
        const int n = q->flags & 7;
        CHECK_EQ_INT(q->unknown_3, 1);   /* drawn right after face 0, which it stands on */
        int ymax = 0, ymin = 100000, zmin = 100000, zmax = 0, xmin = 100000, xmax = 0;
        for (int k = 0; k < n; k++) {
            const MeshVertex rest = at(&m, q->vertex[k], 0), up = at(&m, q->vertex[k], 1);
            CHECK_EQ_INT(rest.z, 400);   /* nothing to see with the lids down */
            CHECK(rest.y == 100 && rest.x >= 100 && rest.x <= 400);
            ymin = up.y < ymin ? up.y : ymin, ymax = up.y > ymax ? up.y : ymax;
            zmin = up.z < zmin ? up.z : zmin, zmax = up.z > zmax ? up.z : zmax;
            xmin = up.x < xmin ? up.x : xmin, xmax = up.x > xmax ? up.x : xmax;
        }
        double nm[3], out[3] = { 0, 0, 0 };
        normal(&m, i, 1, nm);
        if (n == 3) sides++, out[0] = xmin == 100 ? -1 : 1;
        else if (zmin == 400) {
            top++, out[1] = 1;
            CHECK(ymax == 350 && zmax == 833);
            CHECK_EQ_INT(q->texture, 3);
        } else {
            front++, out[2] = 1;
            CHECK(ymax == 350 && ymin <= 101);
            CHECK_EQ_INT(q->texture, 2);
            CHECK(m.uvs[q->uv[0]].u >= 41 && m.uvs[q->uv[0]].u <= 51 && m.uvs[q->uv[2]].v >= 20 && m.uvs[q->uv[2]].v <= 22);
        }
        /* the same side of its winding outwards as the face's up */
        CHECK((nm[0] * out[0] + nm[1] * out[1] + nm[2] * out[2]) * up_side[1] > 0);
    }
    CHECK(top == 1 && front == 1 && sides == 2);
    mesh_desc_free(&m);
}

/* the race sorts by the depth of a polygon's first two corners; a cut lid is drawn right after the face it stands on, wherever its own corners are */
static void a_cut_lid_is_drawn_after_its_face(void)
{
    MeshDesc m = bonnet();
    CarPopup p;
    CHECK(car_popup_parse("30,0;0;20-80,40-90", &p));
    ExchangeError err = { { 0 } };
    CHECK(car_popup_apply(&m, &p, -1, 0, 0, &err));
    uint8_t *bytes = NULL;
    size_t size = 0;
    CHECK(mesh_build(&m, &bytes, &size, &err));
    Mesh mesh;
    CHECK(mesh_open(&mesh, &(Chunk){ .kind = CHUNK_KIND_MESH, .data = bytes, .size = size }) == MESH_OK);
    Object3D obj;
    CHECK(object3d_create(&obj, &mesh));
    /* the eye ahead: the face's front edge (vertices 0 and 1) is the nearest thing of all */
    for (uint32_t v = 0; v < obj.vertex_count; v++) obj.camera[v][2] = 5000;
    obj.camera[0][2] = obj.camera[1][2] = 10;
    object3d_sort(&obj);
    uint32_t face = 0, last_of_lid = 0, first_of_lid = obj.order_count;
    for (uint32_t i = 0; i < obj.order_count; i++) {
        if (obj.order[i] == 0) face = i;
        if (obj.order[i] >= 2) last_of_lid = i, first_of_lid = i < first_of_lid ? i : first_of_lid;
    }
    CHECK(first_of_lid > face);
    CHECK_EQ_INT(last_of_lid, obj.order_count - 1);
    object3d_free(&obj);
    free(bytes);
    mesh_desc_free(&m);
}

/* the race's sort is not stable: with more polygons to order it would settle the car's own ties another way, and a car with its lids down would not look as before */
static void lids_leave_the_cars_own_order_alone(void)
{
    enum { BASE = 11, FAR = 6 };
    uint32_t order[2][BASE];
    for (int lids = 0; lids < 2; lids++) {
        MeshDesc m = bonnet();
        MeshDescPolygon *more = realloc(m.polygons, BASE * sizeof *more);
        CHECK(more != NULL);
        m.polygons = more;
        for (uint32_t i = m.polygon_count; i < BASE; i++) m.polygons[i] = m.polygons[i % 2];
        for (uint32_t i = 0; i < BASE; i++) m.polygons[i].unknown_3 = (uint8_t)(i % 3);   /* some of the CD's own cars have a top byte of their own */
        m.polygon_count = BASE;
        ExchangeError err = { { 0 } };
        CarPopup p;
        CHECK(car_popup_parse("30,0;0;20-80,40-90", &p));
        if (lids) CHECK(car_popup_apply(&m, &p, -1, 0, 0, &err));
        uint8_t *bytes = NULL;
        size_t size = 0;
        CHECK(mesh_build(&m, &bytes, &size, &err));
        Mesh mesh;
        CHECK(mesh_open(&mesh, &(Chunk){ .kind = CHUNK_KIND_MESH, .data = bytes, .size = size }) == MESH_OK);
        Object3D obj;
        CHECK(object3d_create(&obj, &mesh));
        for (uint32_t v = 0; v < obj.vertex_count; v++) obj.camera[v][2] = 1000;
        for (int k = 0; k < 2; k++) obj.camera[obj.polygons[1].vertex[k]][2] = FAR * 1000;
        object3d_sort(&obj);
        uint32_t n = 0;
        for (uint32_t i = 0; i < obj.order_count; i++)
            if (obj.order[i] < BASE && n < BASE) order[lids][n++] = obj.order[i];
        CHECK_EQ_INT(n, BASE);
        object3d_free(&obj);
        free(bytes);
        mesh_desc_free(&m);
    }
    for (int i = 0; i < BASE; i++) CHECK_EQ_INT(order[1][i], order[0][i]);
}

static void count_one(void *user, uint32_t rgb, const Object3DCorners *c)
{
    (void)rgb, (void)c;
    ++*(int *)user;
}

/* flat on the rear edge a cut lid's polygons have no area, and the rasterizer would draw each as a line across the car */
static void a_lid_that_is_down_draws_nothing(void)
{
    MeshDesc m = bonnet();
    m.polygons[0].unknown_1 = m.polygons[1].unknown_1 = 2;   /* drawn when the screen winding is not positive, as a car's faces are: no area passes */
    CarPopup p;
    CHECK(car_popup_parse("30,0;0;20-80,40-90", &p));
    ExchangeError err = { { 0 } };
    CHECK(car_popup_apply(&m, &p, -1, 0, 0, &err));
    uint8_t *bytes = NULL;
    size_t size = 0;
    CHECK(mesh_build(&m, &bytes, &size, &err));
    Mesh mesh;
    CHECK(mesh_open(&mesh, &(Chunk){ .kind = CHUNK_KIND_MESH, .data = bytes, .size = size }) == MESH_OK);
    Object3D obj;
    CHECK(object3d_create(&obj, &mesh));
    int drawn = 0;
    const Object3DSink sink = { .user = &drawn, .flat = count_one };
    object3d_draw(&obj, 0, &sink);   /* every corner projects to (0, 0): the two faces and no more */
    CHECK_EQ_INT(drawn, 2);
    object3d_free(&obj);
    free(bytes);
    mesh_desc_free(&m);
}

int main(void)
{
    a_line_is_angle_hinge_and_faces();
    what_is_not_a_line_is_refused();
    a_box_and_a_lamp_follow_the_faces();
    a_box_is_cut_into_its_own_lid();
    a_cut_lid_is_drawn_after_its_face();
    lids_leave_the_cars_own_order_alone();
    a_lid_that_is_down_draws_nothing();
    a_file_has_a_popup_line();
    the_marked_face_becomes_a_lid();
    two_lids_share_no_wall_and_the_hinge_moves();
    a_car_it_cannot_be_done_to_is_left_as_it_was();
    return TEST_REPORT();
}
