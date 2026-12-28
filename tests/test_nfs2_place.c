/* The objects of a Need for Speed II track made ready for a stage (formats/nfs2_place.h): a shape as a scenery object's pair, and whether one stands on the road. */
#include "formats/chunk.h"
#include "formats/mesh_build.h"
#include "formats/nfs2_place.h"
#include "formats/shpi_build.h"
#include "formats/track_scenery.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

enum { SIDE = 128 };

static uint8_t pixels[SIDE * SIDE * 4];

/* texture 5 is missing */
static int texture(void *context, unsigned index, FamPicture *out)
{
    (void)context;
    if (index == 5) return 0;
    *out = (FamPicture){ SIDE, SIDE, pixels };
    return 1;
}

/* a 4 x 2 m panel facing z, 3 m up to 5 m; the second polygon says the same corner twice (a triangle) */
static float panel[4][3] = { { -2, 5, 0 }, { 2, 5, 0 }, { 2, 3, 0 }, { -2, 3, 0 } };

static void open_pair(const uint8_t *pair, size_t len, MeshDesc *d, ShpiDescEntry *e, size_t cap, size_t *entries)
{
    Chunk table, mesh, bank;
    Mesh m;
    ExchangeError err = { { 0 } };
    CHECK(chunk_open(&table, pair, len) == CHUNK_OK && chunk_child(&table, 0, &mesh) == CHUNK_OK && chunk_child(&table, 1, &bank) == CHUNK_OK);
    CHECK(mesh_open(&m, &mesh) == MESH_OK && mesh_describe(&m, d, &err));
    CHECK(shpi_describe(bank.data, bank.size, e, cap, entries, &err));
}

