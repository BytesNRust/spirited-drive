/* port (port_follow_camera): the arm asks the sink for the cars of every row once, none skipped. The pass draws the rows behind the
 * camera's segment with the cars lagging five rows after their polygons and the rows from it on as the exe's, and a row at the join
 * of the two was in neither: a car standing on it was not drawn, and with the camera across the road it passed the lens in view. */
#include "tests/exe_tables_install.h"
#include "formats/tri.h"
#include "formats/tri_reverse.h"
#include "game/race/track_wall.h"
#include "game/race/track_cache.h"
#include "game/race/track_render.h"
#include "game/viewer/follow_arm.h"
#include "game/viewer/follow_behind.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ONE = 0x10000, DRAW_SEGMENTS = 28, MAX_CALLS = 1024, CAMERA_SEGMENT = 14 };

static int32_t called[MAX_CALLS];
static int calls;

static void draw_cars(void *user, int32_t node)
{
    (void)user;
    if (calls < MAX_CALLS) called[calls++] = node;
}

static int32_t drawn_polygons, drawn_objects, drawn_models;
static void nothing_uv(void *u, const FshEntry *t, const int32_t uv[8], const int32_t s[8]) { (void)u, (void)t, (void)uv, (void)s; drawn_polygons++; }
static void nothing_full(void *u, const FshEntry *t, const int32_t s[8]) { (void)u, (void)t, (void)s; drawn_objects++; }
static void nothing_model(void *u, int m, const int32_t p[3], uint32_t h) { (void)u, (void)m, (void)p, (void)h; drawn_models++; }
static void nothing_skid(void *u, int32_t r, const int32_t s[2], const int32_t t[2]) { (void)u, (void)r, (void)s, (void)t; }

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL &&
        fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

static TrackRender render;
static TrackArt art;

/* how many times `row` was asked for */
static int times(int32_t row)
{
    int n = 0;
    for (int i = 0; i < calls; i++) n += called[i] == row;
    return n;
}

/* the arm from camera node `node`, the camera facing `yaw` (0: along the road's way in this matrix, 1 turned about) */
static void pass(const Tri *tri, int32_t node, int turned)
{
    View view;
    view_init(&view, 0, 0, 320, 200, 0x100, 0x100);
    TrackCamera cam = { { 0, 0, 0 }, { ONE, 0, 0, 0, ONE, 0, 0, 0, ONE }, node };
    if (turned) cam.matrix[0] = cam.matrix[8] = -ONE;
    DrawContext ctx = { &view, { 0, 0, 320, 200 }, 0, { 0, 0, 0x1999 },
                        { NULL, nothing_uv, nothing_full, nothing_full, nothing_model, draw_cars, nothing_skid, NULL, NULL }, 0, 0 };
    track_render_set_reach(&render, DRAW_SEGMENTS);
    track_render_build(&render, tri, &art, node);
    follow_arm_window(&render, follow_arm_segments());
    track_render_build(&render, tri, &art, node);
    track_render_transform(&render, &cam, &ctx);
    const FollowArm arm = { &render, &cam, &ctx, tri_is_circuit(tri), 0, 0, 0 };
    calls = 0;
    drawn_polygons = drawn_objects = drawn_models = 0;
    follow_behind_draw(&arm, follow_arm_segments(), render.draw_segments - 2);
}

static void test_every_row_near_the_camera_once(const Tri *tri)
{
    for (int turned = 0; turned < 2; turned++)
        for (int node = 4 * CAMERA_SEGMENT; node < 4 * CAMERA_SEGMENT + 4; node++) {
            pass(tri, node, turned);
            CHECK(calls > 40);
            for (int32_t row = 4 * CAMERA_SEGMENT - 8; row <= 4 * CAMERA_SEGMENT + 12; row++) {
                if (times(row) != 1) fprintf(stderr, "node %d turned %d: row %d asked for %d times\n", node, turned, row, times(row));
                CHECK_EQ_INT(times(row), 1);
            }
        }
}

/* the scenery on the rows behind the camera, which cross the lap seam when the camera is near the start of a circuit: the run of records goes
 * round the ring (..., 510, 511, 0, 1, ...) and every one of those in the rows drawn is drawn; the records past the seam were skipped (a fifth of them lie on rows the pass does not reach, at the far end) */
