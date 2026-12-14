/* port (live view): the track's own polygons under the aim (view_pick_found_id), on a real track drawn by both passes: the exe's ahead and follow_behind's.
 * The expected place is worked out from the track's nodes, not from the draw's arrays: a point between two nodes, beside the centre line, is road of the
 * first one's row. */
#include "tests/exe_tables_install.h"
#include "formats/tri.h"
#include "game/race/track_render.h"
#include "game/viewer/follow_arm.h"
#include "game/viewer/follow_behind.h"
#include "game/viewer/view_pick.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 200, SHIFT_WORLD = 11, NEAR_Z = 62259 >> SHIFT_WORLD, EYE_HEIGHT = 0x60000, DRAW_SEGMENTS = 28, FOV = 70, FIRST_NODE = 56 };

static TrackRender render;
static TrackArt art;

static void all_textures(void)
{
    static const uint8_t texels[64 * 64];
    const TrackTexture t = { 1, 0, { .type = 0x7b, .width = 64, .height = 64, .payload = texels, .payload_size = sizeof texels } };
    for (int i = 0; i < TRACK_TEXTURE_SLOTS; i++)
        for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++) art.slots[i][v] = t;
    for (int i = 0; i < TRACK_SCENERY_TEXTURES; i++) art.scenery[i] = t;
}

static void note_uv(void *u, const FshEntry *t, const int32_t uv[8], const int32_t s[8]) { (void)u, (void)uv; view_pick_note(t, s); }
static void note_full(void *u, const FshEntry *t, const int32_t s[8]) { (void)u; view_pick_note(t, s); }
static void no_model(void *u, int m, const int32_t p[3], uint32_t h) { (void)u, (void)m, (void)p, (void)h; }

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

typedef struct {
    View view;
    TrackCamera cam;
    DrawContext ctx;
    int behind;   /* follow_behind's pass, the camera turned about */
} Shot;

static void shot_at(Shot *s, const Tri *tri, int32_t node, int behind)
{
    TriNode at;
    CHECK(tri_node(tri, (uint32_t)node, &at) == TRI_OK);
    view_init(&s->view, 0, 0, WIDTH, HEIGHT, FOV, FOV);
    s->behind = behind;
    s->cam = (TrackCamera){ { at.position.x, at.position.y + EYE_HEIGHT, at.position.z }, { 0 }, node };
    track_camera_matrix(0, (int32_t)at.orientation * 0x400 + (behind ? 0x800000 : 0), 0, 0, 0x10000, s->cam.matrix);
    s->ctx = (DrawContext){ &s->view, { 0, 0, WIDTH, HEIGHT }, SHIFT_WORLD, { 0, 0, 0x1999 },
                            { NULL, note_uv, note_full, note_full, no_model, NULL, NULL, NULL, NULL }, NEAR_Z, 0 };
}

/* the frame drawn with the aim at (x, y), and what it is on */
static ViewPickId pick(Shot *s, const Tri *tri, int x, int y)
{
    view_pick_pointer(x, y, WIDTH, HEIGHT);
    view_pick_frame_start(&s->view, &art, WIDTH, HEIGHT);
    track_render_set_reach(&render, DRAW_SEGMENTS);
    track_render_build(&render, tri, &art, s->cam.node);
    follow_arm_window(&render, follow_arm_segments());
    track_render_build(&render, tri, &art, s->cam.node);
    track_render_transform(&render, &s->cam, &s->ctx);
    if (s->behind) {
        const FollowArm arm = { &render, &s->cam, &s->ctx, tri_is_circuit(tri), 0, 0, 0 };
        follow_behind_draw(&arm, follow_arm_segments(), render.draw_segments - 2);
    } else track_render_draw(&render, &s->cam, &s->ctx, 0, 0);
    ViewPickId id;
    view_pick_found_id(&id);
    return id;
}