static void test_a_shape_is_a_pair(void)
{
    Nfs2Polygon polygons[] = { { 1, 2, { 0, 1, 2, 3 }, 0 }, { 1, NFS2_NO_BACK, { 0, 1, 2, 2 }, 0 }, { 5, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    const Nfs2Shape shape = { panel, polygons, 4, 3 };
    uint8_t *pair = NULL;
    size_t len = 0;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_object_pair(&shape, texture, NULL, &pair, &len, &err), 1);
    if (pair == NULL) return;
    MeshDesc d = { 0 };
    ShpiDescEntry e[8];
    size_t entries = 0;
    open_pair(pair, len, &d, e, 8, &entries);
    CHECK_EQ_INT(d.polygon_count, 3);   /* a quad with a back is two faces, the triangle one, the one with no picture none */
    CHECK(d.polygon_count == 3 && (d.polygons[0].flags & 7) == 4 && (d.polygons[1].flags & 7) == 4 && (d.polygons[2].flags & 7) == 3);
    CHECK(d.polygon_count == 3 && d.polygons[1].vertex[0] == 3 && d.polygons[1].vertex[3] == 0);   /* the back runs the other way */
    /* seen from its front (the panel's +z side) the first corner is at the top right: the picture reads there, not mirrored; the back
     * reads from behind */
    for (int k = 0; d.polygon_count == 3 && k < 4; ++k) {
        static const int FRONT[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 } }, BACK[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
        const MeshUv front = d.uvs[d.polygons[0].uv[k]], back = d.uvs[d.polygons[1].uv[k]];
        CHECK(front.u == FRONT[k][0] * NFS2_OBJECT_PICTURE_SIDE && front.v == FRONT[k][1] * NFS2_OBJECT_PICTURE_SIDE);
        CHECK(back.u == BACK[k][0] * NFS2_OBJECT_PICTURE_SIDE && back.v == BACK[k][1] * NFS2_OBJECT_PICTURE_SIDE);
    }
    CHECK(d.vertex_count == 4 && d.vertices[0].x == -32 && d.vertices[0].y == 80 && d.vertices[0].z == 0);
    CHECK_EQ_INT(entries, 3);   /* the palette and the two textures */
    CHECK(entries == 3 && e[1].width == NFS2_OBJECT_PICTURE_SIDE && e[1].height == NFS2_OBJECT_PICTURE_SIDE);
    mesh_desc_free(&d);
    free(pair);

    /* a polygon that says its picture's corners (top left, top right, bottom right, bottom left) is drawn so */
    Nfs2Polygon told[] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, NFS2_CORNERS(0, 1, 2, 3) } };
    const Nfs2Shape signed_ = { panel, told, 4, 1 };
    CHECK_EQ_INT(nfs2_object_pair(&signed_, texture, NULL, &pair, &len, &err), 1);
    if (pair == NULL) return;
    d = (MeshDesc){ 0 };
    open_pair(pair, len, &d, e, 8, &entries);
    for (int k = 0; d.polygon_count == 1 && k < 4; ++k) {
        static const int TOLD[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
        const MeshUv at = d.uvs[d.polygons[0].uv[k]];
        CHECK(at.u == TOLD[k][0] * NFS2_OBJECT_PICTURE_SIDE && at.v == TOLD[k][1] * NFS2_OBJECT_PICTURE_SIDE);
    }
    mesh_desc_free(&d);
    free(pair);

    /* with the same picture behind, each vertex keeps its corner of it on both sides: a wall, not a mirrored one */
    Nfs2Polygon both[] = { { 1, 1, { 0, 1, 2, 3 }, NFS2_CORNERS(1, 0, 3, 2) } };
    const Nfs2Shape wall = { panel, both, 4, 1 };
    CHECK_EQ_INT(nfs2_object_pair(&wall, texture, NULL, &pair, &len, &err), 1);
    if (pair == NULL) return;
    d = (MeshDesc){ 0 };
    open_pair(pair, len, &d, e, 8, &entries);
    CHECK_EQ_INT(d.polygon_count, 2);
    for (int k = 0; d.polygon_count == 2 && k < 4; ++k)
        for (int j = 0; j < 4; ++j)
            if (d.polygons[0].vertex[k] == d.polygons[1].vertex[j]) {
                const MeshUv front = d.uvs[d.polygons[0].uv[k]], back = d.uvs[d.polygons[1].uv[j]];
                CHECK(front.u == back.u && front.v == back.v);
            }
    mesh_desc_free(&d);
    free(pair);

    Nfs2Polygon bare[] = { { 5, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    const Nfs2Shape unseen = { panel, bare, 4, 1 };
    CHECK_EQ_INT(nfs2_object_pair(&unseen, texture, NULL, &pair, &len, &err), 0);
    CHECK(pair == NULL);
}

/* a tree's leaves hang over the road; only its trunk stands on the ground */
static void test_a_tree_is_on_the_road_only_by_its_trunk(void)
{
    Nfs2Node road[20];
    for (int i = 0; i < 20; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 7, 7 };
    static float crown[8][3] = { { -6, 0, 0 }, { 6, 0, 0 }, { 6, 9, 0 }, { -6, 9, 0 }, { 0, 0, -6 }, { 0, 0, 6 }, { 0, 9, 6 }, { 0, 9, -6 } };
    static Nfs2Polygon leaves[2] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 }, { 1, NFS2_NO_BACK, { 4, 5, 6, 7 }, 0 } };
    const Nfs2Shape tree = { crown, leaves, 8, 2 };
    const double beside[3] = { 10, 0, 50 }, middle[3] = { 2, 0, 50 };
    CHECK_EQ_INT(nfs2_on_road(&tree, beside, road, 20, NFS2_UNDER_M), 0);
    CHECK_EQ_INT(nfs2_on_road(&tree, middle, road, 20, NFS2_UNDER_M), 1);
}

/* half a tree and its mirror make the tree, the trunk in the middle */
static void test_a_half_tree_is_doubled(void)
{
    static const uint8_t half[2 * 4] = { 10, 0, 0, 255, 20, 0, 0, 255 };
    FamPicture p = { 2, 1, half };
    uint8_t *owned = NULL;
    CHECK(nfs2_twin(&p, 1, &owned));   /* the trunk at its right edge */
    CHECK(p.width == 4 && p.height == 1 && p.rgba == owned);
    if (p.width == 4) CHECK(p.rgba[0] == 10 && p.rgba[4] == 20 && p.rgba[8] == 20 && p.rgba[12] == 10);
    CHECK(nfs2_twin(&p, 0, &owned));   /* at its left edge: the mirror goes first */
    CHECK(p.width == 8);
    if (p.width == 8) CHECK(p.rgba[0] == 10 && p.rgba[4] == 20 && p.rgba[12] == 10 && p.rgba[16] == 10 && p.rgba[20] == 20);
    free(owned);
}

