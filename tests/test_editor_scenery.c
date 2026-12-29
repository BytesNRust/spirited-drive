/* The objects beside an own track's road (M9): trace.json's "scenery" list, version 7. */
#include "build.h"
#include "formats/chunk.h"
#include "formats/fam_build.h"
#include "formats/png.h"
#include "project_art.h"
#include "formats/track_frame.h"
#include "formats/tri.h"
#include "formats/zip.h"
#include "project.h"
#include "scenery_ops.h"
#include "app.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

static const char *get(const char *path)
{
    static char text[4096];
    FILE *f = fopen(path, "rb");
    text[0] = '\0';
    CHECK(f != NULL);
    if (f == NULL) return text;
    text[fread(text, 1, sizeof text - 1, f)] = '\0';
    fclose(f);
    return text;
}

static void release(Trace *t)
{
    free(t->points), free(t->keys), free(t->scenery);
}

#define DIR_NAME "scenery_project"
#define TRACE_FILE DIR_NAME "/trace.json"
#define POINTS "\"points\": [[0, 0], [0, 400], [0, 800], [0, 1200], [0, 1600]]"

static void open_fails(const char *scenery, const char *word)
{
    char text[1024], why[256] = "";
    snprintf(text, sizeof text, "{\"version\": 7, \"width\": 40.0, %s, \"scenery\": [%s]}\n", POINTS, scenery);
    put(TRACE_FILE, text);
    Project p;
    Trace t;
    CHECK(!project_open(DIR_NAME, &p, &t, why, sizeof why));
    CHECK(strstr(why, word) != NULL);
}

