/* The road's near plane (track_render_near): the exe's 004c52c0 >> shift, and the port's scale for a wider field.
 * The near rows at the start of a road that is no circuit: they end there. */
#include "game/race/track_geometry.h"
#include "game/race/track_near.h"
#include "game/race/track_render.h"
#include "game/race/track_tables.h"
#include "test.h"

static void no_cars(void *ctx, int32_t node) { (void)ctx; (void)node; }
static void no_skids(void *ctx, int32_t node, int32_t row, const int32_t s[2], const int32_t t[2]) { (void)ctx; (void)node; (void)row; (void)s; (void)t; }

/* The camera on the first segment of a road that is no circuit, the walk past its only object (node -1): the row's node goes
 * one back to -1 too, which is no object's (an imported track's Live view hung there). */
static void first_segment(void)
{
    enum { POINTS = 16 * TRACK_ROW_POINTS };
    static int32_t camera[POINTS][3], screen[POINTS][2];
    static uint8_t cache[64 * 32], quarter, records[TRACK_WALK_RECORD_SIZE], descriptors[TRACK_WALK_RECORD_SIZE];
    static TrackSegmentEntry segment = { 0 };
    TrackObjectWalk walk = { 0 };
    walk.records = records;
    walk.descriptors = descriptors;
    walk.record_count = 1;
    walk.node = -1;
    walk.node_mask = 0xffffffffu;
    records[0] = 5;
    TRACK_LODS[0].first_polygon = 0;
    TRACK_LODS[0].polygon_count = 1;
    TRACK_POLYGONS[0].rows_done = 4;   /* the segment's four rows: the row's node goes from 3 to -1 */
    TrackObjectDraw objects = { 0 };
    objects.walk = &walk;
    ViewLayout layout = { 0 };
    MirrorBounds bounds;
    TrackFarInputs far = { 0 };
    far.segments = &segment;
    far.cache = cache;
    far.vertex_count = POINTS / 2;
    far.fence.screen = screen;
    far.fence.camera = camera;
    far.objects = &objects;
    far.quarter = &quarter;
    const TrackFarOps far_ops = { .cars = no_cars };
    const TrackNearOps ops = { .skids = no_skids };
    const TrackNearInputs in = { .far = &far, .layout = &layout, .bounds = &bounds };
    track_near_draw(&far_ops, &ops, &in, 1, 0);
    CHECK_EQ_INT(walk.node, -1);
}

int main(void)
{
    first_segment();
    DrawContext ctx = { 0 };
    ctx.world_shift = 3;
    CHECK_EQ_INT(track_render_near(&ctx), 62259 >> 3);
    ctx.port_near_scale = 65536;
    CHECK_EQ_INT(track_render_near(&ctx), 62259 >> 3);
    ctx.port_near_scale = 32768;
    CHECK_EQ_INT(track_render_near(&ctx), 31129 >> 3);
    ctx.port_near_scale = 45889;
    CHECK_EQ_INT(track_render_near(&ctx), (int32_t)((int64_t)62259 * 45889 >> 16) >> 3);
    return TEST_REPORT();
}