static void test_the_road_is_left_clear(void)
{
    /* a road along z, 7 m each side */
    Nfs2Node road[20];
    for (int i = 0; i < 20; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 7, 7 };
    Nfs2Polygon one[] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static float kerb[4][3] = { { -2, 1, 0 }, { 2, 1, 0 }, { 2, 0, 0 }, { -2, 0, 0 } };
    static float arch[4][3] = { { -12, 8, 0 }, { 12, 8, 0 }, { 12, 6, 0 }, { -12, 6, 0 } };
    static float gate[4][3] = { { -12, 3, 0 }, { 12, 3, 0 }, { 12, 0, 0 }, { -12, 0, 0 } };
    const Nfs2Shape low = { kerb, one, 4, 1 }, over = { arch, one, 4, 1 }, across = { gate, one, 4, 1 };
    const double beside[3] = { 10, 0, 50 }, middle[3] = { 0, 0, 50 }, edge[3] = { -8, 0, 50 };
    CHECK_EQ_INT(nfs2_on_road(&low, beside, road, 20, NFS2_UNDER_M), 0);
    CHECK_EQ_INT(nfs2_on_road(&low, middle, road, 20, NFS2_UNDER_M), 1);
    CHECK_EQ_INT(nfs2_on_road(&low, edge, road, 20, NFS2_UNDER_M), 1);    /* it reaches a metre in */
    CHECK_EQ_INT(nfs2_on_road(&over, middle, road, 20, NFS2_UNDER_M), 0); /* high enough to drive under */
    CHECK_EQ_INT(nfs2_on_road(&across, middle, road, 20, NFS2_UNDER_M), 1);   /* no corner on the road, the face across it */
}

/* what of a disc's objects stays beside the road. A cliff is many faces in one shape: a foot over the edge must not take the whole cliff with it */
static void test_what_stays_beside_the_road(void)
{
    Nfs2Node road[20];
    for (int i = 0; i < 20; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 7, 7 };
    float v[8 * 4][3];
    Nfs2Polygon faces[8];
    const Nfs2Shape wall = { v, faces, 32, 8 };
    for (int i = 0; i < 8; ++i) {   /* 5 m faces along the road, 9 m to its right */
        for (int k = 0; k < 4; ++k) v[4 * i + k][0] = 9, v[4 * i + k][1] = k < 2 ? 4.0f : 0.0f, v[4 * i + k][2] = 5.0f * (i + (k == 1 || k == 2));
        const uint16_t at = (uint16_t)(4 * i);
        faces[i] = (Nfs2Polygon){ 10, NFS2_NO_BACK, { at, (uint16_t)(at + 1), (uint16_t)(at + 2), (uint16_t)(at + 3) }, 0 };
    }
    const double beside[3] = { 0, 0, 50 }, middle[3] = { -9, 0, 50 };
    CHECK_EQ_INT(nfs2_stays(&wall, 0, beside, road, 20, 0, NFS2_UNDER_M, 0), 1);
    CHECK_EQ_INT(nfs2_stays(&wall, 0, middle, road, 20, 0, NFS2_UNDER_M, 0), 0);
    for (int k = 0; k < 8; ++k) v[4 * 2 + k % 4][0] = v[4 * 3 + k % 4][0] = 6;   /* two faces of eight reach a metre in */
    CHECK_EQ_INT(nfs2_stays(&wall, 0, beside, road, 20, 0, NFS2_UNDER_M, 0), 0);   /* a thing with a part over the road goes */
    CHECK_EQ_INT(nfs2_stays(&wall, 0, beside, road, 20, 0, NFS2_UNDER_M, 1), 1);   /* a cliff stays, whole */
    for (int k = 0; k < 4; ++k) v[4 * 4 + k][0] = 6;                 /* three of eight: it stands in the road */
    CHECK_EQ_INT(nfs2_stays(&wall, 0, beside, road, 20, 0, NFS2_UNDER_M, 1), 0);
    CHECK_EQ_INT(nfs2_stays(&wall, 5, middle, road, 20, 0, NFS2_UNDER_M, 0), 1);   /* a roof is over the road on purpose */
    CHECK_EQ_INT(nfs2_stays(&wall, 0, middle, road, 20, 5, NFS2_UNDER_M, 0), 1);   /* and a median's columns in it */
}

