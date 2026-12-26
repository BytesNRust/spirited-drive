/* The scenery of a whole track's stage (editor/kit_scenery.h) on a kit made of a fake road: untouched it saves the table's own bytes; added, moved,
 * copied and removed records stay in node order (the game searches them by node) and come back from the built road; the table's caps are refused. */
#include "kit_scenery.h"

#include "fake_tri.h"
#include "formats/tri.h"
#include "formats/track_scenery.h"
#include "formats/resource_exchange.h"
#include "studio/fsio.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { SEGMENTS = 8, NODES = SEGMENTS * 4 };

/* a kit of one stage: base/1/road.tri, a straight road north with a node every 6 m, and its tables; `slots` the table's room */
static void shape_ground(uint8_t *tri, size_t size);

static void make_kit_on(const char *kit, unsigned slots, int ground)
{
    char path[512];
    mkdir(kit, 0700);
    snprintf(path, sizeof path, "%s/base", kit), mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/base/1", kit), mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/base/1/road.tri", kit);
    fake_tri_write(path, SEGMENTS);
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *tri = fsio_read_file(path, &size, &err);
    CHECK(tri != NULL);
    for (int i = 0; i < NODES; ++i) {
        uint8_t *n = tri + 0x98C + i * 36;
        fake_tri_u32(n + 8, 0);
        fake_tri_u32(n + 12, (uint32_t)(i * 65536));       /* climbing 1 m a node */
        fake_tri_u32(n + 16, (uint32_t)(i * 6 * 65536));
    }
    fake_tri_u32(tri + 0x16218, slots);
    if (ground) shape_ground(tri, size);
    CHECK(fsio_write_file(path, tri, size, 1, &err));
    FileSet tables;
    fileset_init(&tables);
    CHECK(resource_export(tri, size, "road.tri", NULL, &tables, &err));
    snprintf(path, sizeof path, "%s/stage1", kit), mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/stage1/road", kit), mkdir(path, 0700);
    CHECK(fsio_write_tree(path, &tables, 1, &err));
    fileset_free(&tables);
    free(tri);
}

static void make_kit(const char *kit, unsigned slots) { make_kit_on(kit, slots, 0); }

/* the same road with ground beside it: 5 points a side, 5 m apart, falling half a metre at each on the right and rising as much on the left */
static void shape_ground(uint8_t *tri, size_t size)
{
    Tri view;
    CHECK(tri_open(&view, tri, size) == TRI_OK);
    for (int i = 0; i < NODES; ++i) {
        uint8_t *row = tri + view.terrain_offset + (size_t)(i / 4) * TRI_SEGMENT_SIZE + 0x18 + (size_t)(i % 4) * 66;
        memset(row, 0, 66);
        for (int point = 1; point <= 10; ++point) {
            const int x = point <= 5 ? 640 : -640, y = point <= 5 ? -64 : 64;   /* 1/128 m, from the point before */
            row[point * 6] = (uint8_t)x, row[point * 6 + 1] = (uint8_t)(x >> 8);
            row[point * 6 + 2] = (uint8_t)y, row[point * 6 + 3] = (uint8_t)(y >> 8);
        }
    }
}

static uint8_t *table(const char *kit, size_t *size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/stage1/road/scenery.tsv", kit);
    ExchangeError err = { { 0 } };
    return fsio_read_file(path, size, &err);
}

static int in_order(const KitScenery *s)
{
    KitSceneryItem a, b;
    for (int i = 1; i < s->count; ++i) {
        kit_scenery_item(s, i - 1, &a), kit_scenery_item(s, i, &b);
        if (a.node > b.node) return 0;
    }
    return 1;
}