/* the road, its objects and Build, with the generic art: the zip's road file has them, standing at their nodes with the art's sizes */
static void test_build(const char *generic)
{
    char why[512] = "", zip[1024] = "";
    CHECK(project_create("scenery_build", "scenery-build", generic, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open("scenery_build", &p, &t, why, sizeof why));
    free(t.scenery);
    t.scenery = calloc(2, sizeof *t.scenery);
    t.scenery[0] = (TrackSceneryItem){ .node = 20, .side_m = 9, .picture = 0 };   /* the pine, 64 x 128 px */
    t.scenery[1] = (TrackSceneryItem){ .node = 30, .side_m = -7, .picture = 5 };   /* the sign, 32 x 32 px */
    t.scenery_count = 2;
    CHECK(project_save_trace("scenery_build", &t, why, sizeof why));
    if (!build_project("scenery_build", &p, &t, zip, sizeof zip, why, sizeof why)) {
        fprintf(stderr, "%s\n", why);
        CHECK(0);
    } else {
        FILE *f = fopen(zip, "rb");
        static uint8_t bytes[8 << 20];
        const size_t size = f != NULL ? fread(bytes, 1, sizeof bytes, f) : 0;
        if (f != NULL) fclose(f);
        ZipArchive z;
        CHECK_EQ_INT(zip_open(bytes, size, &z), ZIP_OK);
        int roads = 0;
        for (size_t i = 0; i < z.count; ++i) {
            const size_t n = strlen(z.entries[i].name);
            if (n < 4 || strcmp(z.entries[i].name + n - 4, ".TRI") != 0) continue;
            ++roads;
            uint8_t *tri = NULL;
            size_t len = 0;
            CHECK_EQ_INT(zip_extract(&z, i, &tri, &len), ZIP_OK);
            Tri view;
            CHECK_EQ_INT(tri_open(&view, tri, len), TRI_OK);
            CHECK_EQ_INT(view.scenery_count, 2);
            TriScenery s;
            TriDescriptor d;
            CHECK(tri_scenery(&view, 1, &s) == TRI_OK && s.node == 30 && s.descriptor == 5 && s.x == -7 * 256);
            CHECK(tri_descriptor(&view, 0, &d) == TRI_OK && d.width == 4 && d.height == 8);
            CHECK(tri_descriptor(&view, 5, &d) == TRI_OK && d.width == 2 && d.height == 2);
            /* the road file made in memory, as the live view makes it at each edit, is Build's */
            TrackSceneryPicture pictures[TRACK_SCENERY_PICTURES_MAX];
            const int count = build_scenery_pictures(&p, "scenery_build", pictures, TRACK_SCENERY_PICTURES_MAX, why, sizeof why);
            CHECK(count > 5);
            uint8_t *live = NULL;
            size_t live_len = 0;
            CHECK(build_road_tri(&t, pictures, count, &live, &live_len, why, sizeof why));
            CHECK_EQ_INT((int)live_len, (int)len);
            if (live != NULL && live_len == len) CHECK_MEM(live, tri, len);
            free(live);
            free(tri);
        }
        CHECK_EQ_INT(roads, 1);
        zip_close(&z);
    }
    /* an object past the road, or a picture the art lacks, is said and not built */
    t.scenery[0].node = 2399;
    CHECK(!build_project("scenery_build", &p, &t, zip, sizeof zip, why, sizeof why) && strstr(why, "node") != NULL);
    t.scenery[0].node = 20, t.scenery[0].picture = 40;
    CHECK(!build_project("scenery_build", &p, &t, zip, sizeof zip, why, sizeof why) && strstr(why, "picture") != NULL);
    release(&t);
}

/* a textured 2 x 2 m wall in `dir`: wall.obj, wall.mtl, wall.png */
static void write_wall(const char *dir)
{
    char png_path[256], mtl_path[256], obj_path[256];
    snprintf(png_path, sizeof png_path, "%s/wall.png", dir);
    snprintf(mtl_path, sizeof mtl_path, "%s/wall.mtl", dir);
    snprintf(obj_path, sizeof obj_path, "%s/wall.obj", dir);
    uint8_t red[16 * 16 * 4], *png = NULL;
    for (int i = 0; i < 16 * 16; ++i) red[4 * i] = 200, red[4 * i + 1] = 40, red[4 * i + 2] = 40, red[4 * i + 3] = 255;
    size_t png_len = 0;
    CHECK(png_write_rgba(red, 16, 16, &png, &png_len) == PNG_OK);
    FILE *picture = fopen(png_path, "wb");
    CHECK(picture != NULL && fwrite(png, 1, png_len, picture) == png_len);
    if (picture != NULL) fclose(picture);
    free(png);
    put(mtl_path, "newmtl wall\nmap_Kd wall.png\n");
    put(obj_path, "mtllib wall.mtl\nv -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl wall\nf 1/1 2/2 3/3 4/4\n");
}

/* a model of the author's own on a from-scratch track: kept in the project the way a track kit keeps one, in the art Build packs, placed like a picture */
static void test_model(const char *generic)
{
    char why[512] = "", zip[1024] = "";
    for (int k = 0; k < TRACK_SCENERY_MODELS_MAX; ++k) {   /* the models a run before this one left */
        char old[64];
        snprintf(old, sizeof old, "scenery_model/stage1/objects/%02d.pair", k);
        (void)remove(old);
    }
    CHECK(project_create("scenery_model", "scenery-model", generic, why, sizeof why));
    Project p;
    Trace t;
    CHECK(project_open("scenery_model", &p, &t, why, sizeof why));
    write_wall("scenery_model");
    TrackSceneryPicture pictures[TRACK_SCENERY_PICTURES_MAX];
    CHECK_EQ_INT(project_art_add_model("scenery_model", generic, "scenery_model/none.obj", why, sizeof why), -1);
    CHECK(why[0] != '\0');
    const int plain = build_scenery_pictures(&p, "scenery_model", pictures, TRACK_SCENERY_PICTURES_MAX, why, sizeof why);
    CHECK(plain > 5 && plain <= TRACK_SCENERY_BITMAPS_MAX);
    CHECK_EQ_INT(project_art_add_model("scenery_model", generic, "scenery_model/wall.obj", why, sizeof why), TRACK_SCENERY_BITMAPS_MAX);
    CHECK_EQ_INT(project_art_add_model("scenery_model", generic, "scenery_model/wall.obj", why, sizeof why), TRACK_SCENERY_BITMAPS_MAX + 1);
    const int count = build_scenery_pictures(&p, "scenery_model", pictures, TRACK_SCENERY_PICTURES_MAX, why, sizeof why);
    CHECK_EQ_INT(count, TRACK_SCENERY_BITMAPS_MAX + 2);
    CHECK(pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model > pictures[TRACK_SCENERY_BITMAPS_MAX].model && pictures[TRACK_SCENERY_BITMAPS_MAX].model > 0);
    free(t.scenery);
    t.scenery = calloc(1, sizeof *t.scenery);
    t.scenery[0] = (TrackSceneryItem){ .node = 20, .side_m = 9, .picture = TRACK_SCENERY_BITMAPS_MAX + 1 };
    t.scenery_count = 1;
    CHECK(project_save_trace("scenery_model", &t, why, sizeof why));
    release(&t);
    CHECK(project_open("scenery_model", &p, &t, why, sizeof why));
    CHECK_EQ_INT(t.scenery[0].picture, TRACK_SCENERY_BITMAPS_MAX + 1);
    if (!build_project("scenery_model", &p, &t, zip, sizeof zip, why, sizeof why)) {
        fprintf(stderr, "%s\n", why);
        CHECK(0);
    } else {
        FILE *f = fopen(zip, "rb");
        static uint8_t bytes[8 << 20];
        const size_t size = f != NULL ? fread(bytes, 1, sizeof bytes, f) : 0;
        if (f != NULL) fclose(f);
        ZipArchive z;
        CHECK_EQ_INT(zip_open(bytes, size, &z), ZIP_OK);
        int roads = 0, arts = 0;
        for (size_t i = 0; i < z.count; ++i) {
            const size_t n = strlen(z.entries[i].name);
            if (n < 4) continue;
            uint8_t *data = NULL;
            size_t len = 0;
            if (strcmp(z.entries[i].name + n - 4, ".TRI") == 0) {
                ++roads;
                CHECK_EQ_INT(zip_extract(&z, i, &data, &len), ZIP_OK);
                Tri view;
                CHECK_EQ_INT(tri_open(&view, data, len), TRI_OK);
                TriScenery s;
                TriDescriptor d;
                CHECK(tri_scenery(&view, 0, &s) == TRI_OK && s.descriptor == TRACK_SCENERY_BITMAPS_MAX + 1);
                CHECK(tri_descriptor(&view, TRACK_SCENERY_BITMAPS_MAX + 1, &d) == TRI_OK && d.model == pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model - 1);
            } else if (strcmp(z.entries[i].name + n - 4, ".FAM") == 0) {
                ++arts;
                CHECK_EQ_INT(zip_extract(&z, i, &data, &len), ZIP_OK);
                Chunk root, objects;
                CHECK(chunk_open(&root, data, len) == CHUNK_OK && chunk_child(&root, FAM_CHILD_OBJECTS, &objects) == CHUNK_OK);
                CHECK_EQ_INT((int)objects.count, pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model);
            }
            free(data);
        }
        CHECK_EQ_INT(roads, 1);
        CHECK(arts >= 1);
        zip_close(&z);
    }
    /* the first model taken out: not in the art Build packs, and the second is where it was */
    const int with_both = pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model;
    project_model_set_removed(&p, 0, 1);
    CHECK(project_model_removed(&p, 0) && !project_model_removed(&p, 1));
    CHECK_EQ_INT(build_scenery_pictures(&p, "scenery_model", pictures, TRACK_SCENERY_PICTURES_MAX, why, sizeof why), TRACK_SCENERY_BITMAPS_MAX + 2);
    CHECK_EQ_INT(pictures[TRACK_SCENERY_BITMAPS_MAX].model, 0);
    CHECK_EQ_INT(pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model, with_both - 1);
    project_model_set_removed(&p, 0, 0);
    CHECK_EQ_INT(build_scenery_pictures(&p, "scenery_model", pictures, TRACK_SCENERY_PICTURES_MAX, why, sizeof why), TRACK_SCENERY_BITMAPS_MAX + 2);
    CHECK_EQ_INT(pictures[TRACK_SCENERY_BITMAPS_MAX + 1].model, with_both);
    release(&t);
}

/* a straight of nodes 5 m apart, from (0, 0) on the given 14-bit heading */
static void straight(TrackGenNode *n, int count, int heading)
{
    TrackFrame frame;
    track_frame_make(heading, 0, 0, &frame);
    memset(n, 0, sizeof *n * (size_t)count);
    for (int i = 0; i < count; ++i) {
        const int32_t local[3] = { 0, 0, i * 5 * 65536 };
        track_frame_to_world(&frame, local, n[i].position);
        n[i].heading = heading;
    }
}

/* a point of the plan is a node and a side of it, and back; right of the road is the game's right on any heading; a copy stands a little further on */
static void test_ops(void)
{
    static TrackGenNode nodes[40];
    for (int heading = 0; heading < 0x4000; heading += 0x0b00) {
        straight(nodes, 40, heading);
        TrackFrame frame;
        track_frame_make(heading, 0, 0, &frame);
        const int32_t local[3] = { 8 * 65536, 0, 50 * 65536 };   /* 8 m right of node 10 */
        int32_t world[3];
        track_frame_to_world(&frame, local, world);
        int node = -1;
        double side = 0;
        CHECK(scenery_place_at(nodes, 40, world[0] / 65536.0, world[2] / 65536.0, &node, &side));
        CHECK_EQ_INT(node, 10);
        CHECK(fabs(side - 8) < 0.05);
        const TrackSceneryItem item = { 10, 8, 0, 0, 0, 0, 0, 0 };
        double x = 0, z = 0;
        scenery_position(nodes, 40, &item, &x, &z);
        CHECK(fabs(x - world[0] / 65536.0) < 0.05 && fabs(z - world[2] / 65536.0) < 0.05);
    }
    straight(nodes, 40, 0);
    int node = 0;
    double side = 0;
    CHECK(scenery_place_at(nodes, 40, -12.3, 50, &node, &side) && side == -12.5);   /* to the half metre */
    CHECK(!scenery_place_at(nodes, 40, 150, 50, &node, &side));                    /* too far from the road */
    CHECK(!scenery_place_at(nodes, 0, 0, 0, &node, &side));

    Trace t;
    memset(&t, 0, sizeof t);
    const TrackSceneryItem a = { 3, 8, 0, 0, 1, 0, 0, 0 }, b = { 39, -6, 1, 90, 2, 0, 0, 0 };
    CHECK(scenery_add(&t, &a) && scenery_add(&t, &b) && t.scenery_count == 2);
    CHECK_EQ_INT(scenery_copy(&t, 0, 40), 2);   /* after the rest, a few nodes on */
    CHECK(t.scenery_count == 3 && t.scenery[2].node > 3 && t.scenery[2].side_m == 8 && t.scenery[2].picture == 1);
    const int last = scenery_copy(&t, 1, 40);   /* at the road's end the copy stays on the road */
    CHECK(last == 3 && t.scenery[3].node == 39);
    scenery_remove(&t, 0);
    CHECK(t.scenery_count == 3 && t.scenery[0].node == 39);
    scenery_remove(&t, 7);
    CHECK_EQ_INT(t.scenery_count, 3);
    while (t.scenery_count < TRI_SCENERY_MAX && scenery_add(&t, &a)) {}
    CHECK(!scenery_add(&t, &a) && scenery_copy(&t, 0, 40) < 0 && t.scenery_count == TRI_SCENERY_MAX);
    release(&t);
}

/* the window's path: a click on the plan places an object, a click on it takes it again, undo takes it back, save and Build put it in the piece */
static void test_app(const char *generic)
{
    char why[512] = "", zip[1024] = "";
    remove("scenery-app/trace.json");   /* an earlier run's objects */
    CHECK(project_create("scenery-app", "scenery-app", generic, why, sizeof why));
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL && app_open(a, "scenery-app", "./tnfs", "", generic));
    if (a == NULL) return;
    app_recompute(a);
    CHECK(a->node_count > 100);
    CHECK_EQ_INT(app_scenery_pictures(a), 6);
    a->scenery_picture = 4;
    const double x = a->nodes[20].position[0] / 65536.0, z = a->nodes[20].position[2] / 65536.0;
    CHECK(app_scenery_click(a, x + 9, z, 3));
    CHECK(a->trace.scenery_count == 1 && a->scenery_sel == 0);
    if (a->trace.scenery_count == 1) CHECK(a->trace.scenery[0].node == 20 && a->trace.scenery[0].side_m == 9 && a->trace.scenery[0].picture == 4);
    app_track_commit(a);
    a->scenery_sel = -1;
    CHECK(app_scenery_click(a, x + 10, z, 3));   /* near it: taken, not another one */
    CHECK(a->trace.scenery_count == 1 && a->scenery_sel == 0);
    a->status[0] = '\0';
    CHECK(!app_scenery_click(a, x + 300, z, 3));   /* too far from the road: nothing placed, and it says why */
    CHECK(a->trace.scenery_count == 1 && strstr(a->status, "100 m") != NULL);
    /* dragged: it takes the nearest road point and the side; too far from the road it stays where it was */
    const double x2 = a->nodes[40].position[0] / 65536.0, z2 = a->nodes[40].position[2] / 65536.0;
    CHECK(app_scenery_move(a, 0, x2 - 7, z2));
    CHECK(a->trace.scenery[0].node == 40 && a->trace.scenery[0].side_m == -7);
    CHECK(!app_scenery_move(a, 0, x2 + 300, z2) && a->trace.scenery[0].node == 40 && a->trace.scenery[0].side_m == -7);
    CHECK(!app_scenery_move(a, 5, x2, z2));
    CHECK(app_scenery_move(a, 0, x + 9, z));
    CHECK(app_scenery_copy(a, 0));
    app_track_commit(a);
    CHECK(a->trace.scenery_count == 2 && a->scenery_sel == 1);
    CHECK(app_undo(a) && a->trace.scenery_count == 1);
    CHECK(app_redo(a) && a->trace.scenery_count == 2);
    app_scenery_remove(a, 0);
    CHECK(a->trace.scenery_count == 1 && a->scenery_sel == -1);

    char note[APP_MSG];
    CHECK(!app_scenery_note(a, note, sizeof note));
    a->trace.scenery[0].node = a->node_count + 5;
    CHECK(app_scenery_note(a, note, sizeof note) && strstr(note, "road") != NULL);
    a->trace.scenery[0].node = 24;
    a->trace.scenery[0].picture = 40;
    CHECK(app_scenery_note(a, note, sizeof note) && strstr(note, "picture") != NULL);
    a->trace.scenery[0].picture = 4;

    /* an object on the road itself (the road is 10 m: 5 to each side) is warned about, Build takes it; the Check button counts both */
    int red = 0;
    a->trace.scenery[0].side_m = 9;
    CHECK(!app_scenery_road_note(a, note, sizeof note));
    CHECK_EQ_INT(track_problem_total(a, &red), 0);
    a->trace.scenery[0].side_m = -2;
    CHECK(app_scenery_road_note(a, note, sizeof note) && strstr(note, "object 1") != NULL && strstr(note, "on the road") != NULL);
    CHECK(strstr(note, "more") == NULL);
    CHECK_EQ_INT(track_problem_total(a, &red), 1);
    CHECK_EQ_INT(red, 0);
    CHECK(app_scenery_copy(a, 0));
    CHECK(app_scenery_road_note(a, note, sizeof note) && strstr(note, "1 more") != NULL);
    app_scenery_remove(a, 1);
    a->trace.scenery[0].side_m = 9;
    a->trace.scenery[0].picture = 40;
    CHECK_EQ_INT(track_problem_total(a, &red), 1);
    CHECK_EQ_INT(red, 1);   /* Build refuses it */
    a->trace.scenery[0].picture = 4;

    CHECK(app_save(a));
    Project p;
    Trace t;
    CHECK(project_open("scenery-app", &p, &t, why, sizeof why));
    CHECK(t.scenery_count == 1);
    CHECK(build_project("scenery-app", &p, &t, zip, sizeof zip, why, sizeof why));
    release(&t);

    /* a build with no art: the project's folder is never tried as the art file */
    app_free(a);
    CHECK(app_open(a, "scenery-app", "./tnfs", "", generic));
    a->project.art[0] = '\0';
    a->scenery_art_path[0] = '\0';
    CHECK(track_tex_open_fam("scenery-app", why, sizeof why) == NULL);   /* a folder is no art file */
    CHECK_EQ_INT(app_scenery_pictures(a), 0);
    CHECK(app_scenery_art(a) == NULL && a->scenery_art_path[0] == '\0');
    app_free(a);
    free(a);
}