/* High Stakes' lamp posts and signs stand at the road's very edge, a little inside our verge: a narrower road for the question keeps them */
static void test_the_road_is_narrowed(void)
{
    Nfs2Node road[20];
    for (int i = 0; i < 20; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 6, 7 };
    Nfs2Polygon one[] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static float pole[4][3] = { { -0.1f, 9, 0 }, { 0.1f, 9, 0 }, { 0.1f, 0, 0 }, { -0.1f, 0, 0 } };
    const Nfs2Shape post = { pole, one, 4, 1 };
    const double right[3] = { 6.5, 0, 50 }, left[3] = { -5.5, 0, 50 }, middle[3] = { 0, 0, 50 };
    CHECK_EQ_INT(nfs2_on_road(&post, right, road, 20, NFS2_UNDER_M), 1);
    CHECK_EQ_INT(nfs2_on_road(&post, left, road, 20, NFS2_UNDER_M), 1);
    nfs2_narrow(road, 20, 1);
    CHECK_EQ_INT(nfs2_on_road(&post, right, road, 20, NFS2_UNDER_M), 0);
    CHECK_EQ_INT(nfs2_on_road(&post, left, road, 20, NFS2_UNDER_M), 0);
    CHECK_EQ_INT(nfs2_on_road(&post, middle, road, 20, NFS2_UNDER_M), 1);   /* in the way all the same */
}

/* a High Stakes sign is two faces on the same four corners, turned against each other: each is seen from its own side only */
static void test_faces_back_to_back_have_one_side(void)
{
    static float board[4][3] = { { -1, 1, 0 }, { 1, 1, 0 }, { 1, 2, 0 }, { -1, 2, 0 } };
    Nfs2Polygon p[] = { { 1, 1, { 2, 3, 1, 0 }, 0 }, { 5, 5, { 3, 2, 0, 1 }, 0 },   /* the front and the grey back */
                        { 7, 7, { 0, 1, 2, 2 }, 0 } };                             /* a face alone keeps both */
    Nfs2Shape shape = { board, p, 4, 3 };
    Nfs2Objects objects = { .shapes = &shape, .shape_count = 1 };
    p[0].corners = NFS2_CORNERS(0, 1, 2, 3);
    nfs2_one_sided_twins(&objects);
    CHECK_EQ_INT(p[0].corners, NFS2_CORNERS(0, 1, 2, 3));   /* seen only from its front, a board's picture reads as the disc has it */
    CHECK_EQ_INT(p[2].corners, 0);
    CHECK(p[0].texture == 1 && p[0].back == NFS2_NO_BACK);
    CHECK(p[1].texture == 5 && p[1].back == NFS2_NO_BACK);
    CHECK_EQ_INT(p[2].back, 7);

    /* a median sign's two faces have vertices of their own at the same places */
    static float twice[8][3] = { { -1, 1, 0 }, { 1, 1, 0 }, { 1, 2, 0 }, { -1, 2, 0 }, { -1, 1, 0 }, { 1, 1, 0 }, { 1, 2, 0 }, { -1, 2, 0 } };
    Nfs2Polygon own[] = { { 1, 1, { 2, 3, 0, 1 }, 0 }, { 5, 5, { 7, 6, 5, 4 }, 0 } };
    Nfs2Shape sign = { twice, own, 8, 2 };
    Nfs2Objects signs = { .shapes = &sign, .shape_count = 1 };
    nfs2_one_sided_twins(&signs);
    CHECK(own[0].back == NFS2_NO_BACK && own[1].back == NFS2_NO_BACK);
    for (int i = 0; i < 4; ++i) {   /* and share their corners, so the game reads a closed board and draws each side from its own side only */
        int shared = 0;
        for (int k = 0; k < 4; ++k) shared |= own[1].vertex[i] == own[0].vertex[k];
        CHECK(shared);
    }
}