/* the screen point between nodes `node` and `node + 1`, `side` metres off the centre line; 0 when off the picture */
static int between(Shot *s, const Tri *tri, int32_t node, double side, int32_t screen[2])
{
    TriNode a, b;
    CHECK(tri_node(tri, (uint32_t)node, &a) == TRI_OK && tri_node(tri, (uint32_t)node + 1, &b) == TRI_OK);
    const double dx = (double)b.position.x - a.position.x, dz = (double)b.position.z - a.position.z;
    const double length = hypot(dx, dz);
    const int32_t world[3] = { (int32_t)(((double)a.position.x + b.position.x) / 2 + side * 65536.0 * dz / length),
                               (int32_t)(((double)a.position.y + b.position.y) / 2),
                               (int32_t)(((double)a.position.z + b.position.z) / 2 - side * 65536.0 * dx / length) };
    int32_t camera[3];
    track_point_screen(&s->cam, &s->ctx, world, camera, screen);
    return camera[2] > NEAR_Z && screen[0] > 0 && screen[0] < WIDTH && screen[1] > 0 && screen[1] < HEIGHT;
}

/* the road a few nodes off, on either side of the centre line: the row and two strips that differ */
static void test_the_road(const Tri *tri, int behind)
{
    int judged = 0, missed = 0, one_column = 0;
    for (int32_t cam = FIRST_NODE; cam < FIRST_NODE + 240; cam += 12) {
        Shot s;
        shot_at(&s, tri, cam, behind);
        for (int32_t away = 3; away <= 12; away += 3) {
            const int32_t node = behind ? cam - away - 1 : cam + away;
            int column[2] = { -1, -2 };
            for (int k = 0; k < 2; k++) {
                int32_t p[2];
                if (!between(&s, tri, node, k ? 1.0 : -1.0, p)) continue;
                const ViewPickId id = pick(&s, tri, p[0], p[1]);
                judged++;
                if (id.kind != VIEW_PICK_ID_ROAD || id.node > node || id.node < node - 3 || id.column < 0 || id.column > 9) missed++;
                else column[k] = id.column;
            }
            one_column += column[0] == column[1];
        }
    }
    if (missed * 10 > judged || one_column != 0) fprintf(stderr, "%s: %d of %d road points missed, %d rows with one column for both sides\n", behind ? "behind" : "ahead", missed, judged, one_column);
    CHECK(judged >= 80);
    CHECK(missed * 10 <= judged);   /* a crest or a bend hides one now and then */
    CHECK_EQ_INT(one_column, 0);
}

/* the sky is nothing; a fence and a board are found somewhere along the road, with their place */
static void test_the_sky_a_fence_and_an_object(const Tri *tri)
{
    int skies = 0, fences = 0, objects = 0, wrong = 0;
    for (int32_t cam = FIRST_NODE; cam < FIRST_NODE + 400 && (skies == 0 || fences == 0 || objects == 0); cam += 16) {
        Shot s;
        shot_at(&s, tri, cam, 0);
        skies += pick(&s, tri, WIDTH / 2, 1).kind == VIEW_PICK_ID_NONE;
        for (int y = 40; y < HEIGHT; y += 12)
            for (int x = 4; x < WIDTH; x += 12) {
                const ViewPickId id = pick(&s, tri, x, y);
                const int in_reach = id.node >= cam - 8 && id.node <= cam + 4 * (DRAW_SEGMENTS + 1);
                if (id.kind == VIEW_PICK_ID_FENCE) {
                    fences++;
                    wrong += !in_reach || id.column < 1 || id.column > 10;
                } else if (id.kind == VIEW_PICK_ID_OBJECT) {
                    objects++;
                    const uint8_t *record = id.object >= 0 && (uint32_t)id.object < tri->scenery_count ? tri->data + tri->scenery_offset + (size_t)id.object * TRI_SCENERY_SIZE : NULL;
                    wrong += !in_reach || record == NULL || (record[0] | record[1] << 8 | record[2] << 16 | (int32_t)record[3] << 24) != id.node;
                }
            }
    }
    if (wrong != 0) fprintf(stderr, "skies %d, fence points %d, object points %d, wrong %d\n", skies, fences, objects, wrong);
    CHECK(skies > 0);
    CHECK(fences > 0);
    CHECK(objects > 0);
    CHECK_EQ_INT(wrong, 0);
}

int main(int argc, char **argv)
{
    exe_tables_for_test();
    if (argc < 2) return 77;
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/AL1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *data = read_file(path, &size);
    Tri tri;
    CHECK(data != NULL && tri_open(&tri, data, size) == TRI_OK);
    if (data == NULL) return TEST_REPORT();
    all_textures();
    view_pick_set(1);
    test_the_road(&tri, 0);
    test_the_road(&tri, 1);
    test_the_sky_a_fence_and_an_object(&tri);
    free(data);
    return TEST_REPORT();
}