static void test_the_scenery_across_the_seam(const Tri *tri)
{
    for (int node = 0; node < 40; node += 3) {
        pass(tri, node, 1);
        int32_t runs, drawn;
        follow_behind_runs(&runs, &drawn);
        if (drawn * 5 < runs * 4) fprintf(stderr, "node %d: %d of %d scenery records drawn\n", node, drawn, runs);
        CHECK(runs > 20);
        CHECK(drawn * 5 >= runs * 4);
    }
}

/* the key puts a node by its distance on from the range's first, round the ring */
static void test_run_key(void)
{
    CHECK_EQ_INT(follow_behind_lower_node(10, 0), 36);
    CHECK_EQ_INT(follow_behind_lower_node(0, 0), 0);    /* no segment before the first of an open track */
    CHECK_EQ_INT(follow_behind_lower_node(0, 1), -4);   /* a circuit's ring wraps it */
    CHECK_EQ_INT(follow_behind_run_key(508, 508, 511), 0);
    CHECK_EQ_INT(follow_behind_run_key(511, 508, 511), 3);
    CHECK_EQ_INT(follow_behind_run_key(0, 508, 511), 4);
    CHECK_EQ_INT(follow_behind_run_key(35, 508, 511), 39);
    CHECK_EQ_INT(follow_behind_run_key(500, 508, 511), 504);   /* the record before the range's first: the far end of the ring */
}

/* the rear mirror's road. A point of the road behind the camera is projected, and some quad of the pass has to cover it: on a reversed circuit
 * with its rows read as the forward ones (reverse_rows) the mirror's facing test took each polygon's side from the table, not the turned one, and
 * dropped the road: the mirror showed bare ground */
enum { SHIFT_WORLD = 11, MIRROR_NEAR = 62259 >> SHIFT_WORLD, EYE_HEIGHT = 0x18000, ROAD_BEHIND = 8, MIRROR_FOV = 70 };

static int32_t road_point[2];
static int road_covered;

static int in_triangle(const int32_t *a, const int32_t *b, const int32_t *c, const int32_t p[2])
{
    const int32_t *const v[3] = { a, b, c };
    int below = 0, above = 0;
    for (int i = 0; i < 3; i++) {
        const int32_t *s = v[i], *e = v[(i + 1) % 3];
        const int64_t side = (int64_t)(e[0] - s[0]) * (p[1] - s[1]) - (int64_t)(e[1] - s[1]) * (p[0] - s[0]);
        below |= side < 0, above |= side > 0;
    }
    return !(below && above);
}

static void cover(const int32_t s[8])
{
    road_covered |= in_triangle(&s[0], &s[2], &s[4], road_point) || in_triangle(&s[0], &s[4], &s[6], road_point);
}
static void cover_uv(void *u, const FshEntry *t, const int32_t uv[8], const int32_t s[8]) { (void)u, (void)t, (void)uv; cover(s); }
static void cover_full(void *u, const FshEntry *t, const int32_t s[8]) { (void)u, (void)t; cover(s); }

/* every texture slot present, so no polygon is left out for want of one */
static TrackArt all_textures(void)
{
    static const uint8_t texels[64 * 64];
    static TrackArt a;
    for (int i = 0; i < TRACK_TEXTURE_SLOTS; i++)
        for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++)
            a.slots[i][v] = (TrackTexture){ 1, 0, { .type = 0x7b, .width = 64, .height = 64, .payload = texels, .payload_size = sizeof texels } };
    return a;
}

/* the mirror's pass from `node`, looking back: 1 when the road ROAD_BEHIND nodes behind is covered, 0 when not, -1 when a bend or a crest puts it
 * off the picture */