static void edits_round_trip(void)
{
    static KitScenery s;
    char why[200] = "";
    make_kit("kit_scenery_a", 1000);
    size_t before_size = 0, after_size = 0;
    uint8_t *before = table("kit_scenery_a", &before_size);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_a", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(s.count, 0);
    CHECK_EQ_INT(kit_scenery_save(&s, why, sizeof why), 1);
    uint8_t *after = table("kit_scenery_a", &after_size);
    CHECK(before != NULL && after != NULL && before_size == after_size && memcmp(before, after, after_size) == 0);

    CHECK_EQ_INT(kit_scenery_add(&s, 1, 8.0, 120.0, why, sizeof why), 0);    /* node 20 */
    CHECK_EQ_INT(kit_scenery_add(&s, 0, -9.0, 30.0, why, sizeof why), 0);    /* node 5: before it */
    CHECK_EQ_INT(s.count, 2);
    CHECK(in_order(&s));
    KitSceneryItem it;
    kit_scenery_item(&s, 0, &it);
    CHECK_EQ_INT(it.node, 5);
    CHECK_EQ_INT(it.descriptor, 0);
    CHECK(fabs(it.x + 9.0) < 0.01 && fabs(it.z - 30.0) < 0.01);

    CHECK_EQ_INT(kit_scenery_move(&s, 0, 5.0, 150.0, why, sizeof why), 1);   /* to node 25, past the other */
    CHECK(in_order(&s));
    kit_scenery_item(&s, 1, &it);
    CHECK_EQ_INT(it.node, 25);
    CHECK_EQ_INT(it.descriptor, 0);
    CHECK(fabs(it.x - 5.0) < 0.01 && fabs(it.z - 150.0) < 0.01);
    CHECK(fabs(it.height_m) < 0.01);   /* it stayed on the road as it climbed */

    const int copy = kit_scenery_copy(&s, 0, why, sizeof why);
    CHECK(copy >= 0);
    CHECK_EQ_INT(s.count, 3);
    CHECK(in_order(&s));
    kit_scenery_item(&s, copy, &it);
    CHECK_EQ_INT(it.descriptor, 1);
    CHECK_EQ_INT(it.node, 20 + KIT_SCENERY_COPY_NODES);

    CHECK_EQ_INT(kit_scenery_remove(&s, copy), 1);
    CHECK_EQ_INT(s.count, 2);
    CHECK_EQ_INT(kit_scenery_save(&s, why, sizeof why), 1);
    static KitScenery read;
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_a", 1, &read, why, sizeof why), 1);   /* from the built road */
    CHECK_EQ_INT(read.count, 2);
    CHECK(memcmp(read.record, s.record, (size_t)s.count * TRI_SCENERY_SIZE) == 0);
    kit_scenery_close(&read);
    kit_scenery_close(&s);
    free(before), free(after);
}

static double height_of(const KitScenery *s, int i)
{
    KitSceneryItem it = { 0 };
    CHECK(kit_scenery_item(s, i, &it));
    return it.height_m;
}

/* placed, dragged or copied, an object stands on the ground under it; a height that is not the ground's (typed, or the CD's own) stays */
static void stands_on_the_ground(void)
{
    static KitScenery s;
    char why[200] = "";
    make_kit_on("kit_scenery_g", 1000, 1);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_g", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 120.0, why, sizeof why), 0);   /* node 20, right: between the points at -0.5 and -1 m */
    CHECK(fabs(height_of(&s, 0) + 0.8) < 0.02);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, -9.0, 32.0, why, sizeof why), 0);   /* node 5 and a third on, where the road is 0.33 m higher; left */
    CHECK(fabs(height_of(&s, 0) - (0.9 + 1.0 / 3)) < 0.02);

    CHECK_EQ_INT(kit_scenery_move(&s, 0, 18.0, 30.0, why, sizeof why), 0);   /* dragged to the other side */
    CHECK(fabs(height_of(&s, 0) + 1.8) < 0.02);
    CHECK_EQ_INT(kit_scenery_move(&s, 0, 60.0, 30.0, why, sizeof why), 0);   /* past the ground's edge: the edge's height */
    CHECK(fabs(height_of(&s, 0) + 2.5) < 0.02);

    CHECK_EQ_INT(kit_scenery_move(&s, 0, 8.0, 30.0, why, sizeof why), 0);
    const int copy = kit_scenery_copy(&s, 0, why, sizeof why);
    CHECK_EQ_INT(copy, 1);
    CHECK(fabs(height_of(&s, copy) + 0.8) < 0.02);

    CHECK_EQ_INT(kit_scenery_set(&s, 0, 0, 0, 3.0, why, sizeof why), 1);   /* the author's own height */
    CHECK_EQ_INT(kit_scenery_move(&s, 0, -9.0, 30.0, why, sizeof why), 0);
    CHECK(fabs(height_of(&s, 0) - 3.0) < 0.01);
    CHECK_EQ_INT(kit_scenery_copy(&s, 0, why, sizeof why), 2);   /* after the copy that stands at that node already */
    CHECK(fabs(height_of(&s, 2) - 3.0) < 0.01);
    kit_scenery_close(&s);
}