/* the panel's «Add the model»: the model is the picture to place, a click places it, Build takes it */
static void test_app_model(const char *generic)
{
    char why[512] = "", zip[1024] = "", note[APP_MSG];
    remove("scenery-app-model/trace.json");
    remove("scenery-app-model/project.ini");
    for (int k = 0; k < TRACK_SCENERY_MODELS_MAX; ++k) {
        char old[64];
        snprintf(old, sizeof old, "scenery-app-model/stage1/objects/%02d.pair", k);
        (void)remove(old);
    }
    CHECK(project_create("scenery-app-model", "scenery-app-model", generic, why, sizeof why));
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL && app_open(a, "scenery-app-model", "./tnfs", "", generic));
    if (a == NULL) return;
    app_recompute(a);
    write_wall("scenery-app-model");
    CHECK_EQ_INT(app_scenery_models(a), 0);
    snprintf(a->kit_obj, sizeof a->kit_obj, "scenery-app-model/none.obj");
    a->status[0] = '\0';
    CHECK(!app_scenery_add_model(a));
    CHECK(a->status[0] != '\0');
    CHECK_EQ_INT(app_scenery_models(a), 0);
    snprintf(a->kit_obj, sizeof a->kit_obj, "scenery-app-model/wall.obj");
    CHECK(app_scenery_add_model(a));
    CHECK_EQ_INT(app_scenery_models(a), 1);
    CHECK_EQ_INT(a->scenery_picture, TRACK_SCENERY_BITMAPS_MAX);
    CHECK_EQ_INT(app_scenery_pictures(a), 6);   /* the flat ones, as before */
    CHECK_EQ_INT(a->live_art_count, TRACK_SCENERY_BITMAPS_MAX + 1);
    CHECK(app_scenery_has_picture(a, 0) && app_scenery_has_picture(a, TRACK_SCENERY_BITMAPS_MAX));
    CHECK(!app_scenery_has_picture(a, 6) && !app_scenery_has_picture(a, TRACK_SCENERY_BITMAPS_MAX + 1));
    const double x = a->nodes[20].position[0] / 65536.0, z = a->nodes[20].position[2] / 65536.0;
    CHECK(app_scenery_click(a, x + 9, z, 3));
    CHECK(a->trace.scenery_count == 1 && a->trace.scenery[0].picture == TRACK_SCENERY_BITMAPS_MAX);
    CHECK(!app_scenery_note(a, note, sizeof note));
    CHECK(app_save(a));
    CHECK(build_project("scenery-app-model", &a->project, &a->trace, zip, sizeof zip, why, sizeof why));
    app_track_commit(a);

    /* taking a model out: not while an object shows it, and Undo brings it back */
    CHECK(!app_scenery_remove_model(a, TRACK_SCENERY_BITMAPS_MAX));
    CHECK(strstr(a->status, "object 1") != NULL);
    CHECK(app_scenery_add_model(a));
    const int second = TRACK_SCENERY_BITMAPS_MAX + 1;
    CHECK(app_scenery_has_picture(a, second));
    CHECK(app_scenery_remove_model(a, second));
    app_track_commit(a);
    CHECK(!app_scenery_has_picture(a, second) && app_scenery_has_picture(a, TRACK_SCENERY_BITMAPS_MAX));
    CHECK(app_modified(a));
    CHECK_EQ_INT(a->scenery_picture, 0);
    CHECK(!app_scenery_remove_model(a, second));
    CHECK(app_undo(a));
    CHECK(app_scenery_has_picture(a, second));
    CHECK(app_redo(a));
    CHECK(!app_scenery_has_picture(a, second));
    CHECK(app_save(a));
    app_free(a);
    memset(a, 0, sizeof *a);
    CHECK(app_open(a, "scenery-app-model", "./tnfs", "", generic));
    app_recompute(a);
    CHECK(!app_scenery_has_picture(a, second) && app_scenery_has_picture(a, TRACK_SCENERY_BITMAPS_MAX));
    CHECK(!app_modified(a));
    app_free(a);
    free(a);
}