/* High Stakes' columns, signs and posts stand on a median, in the middle of our road: they are the track's, not something left in the way */
static void test_a_thing_on_the_median(void)
{
    Nfs2Node road[20];
    for (int i = 0; i < 20; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 4, 4 };
    Nfs2Polygon one[] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static float column[4][3] = { { -1.5f, 12, 0 }, { 1.5f, 12, 0 }, { 1.5f, 0, 0 }, { -1.5f, 0, 0 } };
    static float wide[4][3] = { { -6, 2, 0 }, { 6, 2, 0 }, { 6, 0, 0 }, { -6, 0, 0 } };
    static float hung[4][3] = { { -1, 4, 0 }, { 1, 4, 0 }, { 1, 3, 0 }, { -1, 3, 0 } };
    const Nfs2Shape stands = { column, one, 4, 1 }, across = { wide, one, 4, 1 }, over = { hung, one, 4, 1 };
    const double left_of[3] = { -1.5, 0, 50 }, in_a_lane[3] = { 3, 0, 50 }, middle[3] = { 0, 0, 50 };
    CHECK_EQ_INT(nfs2_on_median(&stands, left_of, road, 20, 3.5), 1);
    CHECK_EQ_INT(nfs2_on_median(&stands, in_a_lane, road, 20, 3.5), 0);
    CHECK_EQ_INT(nfs2_on_median(&across, middle, road, 20, 3.5), 0);   /* wider than a median */
    CHECK_EQ_INT(nfs2_on_median(&over, middle, road, 20, 3.5), 0);     /* it stands on nothing */
    /* High Stakes (GT3): a striped pillar between the lanes reaches 4.7 m from the middle; its bridges hang from 3.7 m and every car passes */
    static float median_pillar[4][3] = { { -4.7f, 7, 0 }, { -0.6f, 7, 0 }, { -0.6f, 0, 0 }, { -4.7f, 0, 0 } };
    static float deck[4][3] = { { -12, 6, 0 }, { 12, 6, 0 }, { 12, 3.7f, 0 }, { -12, 3.7f, 0 } };
    const Nfs2Shape gt_pillar = { median_pillar, one, 4, 1 }, bridge = { deck, one, 4, 1 };
    CHECK_EQ_INT(nfs2_on_median(&gt_pillar, middle, road, 20, NFS2_HS_MEDIAN_M), 1);
    CHECK_EQ_INT(nfs2_on_road(&bridge, middle, road, 20, NFS2_UNDER_M), 1);
    CHECK_EQ_INT(nfs2_on_road(&bridge, middle, road, 20, NFS2_HS_UNDER_M), 0);
}

/* a median with pillars is solid: each pillar gives the strip its sides, and the ground between two near ones is solid too; a post or a far pillar makes none */
static void test_a_median_with_pillars_is_a_solid_strip(void)
{
    Nfs2Node road[100];
    for (int i = 0; i < 100; ++i) road[i] = (Nfs2Node){ { 0, 0, 10 * i }, { 1, 0 }, 6, 6 };
    Nfs2Polygon one[] = { { 1, NFS2_NO_BACK, { 0, 1, 2, 3 }, 0 } };
    static float column[4][3] = { { -3, 12, 0 }, { 0, 12, 0 }, { 0, 0, 0 }, { -3, 0, 0 } };
    static float post[4][3] = { { -0.2f, 6, 0 }, { 0.2f, 6, 0 }, { 0.2f, 0, 0 }, { -0.2f, 0, 0 } };
    static float barrel[4][3] = { { -2, 1.4f, 0 }, { 0, 1.4f, 0 }, { 0, 0, 0 }, { -2, 0, 0 } };
    const Nfs2Shape pillar = { column, one, 4, 1 }, thin = { post, one, 4, 1 }, low = { barrel, one, 4, 1 };
    const double at20[3] = { 0, 0, 200 }, at26[3] = { 3, 0, 260 }, at80[3] = { 0, 0, 800 };
    Nfs2Pillar found[3];
    CHECK(!nfs2_pillar(&thin, at20, road, 100, NFS2_HS_MEDIAN_M, &found[0]));
    CHECK(!nfs2_pillar(&low, at20, road, 100, NFS2_HS_MEDIAN_M, &found[0]));
    CHECK(nfs2_pillar(&pillar, at80, road, 100, NFS2_HS_MEDIAN_M, &found[0]));
    CHECK(nfs2_pillar(&pillar, at26, road, 100, NFS2_HS_MEDIAN_M, &found[1]));   /* its other side of the middle */
    CHECK(nfs2_pillar(&pillar, at20, road, 100, NFS2_HS_MEDIAN_M, &found[2]));
    uint16_t strip[100] = { 0 };
    nfs2_median_strip(found, 3, strip, 100);
    CHECK_EQ_INT(strip[20], 24 | 24 << 8);   /* 3 m to each side, in eighths: the two sides of the stretch */
    CHECK_EQ_INT(strip[23], 24 | 24 << 8);
    CHECK_EQ_INT(strip[27], 24 | 24 << 8);   /* a node past its ends */
    CHECK_EQ_INT(strip[19], 24 | 24 << 8);
    CHECK_EQ_INT(strip[50], 0);              /* too far from the next to be one median */
    CHECK_EQ_INT(strip[80], 24);             /* a lone pillar: left of the middle only */
    CHECK_EQ_INT(strip[83], 0);
}

