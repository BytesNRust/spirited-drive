#include "formats/track_frame.h"
#include "formats/track_gen.h"
#include "formats/track_scenery.h"
#include "formats/track_template.h"
#include "formats/track_trace.h"
#include "formats/tri.h"
#include "formats/tri_exchange.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { POINTS = 5, WIDTH = 40 };   /* a straight of 5 points 100 m apart, along +z (heading 0): right is +x */

/* a tree of 64 x 128 px (4 x 8 m) and a post of 8 x 16 px (0.5 x 1 m) */
static const TrackSceneryPicture PICTURES[] = { { 64, 128, 0 }, { 8, 16, 0 } };

static uint8_t *straight_tri(size_t *len, int *nodes_count)
{
    TracePoint p[POINTS];
    for (int i = 0; i < POINTS; ++i) p[i] = (TracePoint){ .x = 0, .z = 100.0 * i, .h = 0 };
    TrackGenNode *nodes = NULL;
    uint8_t *tmpl = NULL, *out = NULL;
    size_t tmpl_len = 0;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_trace_nodes(p, POINTS, WIDTH, &nodes, nodes_count, &err));
    CHECK(track_template_generic(&tmpl, &tmpl_len, &err));
    CHECK(track_generate_nodes_turned(nodes, *nodes_count, tmpl, tmpl_len, &out, len, &err));
    free(tmpl);
    free(nodes);
    return out;
}

static void test_no_item_leaves_the_tri_as_it_was(void)
{
    size_t len = 0;
    int count = 0;
    uint8_t *tri = straight_tri(&len, &count), *copy = malloc(len);
    memcpy(copy, tri, len);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_place(tri, len, NULL, 0, PICTURES, 2, &err));
    CHECK_MEM(tri, copy, len);
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT(t.scenery_count, 0);
    free(copy);
    free(tri);
}

static void test_items_reach_the_tri_at_their_nodes(void)
{
    size_t len = 0;
    int count = 0;
    uint8_t *tri = straight_tri(&len, &count);
    const TrackSceneryItem items[] = {
        { .node = 3, .side_m = 8, .height_m = 0, .turn_deg = 0, .picture = 0 },
        { .node = 10, .side_m = -6.5, .height_m = 2, .turn_deg = -90, .picture = 1 },
    };
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_place(tri, len, items, 2, PICTURES, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT(t.scenery_count, 2);
    CHECK_EQ_INT(t.scenery_slots, TRI_SCENERY_NARROW);   /* the race keeps a state per placement: the header says how many */
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, 0, &s), TRI_OK);
    CHECK_EQ_INT(s.node, 3);
    CHECK_EQ_INT(s.descriptor, 0);
    CHECK_EQ_INT(s.orientation, 0);
    CHECK_EQ_INT(s.x, 8 * 256);
    CHECK_EQ_INT(s.y, 0);
    CHECK_EQ_INT(s.z, 0);
    CHECK_EQ_INT(tri_scenery(&t, 1, &s), TRI_OK);
    CHECK_EQ_INT(s.node, 10);
    CHECK_EQ_INT(s.descriptor, 1);
    CHECK_EQ_INT(s.orientation, 192);
    CHECK_EQ_INT(s.x, -6.5 * 256);
    CHECK_EQ_INT(s.y, 2 * 256);
    /* the descriptor of picture i: a bitmap of the FAM's scenery texture i, its size in metres 16.16 */
    TriDescriptor d;
    CHECK_EQ_INT(tri_descriptor(&t, 1, &d), TRI_OK);
    CHECK_EQ_INT(d.type, 4);
    CHECK_EQ_INT(d.resource_id, 4);
    CHECK_EQ_INT((uint32_t)(uint16_t)d.width << 16 | d.unknown_04, 0x8000);   /* 8 px = 0.5 m */
    CHECK_EQ_INT((uint32_t)(uint16_t)d.height << 16 | d.unknown_0c, 0x10000);
    CHECK_EQ_INT(tri_descriptor(&t, 0, &d), TRI_OK);
    CHECK_EQ_INT((uint32_t)(uint16_t)d.width << 16 | d.unknown_04, 4 * 0x10000);
    CHECK_EQ_INT((uint32_t)(uint16_t)d.height << 16 | d.unknown_0c, 8 * 0x10000);
    free(tri);
}

