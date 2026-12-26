/* The draw distance's bounds (race_detail.h): 8..0x1c as the exe holds them, and the port's ceiling for "ultra". */
#include "game/race/race_detail.h"
#include "game/race/track_build.h"
#include "game/race/track_object_draw.h"
#include "game/race/track_object_walk.h"
#include "test.h"

#include <string.h>

/* 0044a804's limit: a run past 0xb4 objects draws none, unless the ultra distance raised it */
static void walk_limit(void)
{
    enum { RECORDS = 256, RUN = 200 };
    static uint8_t records[RECORDS * TRACK_WALK_RECORD_SIZE], descriptors[TRACK_WALK_RECORD_SIZE];
    memset(records, 0, sizeof records);
    for (int k = 0; k < RECORDS; k++) records[k * TRACK_WALK_RECORD_SIZE] = (uint8_t)k;
    TrackObjectWalk w = { .descriptors = descriptors, .records = records, .record_count = RECORDS, .count = RUN,
                          .vertex_count = 7 };
    track_objects_from_last(&w);
    CHECK_EQ_INT(w.count, 0);
    CHECK_EQ_INT(w.node, -1);
    w = (TrackObjectWalk){ .descriptors = descriptors, .records = records, .record_count = RECORDS, .count = RUN,
                           .vertex_count = 7, .max_objects = TRACK_WALK_MAX_OBJECTS * 2 };
    track_objects_from_last(&w);
    CHECK_EQ_INT(w.count, RUN);
    CHECK_EQ_INT(w.cursor, RUN - 1);
    CHECK_EQ_INT(w.node, RUN - 1);
}

/* a road of more than 256 kinds: the walk and the draw take a record's kind from +4 and +6, the model from the descriptor's +2 and +3 */
static int32_t drawn_model;
static void keep_model(void *user, int32_t model, const int32_t position[3], int32_t angle)
{
    (void)user, (void)position, (void)angle;
    drawn_model = model;
}

static void walk_two_byte_kinds(void)
{
    enum { KINDS = 300, KIND = 299 };
    static uint8_t records[2 * TRACK_WALK_RECORD_SIZE], descriptors[KINDS * TRACK_WALK_RECORD_SIZE], nodes[64 * TRACK_BUILD_NODE_SIZE];
    records[0] = 1, records[TRACK_WALK_RECORD_SIZE] = 9;
    for (int k = 0; k < 2; k++) records[k * TRACK_WALK_RECORD_SIZE + 4] = KIND & 0xff, records[k * TRACK_WALK_RECORD_SIZE + 6] = KIND >> 8;
    uint8_t *const d = descriptors + KIND * TRACK_WALK_RECORD_SIZE;
    d[1] = 1, d[2] = 280 & 0xff, d[3] = 280 >> 8;   /* a model: one point */
    TrackObjectWalk w = { .descriptors = descriptors, .records = records, .record_count = 2, .count = 2, .vertex_count = 2,
                          .node_mask = 63, .kinds = KINDS };
    track_objects_back_to(&w, 5);
    CHECK_EQ_INT(w.cursor, 0);
    CHECK_EQ_INT(w.vertex_cursor, 1);   /* the record passed gave back its kind's one point */
    static const int32_t world[4][3];
    TrackObjectDraw draw = { .walk = &w, .nodes = nodes, .object_world = world, .object_capacity = 4, .ops = { .model = keep_model } };
    track_object_draw(&draw, 0, 1);
    CHECK_EQ_INT(drawn_model, 280);
}

int main(void)
{
    walk_limit();
    walk_two_byte_kinds();
    int32_t p = -1;
    race_detail_request(100, &p);
    CHECK_EQ_INT(p, 0x1c);
    race_detail_request(3, &p);
    CHECK_EQ_INT(p, 8);
    race_detail_request(0xe, &p);
    CHECK_EQ_INT(p, 0xe);
    race_detail_step(1, 0x1c, &p);
    CHECK_EQ_INT(p, 0x1c);
    race_detail_step(-1, 8, &p);
    CHECK_EQ_INT(p, 8);

    race_detail_set_ceiling(DRAW_SEGMENTS_ULTRA);
    race_detail_request(100, &p);
    CHECK_EQ_INT(p, DRAW_SEGMENTS_ULTRA);
    race_detail_request(0x1d, &p);
    CHECK_EQ_INT(p, 0x1d);
    race_detail_step(1, 0x1c, &p);
    CHECK_EQ_INT(p, 0x1d);
    race_detail_step(1, DRAW_SEGMENTS_ULTRA, &p);
    CHECK_EQ_INT(p, DRAW_SEGMENTS_ULTRA);
    race_detail_request(3, &p);
    CHECK_EQ_INT(p, 8);

    /* a ceiling past what the track's cache window holds, or under the exe's, is the exe's */
    race_detail_set_ceiling(DRAW_SEGMENTS_ULTRA + 1);
    race_detail_request(100, &p);
    CHECK_EQ_INT(p, 0x1c);
    race_detail_set_ceiling(DRAW_SEGMENTS_ULTRA);
    race_detail_set_ceiling(0);
    race_detail_request(100, &p);
    CHECK_EQ_INT(p, 0x1c);
    return TEST_REPORT();
}
