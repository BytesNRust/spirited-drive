/* A scenery object made from an OBJ and its pictures (formats/track_object.h): the "wwww" pair's mesh as the CD's objects are laid
 * out (metres to 1/16 m, z mirrored, one NON-SORT group, texels from the top) and its bank, and the refusals. */
#include "formats/chunk.h"
#include "formats/mesh_build.h"
#include "formats/shpi_build.h"
#include "formats/track_object.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WALL_W = 8, WALL_H = 4, LEAF = 4, BIG = 257 };

static const char MTL[] = "newmtl wall\nmap_Kd wall.png\nnewmtl unused\nmap_Kd unused.png\nnewmtl leaf\nmap_Kd leaf.png\nnewmtl bare\n";

/* a quad, a triangle and a five-cornered face */
static const char SHED[] = "mtllib m.mtl\nv -1 0 0.5\nv 1 0 0.5\nv 1 2 0.5\nv -1 2 0.5\nv 0 3 0.5\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvt 0.5 1\n"
                           "usemtl wall\nf 1/1 2/2 3/3 4/4\nusemtl leaf\nf 4/4 3/3 5/5\nf 1/1 2/2 3/3 5/5 4/4\n";

static uint8_t wall[WALL_W * WALL_H * 4], leaf[LEAF * LEAF * 4], big[BIG * 4];

/* the pictures of the materials wall, unused, leaf, bare */
static const FamPicture PICTURES[4] = { { WALL_W, WALL_H, wall }, { 0, 0, NULL }, { LEAF, LEAF, leaf }, { 0, 0, NULL } };

static void paint(uint8_t *rgba, size_t n, uint8_t r, uint8_t g, uint8_t b)
{
    for (size_t i = 0; i < n; i++) rgba[4 * i] = r, rgba[4 * i + 1] = g, rgba[4 * i + 2] = b, rgba[4 * i + 3] = 255;
}

static int read_model(const char *obj, size_t len, ObjModel *m)
{
    ExchangeError err = { { 0 } };
    const int ok = obj_read((const uint8_t *)obj, len, (const uint8_t *)MTL, sizeof MTL - 1, m, &err);
    if (!ok) fprintf(stderr, "%s\n", err.message);
    return ok;
}

static void check_mesh(const Chunk *chunk)
{
    Mesh mesh;
    MeshDesc d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK(mesh_open(&mesh, chunk) == MESH_OK && mesh_describe(&mesh, &d, &err));
    CHECK_EQ_INT(d.unknown_08, 700);
    CHECK_EQ_INT(d.vertex_count, 5);
    CHECK_EQ_INT(d.real_vertices, 5);
    CHECK(d.vertices[0].x == -16 && d.vertices[0].y == 0 && d.vertices[0].z == -8);
    CHECK(d.vertices[4].x == 0 && d.vertices[4].y == 48 && d.vertices[4].z == -8);
    CHECK_EQ_INT(d.polygon_count, 5);   /* the five corners fanned into three */
    const MeshDescPolygon *q = &d.polygons[0], *t = &d.polygons[1];
    CHECK_EQ_INT(q->flags, 0x84);
    CHECK_EQ_INT(q->unknown_1, 0x10);   /* its own uvs, one side */
    CHECK_EQ_INT(q->unknown_3, 2);
    CHECK_EQ_INT(q->texture, 0);
    CHECK(q->vertex[0] == 0 && q->vertex[1] == 1 && q->vertex[2] == 2 && q->vertex[3] == 3);
    CHECK(d.uvs[q->uv[0]].u == 0 && d.uvs[q->uv[0]].v == WALL_H);   /* texels, counted from the top */
    CHECK(d.uvs[q->uv[2]].u == WALL_W && d.uvs[q->uv[2]].v == 0);
    CHECK_EQ_INT(t->flags, 0x8b);       /* a triangle of a picture with gaps */
    CHECK_EQ_INT(t->texture, 1);
    CHECK_EQ_INT(d.texture_count, 2);   /* the materials the faces use */
    CHECK(memcmp(d.textures[0].name, "o000", 4) == 0 && memcmp(d.textures[1].name, "o001", 4) == 0);
    CHECK_EQ_INT(d.group_count, 1);
    CHECK(d.group_count == 1 && memcmp(d.groups[0].name, "NON-SORT", 9) == 0 && d.groups[0].count == 5);
    CHECK_EQ_INT(d.part_count + d.point_count + d.label_count, 0);
    mesh_desc_free(&d);
}