int main(int argc, char **argv)
{
    char why[256] = "";
    mkdir(DIR_NAME, 0777);
    put(DIR_NAME "/project.ini", "id=scenery\nname=scenery\nauthor=\nstem=SCE\nart=GENERIC.FAM\nredistributable=1\n");
    Project p;
    Trace t, back;

    put(TRACE_FILE, "{\"version\": 7, \"width\": 40.0, " POINTS ",\n \"scenery\": [{\"node\": 3, \"side_m\": 8, \"picture\": 0},\n"
                    "   {\"node\": 40, \"side_m\": -6.5, \"height_m\": 2, \"turn_deg\": -90, \"picture\": 1}]}\n");
    const int opened = project_open(DIR_NAME, &p, &t, why, sizeof why);
    CHECK(opened);
    if (opened) {
        CHECK_EQ_INT(t.scenery_count, 2);
        if (t.scenery_count == 2) {
            CHECK(t.scenery[0].node == 3 && t.scenery[0].side_m == 8 && t.scenery[0].height_m == 0 && t.scenery[0].turn_deg == 0 && t.scenery[0].picture == 0);
            CHECK(t.scenery[1].node == 40 && t.scenery[1].side_m == -6.5 && t.scenery[1].height_m == 2 && t.scenery[1].turn_deg == -90 && t.scenery[1].picture == 1);
        }
        CHECK(project_save_trace(DIR_NAME, &t, why, sizeof why));
        CHECK(strstr(get(TRACE_FILE), "\"version\": 7") != NULL);
        const int again = project_open(DIR_NAME, &p, &back, why, sizeof why);
        CHECK(again);
        if (again) {
            CHECK_EQ_INT(back.scenery_count, t.scenery_count);
            CHECK(back.scenery_count == 2 && memcmp(back.scenery, t.scenery, 2 * sizeof *t.scenery) == 0);
            release(&back);
        }
        /* with none it is written as before */
        t.scenery_count = 0;
        CHECK(project_save_trace(DIR_NAME, &t, why, sizeof why));
        CHECK(strstr(get(TRACE_FILE), "\"version\": 2") != NULL && strstr(get(TRACE_FILE), "scenery") == NULL);
        release(&t);
    }

    /* an older file has no objects, whatever it says */
    put(TRACE_FILE, "{\"version\": 6, \"width\": 40.0, " POINTS ", \"scenery\": [{\"node\": 1, \"picture\": 0}]}\n");
    if (project_open(DIR_NAME, &p, &t, why, sizeof why)) {
        CHECK_EQ_INT(t.scenery_count, 0);
        release(&t);
    } else {
        CHECK(0);
    }

    open_fails("{\"side_m\": 4, \"picture\": 0}", "node");
    open_fails("{\"node\": 2.5, \"picture\": 0}", "node");
    open_fails("{\"node\": 2}", "picture");
    open_fails("{\"node\": 2, \"picture\": 128}", "picture");
    open_fails("{\"node\": 2, \"picture\": 0, \"side_m\": 101}", "side_m");
    test_ops();
    if (argc > 1) test_build(argv[1]), test_model(argv[1]), test_app(argv[1]), test_app_model(argv[1]);
    else CHECK(0);
    return TEST_REPORT();
}