static void stripes(uint8_t *rgba, int across, const uint8_t a[3], const uint8_t b[3])
{
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const uint8_t *c = ((across ? x : y) / 2) % 2 ? b : a;
            uint8_t *px = rgba + 4 * (y * 16 + x);
            px[0] = c[0], px[1] = c[1], px[2] = c[2], px[3] = 255;
        }
}

/* a kerb is red and pale stripes across its picture, one after another along it: not a red board, nor stripes that run up a barn */
static void test_a_kerb_is_known_by_its_stripes(void)
{
    static const uint8_t red[3] = { 63, 13, 12 }, pale[3] = { 129, 131, 105 }, grey[3] = { 90, 90, 90 };
    uint8_t rgba[16 * 16 * 4];
    stripes(rgba, 0, red, pale);
    CHECK(nfs2_is_kerb(rgba, 16, 16));
    stripes(rgba, 1, red, pale);
    CHECK(!nfs2_is_kerb(rgba, 16, 16));
    stripes(rgba, 0, red, red);
    CHECK(!nfs2_is_kerb(rgba, 16, 16));
    stripes(rgba, 0, grey, pale);
    CHECK(!nfs2_is_kerb(rgba, 16, 16));
    /* High Stakes' GT kerbs lie a little askew in their picture: no row is all one colour, each column still shows the stripes in turn */
    uint8_t askew[64 * 64 * 4];
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const uint8_t *c = ((y + x / 7) / 9) % 2 ? pale : red;
            uint8_t *px = askew + 4 * (y * 64 + x);
            px[0] = c[0], px[1] = c[1], px[2] = c[2], px[3] = 255;
        }
    CHECK(nfs2_is_kerb(askew, 64, 64));
}

/* a record holds a turn in 256ths: a long shape turned by what is lost stands, after the record's turn, where the whole turn would put it */
static void test_a_turn_the_record_cannot_hold_is_in_the_shape(void)
{
    const double turn = 10.7, lost = track_scenery_turn_lost(turn), held = turn - lost;
    CHECK(fabs(lost) > 0.1 && fabs(lost) <= 180.0 / 256 + 1e-9);
    CHECK(fabs(held * 256 / 360 - lround(held * 256 / 360)) < 1e-9);
    float at[2][3] = { { 0, 0, 0 }, { 30, 5, 40 } };
    Nfs2Shape shape = { .vertices = at, .vertex_count = 2 };
    nfs2_shape_turn(&shape, lost);
    const double a = held * 3.14159265358979323846 / 180, b = turn * 3.14159265358979323846 / 180;
    CHECK(fabs((at[1][0] * cos(a) + at[1][2] * sin(a)) - (30 * cos(b) + 40 * sin(b))) < 0.001);
    CHECK(fabs((at[1][2] * cos(a) - at[1][0] * sin(a)) - (40 * cos(b) - 30 * sin(b))) < 0.001);
    CHECK(at[1][1] == 5 && at[0][0] == 0 && at[0][2] == 0);
}

int main(void)
{
    for (size_t i = 0; i < SIDE * SIDE; ++i) pixels[4 * i] = 200, pixels[4 * i + 3] = 255;
    test_a_shape_is_a_pair();
    test_a_tree_is_on_the_road_only_by_its_trunk();
    test_a_half_tree_is_doubled();
    test_the_road_is_left_clear();
    test_what_stays_beside_the_road();
    test_the_road_is_narrowed();
    test_faces_back_to_back_have_one_side();
    test_a_thing_on_the_median();
    test_a_median_with_pillars_is_a_solid_strip();
    test_a_kerb_is_known_by_its_stripes();
    test_a_turn_the_record_cannot_hold_is_in_the_shape();
    return TEST_REPORT();
}