static void refusals(void)
{
    static KitScenery s;
    char why[200] = "";
    make_kit("kit_scenery_b", 1000);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_b", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_add(&s, 5, 8.0, 30.0, why, sizeof why), -1);
    CHECK(strstr(why, "descriptor") != NULL);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 500.0, 30.0, why, sizeof why), -1);
    CHECK(strstr(why, "road") != NULL);
    for (int i = 0; i < KIT_SCENERY_MAX; ++i) CHECK(kit_scenery_add(&s, 0, 8.0, 30.0, why, sizeof why) >= 0);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 30.0, why, sizeof why), -1);
    CHECK(strstr(why, "4095") != NULL);
    CHECK_EQ_INT(kit_scenery_copy(&s, 0, why, sizeof why), -1);
    CHECK_EQ_INT(s.count, KIT_SCENERY_MAX);
    CHECK_EQ_INT(kit_scenery_save(&s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_b", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(s.count, KIT_SCENERY_MAX);
    kit_scenery_close(&s);

    make_kit("kit_scenery_c", 2);   /* a road whose table has room for two */
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_c", 1, &s, why, sizeof why), 1);
    CHECK(kit_scenery_add(&s, 0, 8.0, 30.0, why, sizeof why) >= 0);
    CHECK(kit_scenery_add(&s, 0, 8.0, 36.0, why, sizeof why) >= 0);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 42.0, why, sizeof why), -1);
    CHECK(strstr(why, "2") != NULL);
    kit_scenery_close(&s);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_c", 2, &s, why, sizeof why), 0);
    CHECK(why[0] != '\0');
}

/* kind, turn and height of one object; each commit is a step of the road's history, taken back and made again byte for byte */
static void set_and_undo(void)
{
    static KitScenery s;
    static KitRoadHistory history;
    char why[200] = "";
    make_kit("kit_scenery_d", 1000);
    size_t empty_size = 0, one_size = 0, now_size = 0;
    uint8_t *empty = table("kit_scenery_d", &empty_size);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_d", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 30.0, why, sizeof why), 0);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);
    uint8_t *one = table("kit_scenery_d", &one_size);
    CHECK_EQ_INT(kit_scenery_set(&s, 0, 1, 64, 2.5, why, sizeof why), 1);
    KitSceneryItem it;
    kit_scenery_item(&s, 0, &it);
    CHECK_EQ_INT(it.descriptor, 1);
    CHECK_EQ_INT(it.orientation, 64);
    CHECK(fabs(it.height_m - 2.5) < 0.01 && fabs(it.x - 8.0) < 0.01);
    CHECK_EQ_INT(kit_scenery_set(&s, 0, 9, 0, 0, why, sizeof why), 0);
    CHECK(strstr(why, "descriptor") != NULL);
    CHECK_EQ_INT(kit_scenery_set(&s, 0, 1, 0, 500, why, sizeof why), 0);
    CHECK(strstr(why, "height") != NULL);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);
    CHECK_EQ_INT(history.count, 2);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);   /* nothing changed: no step */
    CHECK_EQ_INT(history.count, 2);
    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
    uint8_t *now = table("kit_scenery_d", &now_size);
    CHECK(now != NULL && now_size == one_size && memcmp(now, one, now_size) == 0);
    free(now);
    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
    now = table("kit_scenery_d", &now_size);
    CHECK(now != NULL && now_size == empty_size && memcmp(now, empty, now_size) == 0);
    free(now), free(one), free(empty);
    kit_road_history_free(&history);
    kit_scenery_close(&s);
}