static void test_records_go_in_node_order(void)
{
    /* the race finds the objects near the car by a search over the records, which must rise by node: placed out of order, they are still written so */
    size_t len = 0;
    int count = 0;
    uint8_t *tri = straight_tri(&len, &count);
    const TrackSceneryItem items[] = {
        { .node = 10, .side_m = 8, .picture = 0 },
        { .node = 3, .side_m = -8, .picture = 1 },
        { .node = 10, .side_m = 12, .picture = 1 },
        { .node = 5, .side_m = 9, .picture = 0 },
    };
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_place(tri, len, items, 4, PICTURES, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT(t.scenery_count, 4);
    const int nodes[] = { 3, 5, 10, 10 }, sides[] = { -8, 9, 8, 12 };   /* the two on node 10 keep the order they were placed in */
    for (int i = 0; i < 4; ++i) {
        TriScenery s;
        CHECK_EQ_INT(tri_scenery(&t, (uint32_t)i, &s), TRI_OK);
        CHECK_EQ_INT(s.node, nodes[i]);
        CHECK_EQ_INT(s.x, sides[i] * 256);
    }
    free(tri);
}

static void test_a_model_shows_an_object_of_the_art(void)
{
    size_t len = 0;
    int count = 0;
    uint8_t *tri = straight_tri(&len, &count);
    const TrackSceneryPicture pictures[] = { { 64, 128, 0 }, { 0, 0, 3 } };   /* the second: the art's object 2 */
    const TrackSceneryItem items[] = { { .node = 7, .side_m = 9, .along_m = 1.5, .turn_deg = 90, .picture = 1 } };
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_place(tri, len, items, 1, pictures, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, 0, &s), TRI_OK);
    CHECK_EQ_INT(s.descriptor, 1);
    CHECK_EQ_INT(s.orientation, 64);
    CHECK_EQ_INT(s.x, 9 * 256);
    CHECK_EQ_INT(s.z, 1.5 * 256);
    TriDescriptor d;
    CHECK_EQ_INT(tri_descriptor(&t, 1, &d), TRI_OK);
    CHECK_EQ_INT(d.type, 1);
    CHECK_EQ_INT(d.resource_id, 2);
    CHECK_EQ_INT(d.resource2_id, 2);
    free(tri);
}

static void refused(const TrackSceneryItem *items, int count, const char *word)
{
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes), *copy = malloc(len);
    memcpy(copy, tri, len);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(!track_scenery_place(tri, len, items, count, PICTURES, 2, &err));
    CHECK(strstr(err.message, word) != NULL);
    CHECK_MEM(tri, copy, len);
    free(copy);
    free(tri);
}

static void test_refusals(void)
{
    size_t len = 0;
    int nodes = 0;
    free(straight_tri(&len, &nodes));
    const TrackSceneryItem good = { .node = 0, .side_m = 5, .picture = 0 };
    TrackSceneryItem bad = good;
    bad.node = nodes;
    refused(&bad, 1, "node");
    bad = good, bad.node = -1;
    refused(&bad, 1, "node");
    bad = good, bad.picture = 2;
    refused(&bad, 1, "picture");
    bad = good, bad.side_m = 100.5;
    refused(&bad, 1, "side");
    bad = good, bad.height_m = -51;
    refused(&bad, 1, "height");
    TrackSceneryItem *many = malloc((TRI_SCENERY_MAX + 1) * sizeof *many);
    for (int i = 0; i <= TRI_SCENERY_MAX; ++i) many[i] = good;
    refused(many, TRI_SCENERY_MAX + 1, "4096");
    free(many);
}

