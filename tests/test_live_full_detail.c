/* port (live view): the track drawn at full detail (track_render_set_full): every node of the segments drawn has its row of points, however far from the camera and
 * whatever node a free camera turned about it stands on. The exe's levels of detail keep one node in four far off, and with it one node in four's baked light. */
#include "tests/exe_tables_install.h"
#include "formats/tri.h"
#include "game/race/track_render.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ONE = 0x10000, SEEN = 1458 };   /* the owner's node on City (CY1): in a shadow two nodes wide */

static TrackRender render;
static TrackArt art;

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL && fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

static int has_row(int32_t node)
{
    for (int i = 0; i < render.vertex_count; i++)
        if (render.vertex_node[i] == (uint32_t)node) return 1;
    return 0;
}

/* the camera's node so many segments behind SEEN's, and on each node of that segment: a free camera's own nearest node as it turns */
static void test_every_node_has_its_row(const Tri *tri)
{
    static const int BACK[] = { 2, 8, 20 };
    for (size_t d = 0; d < sizeof BACK / sizeof *BACK; d++)
        for (int turn = 0; turn < 3; turn++) {
            const int32_t camera = (SEEN / 4 - BACK[d]) * 4 + turn;
            track_render_build(&render, tri, &art, camera);
            int missing = 0;
            for (int32_t node = camera / 4 * 4; node < (camera / 4 + render.draw_segments) * 4; node++) missing += !has_row(node);
            if (missing != 0 || !has_row(SEEN)) fprintf(stderr, "camera node %d: %d nodes with no row, node %d %s\n", (int)camera, missing, SEEN, has_row(SEEN) ? "drawn" : "not drawn");
            CHECK_EQ_INT(missing, 0);
            CHECK(has_row(SEEN));
        }
}

/* the near plane treats the far road as the exe does, with its rows kept: past the fourth segment a point behind the camera is pushed to eight times the near plane */
static void test_the_far_road_is_pushed_as_far(const Tri *tri)
{
    View view;
    view_init(&view, 0, 0, 320, 200, 0x100, 0x100);
    const int32_t camera = SEEN / 4 * 4;
    track_render_build(&render, tri, &art, camera);
    TriNode at;
    CHECK_EQ_INT(tri_node(tri, (uint32_t)camera, &at), TRI_OK);
    const TrackCamera cam = { { at.position.x, at.position.y, at.position.z }, { ONE, 0, 0, 0, ONE, 0, 0, 0, ONE }, camera };
    DrawContext ctx = { &view, { 0, 0, 320, 200 }, 0, { 0, 0, 0x1999 }, { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL }, 0, 0 };
    track_render_transform(&render, &cam, &ctx);
    const int first = render.entries[(uint32_t)(camera / 4 + 4) & render.build.segment_mask].first;
    int nearer = 0;
    for (int i = first; i < render.vertex_count; i++) nearer += render.clamped[i][2] < ctx.near * 8;
    CHECK_EQ_INT(nearer, 0);
}

/* the race's own levels come back untouched */
static void test_the_race_is_as_before(const Tri *tri)
{
    static int32_t world[TRACK_MAX_VERTICES][3];
    track_render_set_full(&render, 0);
    render.build.first_node = -1;
    track_render_build(&render, tri, &art, SEEN - 80);
    const int count = render.vertex_count;
    CHECK(count > 0 && !has_row(SEEN + 1));
    memcpy(world, render.world, sizeof world);
    track_render_set_full(&render, 1);
    track_render_build(&render, tri, &art, SEEN - 80);
    CHECK(render.vertex_count > count);
    track_render_set_full(&render, 0);
    track_render_build(&render, tri, &art, SEEN - 80);
    CHECK_EQ_INT(render.vertex_count, count);
    CHECK(memcmp(world, render.world, (size_t)count * sizeof world[0]) == 0);
}

int main(int argc, char **argv)
{
    exe_tables_for_test();
    if (argc < 2) {
        fprintf(stderr, "usage: test_live_full_detail SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/CY1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    Tri tri;
    if (file == NULL || tri_open(&tri, file, size) != TRI_OK) {
        printf("skip live_full_detail (no %s)\n", path);
        free(file);
        return 77;
    }
    track_render_set_full(&render, 1);
    test_every_node_has_its_row(&tri);
    test_the_far_road_is_pushed_as_far(&tri);
    test_the_race_is_as_before(&tri);
    free(file);
    return TEST_REPORT();
}