/* the table changed by another program while the step is open: nothing is written over it and no step is kept; a fresh read carries on from it */
static void outside_change(void)
{
    static KitScenery s;
    static KitRoadHistory history;
    char why[200] = "", path[512];
    make_kit("kit_scenery_e", 1000);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_e", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 30.0, why, sizeof why), 0);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_add(&s, 0, 8.0, 60.0, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);   /* its own saves are not outside changes */

    size_t size = 0, now_size = 0;
    uint8_t *mine = table("kit_scenery_e", &size);
    ExchangeError err = { { 0 } };
    snprintf(path, sizeof path, "kit_scenery_e/stage1/road/scenery.tsv");
    CHECK(fsio_write_file(path, mine, size - 1, 1, &err));   /* theirs: the file without its last byte */
    CHECK_EQ_INT(kit_scenery_remove(&s, 0), 1);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 0);
    CHECK(strstr(why, "outside") != NULL);
    CHECK_EQ_INT(history.count, 2);
    uint8_t *now = table("kit_scenery_e", &now_size);
    CHECK(now != NULL && now_size == size - 1 && memcmp(now, mine, now_size) == 0);
    free(now), free(mine);

    CHECK_EQ_INT(kit_scenery_open("kit_scenery_e", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT(s.count, 2);
    CHECK_EQ_INT(kit_scenery_remove(&s, 0), 1);
    CHECK_EQ_INT(kit_scenery_commit(&s, &history, why, sizeof why), 1);
    kit_scenery_close(&s);
    kit_road_history_free(&history);
}

/* a road of more than 256 kinds: the editor places, changes and reads back a kind past 255, through the tables */
static void a_kind_past_255(void)
{
    static KitScenery s;
    char why[200] = "";
    make_kit("kit_scenery_wide", 1000);
    ExchangeError err = { { 0 } };
    size_t size = 0;
    uint8_t *tri = fsio_read_file("kit_scenery_wide/base/1/road.tri", &size, &err);
    CHECK(tri != NULL && track_scenery_room(&tri, &size, 300, 0, &err));
    CHECK(fsio_write_file("kit_scenery_wide/base/1/road.tri", tri, size, 1, &err));
    FileSet tables;
    fileset_init(&tables);
    CHECK(resource_export(tri, size, "road.tri", NULL, &tables, &err));
    CHECK(fsio_write_tree("kit_scenery_wide/stage1/road", &tables, 1, &err));
    fileset_free(&tables);
    free(tri);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_wide", 1, &s, why, sizeof why), 1);
    CHECK_EQ_INT((int)s.view.descriptor_count, 300);
    CHECK_EQ_INT(kit_scenery_add(&s, 299, 8.0, 120.0, why, sizeof why), 0);
    CHECK_EQ_INT(kit_scenery_add(&s, 43, 8.0, 30.0, why, sizeof why), 0);   /* 299's low byte */
    CHECK_EQ_INT(kit_scenery_save(&s, why, sizeof why), 1);
    CHECK_EQ_INT(kit_scenery_open("kit_scenery_wide", 1, &s, why, sizeof why), 1);
    KitSceneryItem it;
    CHECK(kit_scenery_item(&s, 0, &it));
    CHECK_EQ_INT(it.descriptor, 43);
    CHECK(kit_scenery_item(&s, 1, &it));
    CHECK_EQ_INT(it.descriptor, 299);
    CHECK_EQ_INT(kit_scenery_set(&s, 1, 260, it.orientation, it.height_m, why, sizeof why), 1);
    CHECK(kit_scenery_item(&s, 1, &it));
    CHECK_EQ_INT(it.descriptor, 260);
    kit_scenery_close(&s);
}

int main(void)
{
    a_kind_past_255();
    outside_change();
    set_and_undo();
    edits_round_trip();
    stands_on_the_ground();
    refusals();
    return TEST_REPORT();
}