/* the CD's road files declare 64 descriptors and the engine holds 256: an added track's file is widened for more, one for what it shows */
static void test_a_wider_table_holds_more_objects(void)
{
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes), *copy = malloc(len);
    memcpy(copy, tri, len);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    const size_t before = len;
    Tri was;
    CHECK_EQ_INT(tri_open(&was, tri, len), TRI_OK);
    const uint32_t road_nodes = was.node_count;
    CHECK(track_scenery_room(&tri, &len, 64, 0, &err));
    CHECK(len == before);
    if (len == before) CHECK_MEM(tri, copy, len);   /* as the CD's: untouched */
    free(copy);
    CHECK(!track_scenery_room(&tri, &len, 2049, 0, &err));
    CHECK(strstr(err.message, "2048") != NULL);
    TrackSceneryPicture pictures[200];
    for (int i = 0; i < 200; ++i) pictures[i] = (TrackSceneryPicture){ 0, 0, i + 1 };
    const TrackSceneryItem item = { .node = 7, .side_m = 9, .picture = 199 };
    CHECK(!track_scenery_place(tri, len, &item, 1, pictures, 200, &err));
    CHECK(track_scenery_room(&tri, &len, 200, 0, &err));
    CHECK(len == before + 136 * TRI_DESCRIPTOR_SIZE);
    CHECK(track_scenery_place(tri, len, &item, 1, pictures, 200, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT((int)t.descriptor_count, 200);
    CHECK_EQ_INT((int)t.node_count, (int)road_nodes);
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, 0, &s), TRI_OK);
    CHECK_EQ_INT(s.descriptor, 199);
    TriDescriptor d;
    CHECK_EQ_INT(tri_descriptor(&t, 199, &d), TRI_OK);
    CHECK_EQ_INT(d.resource_id, 199);
    /* a flat picture's number is a quarter of a byte: the 65th cannot be told */
    for (int i = 0; i < 65; ++i) pictures[i] = (TrackSceneryPicture){ 16, 16, 0 };
    CHECK(!track_scenery_place(tri, len, &(TrackSceneryItem){ .node = 0, .picture = 64 }, 1, pictures, 65, &err));
    free(tri);
}

/* past 256 descriptors a placement's kind takes two bytes (+4 and +6), and a model descriptor's object too (+2 and +3) */
static void test_a_wide_table_names_its_kinds_in_two_bytes(void)
{
    enum { KINDS = 300 };
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    static TrackSceneryPicture pictures[KINDS];
    for (int i = 0; i < KINDS; ++i) pictures[i] = (TrackSceneryPicture){ 0, 0, i + 1 };
    const TrackSceneryItem items[] = { { .node = 3, .side_m = 9, .picture = 299 }, { .node = 7, .side_m = 9, .picture = 2 } };
    CHECK(track_scenery_room(&tri, &len, KINDS, 0, &err));
    CHECK(track_scenery_place(tri, len, items, 2, pictures, KINDS, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT((int)t.descriptor_count, KINDS);
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, 0, &s), TRI_OK);
    CHECK_EQ_INT(s.descriptor, 299);
    CHECK_EQ_INT(tri[t.scenery_offset + 4], 299 & 0xff);
    CHECK_EQ_INT(tri[t.scenery_offset + 6], 299 >> 8);
    CHECK_EQ_INT(tri_scenery(&t, 1, &s), TRI_OK);
    CHECK_EQ_INT(s.descriptor, 2);
    TriDescriptor d;
    CHECK_EQ_INT(tri_descriptor(&t, 299, &d), TRI_OK);
    CHECK_EQ_INT(d.model, 299);
    CHECK_EQ_INT(tri_descriptor(&t, 2, &d), TRI_OK);
    CHECK_EQ_INT(d.model, 2);
    free(tri);
}