static int mirror_road(const Tri *tri, const TrackArt *textures, int32_t node)
{
    TriNode at, back;
    CHECK(tri_node(tri, (uint32_t)node, &at) == TRI_OK && tri_node(tri, (uint32_t)(node - ROAD_BEHIND), &back) == TRI_OK);
    View view;
    view_init(&view, 0, 0, 320, 200, MIRROR_FOV, MIRROR_FOV);
    TrackCamera cam = { { at.position.x, at.position.y + EYE_HEIGHT, at.position.z }, { 0 }, node };
    track_camera_rear_matrix(0, (int32_t)at.orientation * 0x400, 0, cam.matrix);
    DrawContext ctx = { &view, { 0, 0, 320, 200 }, SHIFT_WORLD, { 0, 0, 0x1999 },
                        { NULL, cover_uv, cover_full, cover_full, NULL, NULL, NULL, NULL, NULL }, MIRROR_NEAR, 0 };
    track_render_set_reach(&render, DRAW_SEGMENTS);
    track_render_build(&render, tri, textures, node);
    follow_arm_window(&render, follow_arm_segments());
    track_render_build(&render, tri, textures, node);
    track_render_transform(&render, &cam, &ctx);
    const int32_t world[3] = { back.position.x, back.position.y, back.position.z };
    int32_t camera[3];
    track_point_screen(&cam, &ctx, world, camera, road_point);
    if (!(camera[2] > MIRROR_NEAR && road_point[0] > 0 && road_point[0] < 320 && road_point[1] > 0 && road_point[1] < 200)) return -1;
    road_covered = 0;
    const FollowArm arm = { &render, &cam, &ctx, tri_is_circuit(tri), 0, 0, 1 };
    follow_behind_draw(&arm, 6, 0);
    return road_covered;
}

/* round the lap: a bend or a crest hides the point now and then, either way round (a few in a hundred), so one in ten may miss */
static void test_the_mirror_road(const Tri *tri, const char *name, const char *what)
{
    static TrackArt textures;
    textures = all_textures();
    memset(&render, 0, sizeof render);
    int judged = 0, missed = 0;
    for (int32_t node = 4 * CAMERA_SEGMENT; node < (int32_t)tri->ring_nodes - 40; node += 3) {
        const int covered = mirror_road(tri, &textures, node);
        if (covered < 0) continue;
        judged++, missed += !covered;
    }
    if (missed * 10 > judged) fprintf(stderr, "%s %s: no road in the mirror at %d of %d places\n", name, what, missed, judged);
    CHECK(judged >= 100);
    CHECK(missed * 10 <= judged);
}

/* forwards, and the other way round with the rows as the exe's reverse leaves them and as the forward ones */
static void test_the_mirror_both_ways(const Tri *tri, const uint8_t *file, size_t size, const char *name)
{
    test_the_mirror_road(tri, name, "forwards");
    uint8_t *turned = malloc(size);
    const TriReverseOptions options = { 1, NULL, 0 };
    Tri reversed;
    CHECK(turned != NULL && tri_reverse_with(file, size, turned, &options) == TRI_OK && tri_open(&reversed, turned, size) == TRI_OK);
    track_wall_set_inner(1);
    for (int rows = 0; rows < 2; rows++) {
        track_wall_set_rows(rows);
        test_the_mirror_road(&reversed, name, rows ? "reversed, rows as forward" : "reversed");
    }
    track_wall_set_inner(0), track_wall_set_rows(0);
    memset(&render, 0, sizeof render);
    free(turned);
}

/* Rusty Springs and Burnt Sienna: the circuits, whose lap seam the arm crosses */
static const char *const TRACKS[] = { "TR1", "TR6" };

int main(int argc, char **argv)
{
    exe_tables_for_test();
    if (argc < 2) {
        fprintf(stderr, "usage: test_follow_behind_rows SIMDATA_DIR\n");
        return 2;
    }
    test_run_key();
    for (size_t t = 0; t < sizeof TRACKS / sizeof *TRACKS; t++) {
        char path[512];
        snprintf(path, sizeof path, "%s/MISC/%s.TRI", argv[1], TRACKS[t]);
        size_t size = 0;
        uint8_t *file = read_file(path, &size);
        Tri tri;
        if (file == NULL || tri_open(&tri, file, size) != TRI_OK) {
            printf("skip follow_behind_rows (no %s)\n", path);
            free(file);
            continue;
        }
        memset(&render, 0, sizeof render);
        test_every_row_near_the_camera_once(&tri);
        test_the_scenery_across_the_seam(&tri);
        test_the_mirror_both_ways(&tri, file, size, TRACKS[t]);
        free(file);
    }
    return TEST_REPORT();
}