static void check_bank(const Chunk *chunk)
{
    ShpiDescEntry e[4];
    size_t n = 0;
    ExchangeError err = { { 0 } };
    CHECK(shpi_describe(chunk->data, chunk->size, e, 4, &n, &err));
    CHECK_EQ_INT(n, 3);
    if (n != 3) return;
    CHECK(memcmp(e[0].name, "!PAL", 4) == 0 && e[0].type == 0x22 && e[0].width == 256 && e[0].height == 3);
    CHECK(memcmp(e[1].name, "o000", 4) == 0 && e[1].type == 0x7b && e[1].width == WALL_W && e[1].height == WALL_H);
    CHECK(memcmp(e[2].name, "o001", 4) == 0 && e[2].width == LEAF && e[2].height == LEAF);
    const uint8_t *c = e[0].data + 3 * e[1].data[0];
    CHECK(c[0] == 200 >> 2 && c[1] == 40 >> 2 && c[2] == 40 >> 2);
    CHECK(e[2].data[0] == FAM_TRANSPARENT && e[2].data[1] != FAM_TRANSPARENT);
}

static void test_build(void)
{
    ObjModel m;
    CHECK(read_model(SHED, sizeof SHED - 1, &m));
    ExchangeError err = { { 0 } };
    uint8_t *pair = NULL;
    size_t len = 0;
    CHECK_EQ_INT(track_object_build(&m, PICTURES, &pair, &len, &err), 1);
    Chunk table, mesh, bank;
    const int open = pair != NULL && chunk_open(&table, pair, len) == CHUNK_OK && table.count == 2 &&
                     chunk_child(&table, 0, &mesh) == CHUNK_OK && chunk_child(&table, 1, &bank) == CHUNK_OK;
    CHECK(open);
    if (open) check_mesh(&mesh), check_bank(&bank);
    free(pair), obj_free(&m);
}

/* `obj` is refused with `word` in the message */
static void refused(const char *obj, size_t len, const FamPicture *pictures, const char *word)
{
    ObjModel m;
    CHECK(read_model(obj, len, &m));
    ExchangeError err = { { 0 } };
    uint8_t *pair = NULL;
    size_t pair_len = 0;
    CHECK_EQ_INT(track_object_build(&m, pictures, &pair, &pair_len, &err), 0);
    CHECK(pair == NULL);
    if (strstr(err.message, word) == NULL) fprintf(stderr, "'%s' not in '%s'\n", word, err.message);
    CHECK(strstr(err.message, word) != NULL);
    obj_free(&m);
}

static void test_refusals(void)
{
#define REFUSED(text, word) refused(text, sizeof text - 1, PICTURES, word)
    REFUSED("v 0 0 0\n", "no face");
    REFUSED("v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl wall\nf 1 2 3\n", "texture coordinates");
    REFUSED("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nf 1/1 2/1 3/1\n", "picture");
    REFUSED("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nusemtl bare\nf 1/1 2/1 3/1\n", "picture");
    REFUSED("v 201 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nusemtl wall\nf 1/1 2/1 3/1\n", "200 m");

    const FamPicture wide[4] = { { BIG, 1, big }, { 0, 0, NULL }, { 0, 0, NULL }, { 0, 0, NULL } };
    static const char one[] = "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nusemtl wall\nf 1/1 2/1 3/1\n";
    refused(one, sizeof one - 1, wide, "256");

    static char many[64 + 1001 * 16];
    size_t at = (size_t)snprintf(many, sizeof many, "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nusemtl wall\n");
    for (int i = 0; i < 1001; i++) at += (size_t)snprintf(many + at, sizeof many - at, "f 1/1 2/1 3/1\n");
    refused(many, at, PICTURES, "1000");
}

int main(void)
{
    paint(wall, WALL_W * WALL_H, 200, 40, 40);
    paint(leaf, LEAF * LEAF, 40, 160, 40);
    leaf[3] = 0;
    paint(big, BIG, 1, 2, 3);
    test_build();
    test_refusals();
    return TEST_REPORT();
}