/* a road of one byte a kind reads as it always did, whatever its records' other bytes hold, and is written the same */
static void test_a_narrow_table_reads_one_byte(void)
{
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    const TrackSceneryItem item = { .node = 3, .side_m = 8, .picture = 1 };
    CHECK(track_scenery_place(tri, len, &item, 1, PICTURES, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT(tri[t.scenery_offset + 6], 0);
    tri[t.scenery_offset + 6] = 7;   /* the CD's records hold other things there */
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, 0, &s), TRI_OK);
    CHECK_EQ_INT(s.descriptor, 1);
    tri[t.descriptors_offset + 2] = 5, tri[t.descriptors_offset + 3] = 9;   /* a two-sided picture's two */
    TriDescriptor d;
    CHECK_EQ_INT(tri_descriptor(&t, 0, &d), TRI_OK);
    CHECK_EQ_INT(d.model, 5);
    CHECK_EQ_INT(d.resource2_id, 9);
    free(tri);
}

/* past the CD's 1000 objects the road's file takes a wider list, up to 4096; a list of up to 1000 is written as it always was */
static void test_the_farther_from_the_road_is_drawn_first(void)
{
    /* the race paints a node's objects from the last record back: a building set back must be painted before the palm in front of it, and a
     * stretch of wall (no side of its own) before both */
    size_t len = 0;
    int count = 0;
    uint8_t *tri = straight_tri(&len, &count);
    TrackSceneryItem items[] = {
        { .node = 10, .side_m = 30, .picture = 0 },   /* a building */
        { .node = 10, .side_m = 0, .picture = 0 },    /* a wall's stretch */
        { .node = 5, .side_m = 9, .picture = 0 },
        { .node = 10, .side_m = -19, .picture = 1 },  /* a palm */
    };
    double aside[] = { 30, HUGE_VAL, 9, 19 };
    track_scenery_farther_first(items, aside, 4);
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_place(tri, len, items, 4, PICTURES, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    const int sides[] = { 9, -19, 30, 0 };
    for (int i = 0; i < 4; ++i) {
        TriScenery s;
        CHECK_EQ_INT(tri_scenery(&t, (uint32_t)i, &s), TRI_OK);
        CHECK_EQ_INT(s.x, sides[i] * 256);
    }
    free(tri);
}

static void test_a_road_of_more_than_1000_objects(void)
{
    enum { MANY = 1500 };
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes), *narrow = malloc(len);
    memcpy(narrow, tri, len);
    const size_t narrow_len = len;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    static TrackSceneryItem many[MANY];
    for (int i = 0; i < MANY; ++i) many[i] = (TrackSceneryItem){ .node = i * (nodes - 1) / MANY, .side_m = 9, .picture = i % 2 };
    CHECK(track_scenery_room(&tri, &len, 2, TRI_SCENERY_NARROW, &err));
    CHECK(len == narrow_len && memcmp(tri, narrow, len) == 0);
    CHECK(!track_scenery_place(tri, len, many, MANY, PICTURES, 2, &err));   /* no room made */
    CHECK(!track_scenery_room(&tri, &len, 2, TRI_SCENERY_MAX + 1, &err));
    CHECK(strstr(err.message, "4096") != NULL);
    CHECK(track_scenery_room(&tri, &len, 2, MANY, &err));
    CHECK(len == narrow_len + (size_t)(TRI_SCENERY_MAX - TRI_SCENERY_NARROW) * TRI_SCENERY_SIZE);
    CHECK(track_scenery_place(tri, len, many, MANY, PICTURES, 2, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK_EQ_INT((int)t.scenery_count, MANY);
    CHECK_EQ_INT((int)t.scenery_slots, TRI_SCENERY_MAX);
    TriScenery s;
    CHECK_EQ_INT(tri_scenery(&t, MANY - 1, &s), TRI_OK);
    CHECK_EQ_INT((int)s.node, many[MANY - 1].node);
    /* the tables of such a road go back onto the narrow one they were made from */
    FileSet tables;
    fileset_init(&tables);
    CHECK(tri_export(tri, len, &tables, &err));
    uint8_t *back = NULL;
    size_t back_len = 0;
    CHECK(tri_import(narrow, narrow_len, &tables, &back, &back_len, &err));
    CHECK(back != NULL && back_len == len && memcmp(back, tri, len) == 0);
    fileset_free(&tables);
    free(back);
    free(narrow);
    free(tri);
}

/* a quarter turn of 200 m radius: the road's heading differs from row to row */
static uint8_t *bend_tri(size_t *len)
{
    TracePoint p[9];
    for (int i = 0; i < 9; ++i) p[i] = (TracePoint){ .x = 200.0 - 200.0 * cos(i * M_PI / 16), .z = 200.0 * sin(i * M_PI / 16), .h = 0 };
    TrackGenNode *nodes = NULL;
    uint8_t *tmpl = NULL, *out = NULL;
    size_t tmpl_len = 0;
    int count = 0;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_trace_nodes(p, 9, WIDTH, &nodes, &count, &err));
    CHECK(track_template_generic(&tmpl, &tmpl_len, &err));
    CHECK(track_generate_nodes_turned(nodes, count, tmpl, tmpl_len, &out, len, &err));
    free(tmpl);
    free(nodes);
    return out;
}

/* where an item stands, in the road file's metres, and which way it faces */
static void placed(const Tri *t, const TrackSceneryItem *item, double at[3], double *facing)
{
    TriNode n;
    CHECK_EQ_INT(tri_node(t, (uint32_t)item->node, &n), TRI_OK);
    TrackFrame frame;
    track_frame_of_node(&n, &frame);
    const int32_t local[3] = { (int32_t)lround(item->side_m * 256), (int32_t)lround(item->height_m * 256), (int32_t)lround(item->along_m * 256) };
    int32_t world[3];
    track_frame_to_world(&frame, local, world);
    at[0] = n.position.x / 65536.0 + world[0] / 256.0, at[1] = n.position.y / 65536.0 + world[1] / 256.0, at[2] = n.position.z / 65536.0 + world[2] / 256.0;
    *facing = remainder(item->turn_deg + n.orientation * 360.0 / 16384, 360.0);
}

/* the race draws a row's objects before the nearer rows' ground: one is filed under the row its near end stands over, or they paint over it */
static void test_an_object_is_filed_at_its_near_end(void)
{
    size_t len = 0;
    uint8_t *tri = bend_tri(&len);
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    const double rail[2][3] = { { 0, 0, -9 }, { 0, 1, 9 } };   /* a rail's piece, its middle at the node */
    TrackSceneryItem item = { .node = 20, .side_m = 8, .height_m = 1, .along_m = 0.5, .turn_deg = 30 };
    double before[3], after[3], facing, faced;
    placed(&t, &item, before, &facing);
    track_scenery_refile(&t, &item, rail, 2);
    CHECK(item.node < 20);
    CHECK(item.with_row);   /* and is drawn over that row's ground, not under it */
    placed(&t, &item, after, &faced);
    for (int i = 0; i < 3; ++i) CHECK(fabs(after[i] - before[i]) < 0.1);   /* it has not moved */
    CHECK(fabs(remainder(faced - facing, 360.0)) < 0.5);                  /* nor turned with the road */
    TriNode from, row;
    CHECK_EQ_INT(tri_node(&t, 20, &from), TRI_OK);
    CHECK_EQ_INT(tri_node(&t, (uint32_t)item.node, &row), TRI_OK);
    CHECK(hypot(from.position.x - row.position.x, from.position.z - row.position.z) / 65536.0 >= 8);

    const double ahead[2][3] = { { 0, 0, 2 }, { 0, 1, 9 } };
    TrackSceneryItem stays = { .node = 20, .side_m = 8 };
    track_scenery_refile(&t, &stays, ahead, 2);
    CHECK_EQ_INT(stays.node, 20);
    CHECK(stays.with_row);
    const double wall[2][3] = { { 0, 0, -9 }, { 0, 6, 9 } };   /* a rock face's piece: ground hides its foot at most, filing it back would drop it whole */
    TrackSceneryItem tall = { .node = 20, .side_m = 8 };
    track_scenery_refile(&t, &tall, wall, 2);
    CHECK_EQ_INT(tall.node, 20);
    CHECK(!tall.with_row);
    TrackSceneryItem barrier = { .node = 20, .side_m = 8, .with_row = 1 };   /* a rail down a slope is as tall as a rock face end to end, and a rail still */
    track_scenery_refile(&t, &barrier, wall, 2);
    CHECK(barrier.node < 20);
    CHECK(barrier.with_row);
    TrackSceneryItem first = { .node = 0, .side_m = 8 };
    track_scenery_refile(&t, &first, rail, 2);
    CHECK_EQ_INT(first.node, 0);   /* no row before the first */
    free(tri);
}

/* a disc's object: bridges, masts and hills stand past the editor's 100 m and 50 m, as far as a record's 16 bits go */
static void test_a_discs_object_goes_as_far_as_its_record(void)
{
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes);
    const TrackSceneryPicture pictures[] = { { 64, 128, 0 } };
    TrackSceneryItem item = { .node = 3, .side_m = 2, .height_m = 80, .picture = 0, .far_reach = 1 };
    ExchangeError err;
    memset(&err, 0, sizeof err);
    Tri t;
    CHECK(track_scenery_room(&tri, &len, 1, 1, &err));
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    CHECK(track_scenery_holds(&t, &item));
    CHECK(track_scenery_place(tri, len, &item, 1, pictures, 1, &err));
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    TriScenery record;
    CHECK_EQ_INT(tri_scenery(&t, 0, &record), TRI_OK);
    CHECK_EQ_INT(record.y, 80 * 256);
    item.height_m = 130;   /* past what the record holds: 128 m */
    CHECK(!track_scenery_holds(&t, &item));
    CHECK(!track_scenery_place(tri, len, &item, 1, pictures, 1, &err));
    CHECK(strstr(err.message, "record") != NULL);
    free(tri);
}

/* a record's byte 8 has the race draw it after its row's ground, as the CD's; the others go under it. The race draws one node's records from the last
 * back, and stops drawing under the ground at the first of those: they are written first on their node */
static void test_an_object_drawn_with_its_row_is_marked(void)
{
    size_t len = 0;
    int nodes = 0;
    uint8_t *tri = straight_tri(&len, &nodes);
    const TrackSceneryPicture pictures[] = { { 64, 128, 0 } };
    const TrackSceneryItem items[] = { { .node = 3, .side_m = 2 }, { .node = 3, .side_m = 4, .with_row = 1 } };
    ExchangeError err;
    memset(&err, 0, sizeof err);
    CHECK(track_scenery_room(&tri, &len, 1, 2, &err));
    CHECK(track_scenery_place(tri, len, items, 2, pictures, 1, &err));
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, len), TRI_OK);
    TriScenery first, second;
    CHECK_EQ_INT(tri_scenery(&t, 0, &first), TRI_OK);
    CHECK_EQ_INT(tri_scenery(&t, 1, &second), TRI_OK);
    CHECK_EQ_INT(first.flags[2], 1);
    CHECK_EQ_INT(first.x, 4 * 256);
    CHECK_EQ_INT(second.flags[2], 0);
    free(tri);
}

int main(void)
{
    test_an_object_drawn_with_its_row_is_marked();
    test_an_object_is_filed_at_its_near_end();
    test_a_road_of_more_than_1000_objects();
    test_a_wide_table_names_its_kinds_in_two_bytes();
    test_a_narrow_table_reads_one_byte();
    test_a_wider_table_holds_more_objects();
    test_no_item_leaves_the_tri_as_it_was();
    test_items_reach_the_tri_at_their_nodes();
    test_records_go_in_node_order();
    test_the_farther_from_the_road_is_drawn_first();
    test_a_model_shows_an_object_of_the_art();
    test_refusals();
    test_a_discs_object_goes_as_far_as_its_record();
    return TEST_REPORT();
}
