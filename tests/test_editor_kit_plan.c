/* The plan of a whole track's stage (editor/kit_plan.h) against the CD's TRI the kit was made from: every node, the terrain rows' outline and the scenery.
 * usage: test_editor_kit_plan KIT CD (run by editor_kit_plan.sh) */
#include "app.h"
#include "kit_plan.h"
#include "kit_road.h"

#include "formats/tri.h"
#include "studio/track_kit.h"
#include "race/track_geometry.h"
#include "race/track_objects.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *slurp(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *data = NULL;
    long n = 0;
    if (f != NULL && fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) data = malloc((size_t)n);
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) free(data), data = NULL;
    if (f != NULL) fclose(f);
    *size = (size_t)n;
    return data;
}

static int near(double a, double b) { return fabs(a - b) < 1e-9; }

static void stage_equals_the_tri(const char *kit, const char *cd, int stage)
{
    char path[1100], why[200] = "";
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/CL%d.TRI", cd, stage);
    size_t size = 0;
    uint8_t *file = slurp(path, &size);
    Tri tri;
    static KitPlan plan;
    CHECK(file != NULL);
    CHECK_EQ_INT(tri_open(&tri, file, size), TRI_OK);
    CHECK_EQ_INT(kit_plan_load(kit, stage, &plan, why, sizeof why), 1);
    CHECK_EQ_INT(plan.stage, stage);
    CHECK_EQ_INT(plan.nodes, (int)tri.node_count);
    int node_bad = 0, side_bad = 0;
    for (uint32_t i = 0; i < tri.node_count && (int)i < plan.nodes; ++i) {
        TriNode n;
        TrackSegment s;
        CHECK_EQ_INT(tri_node(&tri, i, &n), TRI_OK);
        CHECK_EQ_INT(track_decode_segment(&tri, i / TRI_NODES_PER_SEGMENT, &s), TRI_OK);
        const TrackPoint *row = s.rows[i % TRI_NODES_PER_SEGMENT];
        node_bad += !near(plan.centre[i].x, n.position.x / 65536.0) || !near(plan.centre[i].z, n.position.z / 65536.0);
        side_bad += !near(plan.right[i].x, row[TRACK_CHAIN_POINTS].x / 65536.0) || !near(plan.right[i].z, row[TRACK_CHAIN_POINTS].z / 65536.0) ||
                    !near(plan.left[i].x, row[2 * TRACK_CHAIN_POINTS].x / 65536.0) || !near(plan.left[i].z, row[2 * TRACK_CHAIN_POINTS].z / 65536.0);
    }
    CHECK_EQ_INT(node_bad, 0);
    CHECK_EQ_INT(side_bad, 0);
    CHECK_EQ_INT(plan.marks, (int)tri.scenery_count);
    for (uint32_t i = 0; i < tri.scenery_count && (int)i < plan.marks; ++i) {
        TrackObject o;
        CHECK_EQ_INT(track_object(&tri, i, &o), TRI_OK);
        CHECK(near(plan.mark[i].x, o.origin.x / 65536.0) && near(plan.mark[i].z, o.origin.z / 65536.0));
    }
    kit_plan_free(&plan);
    free(file);
}

static uint8_t *road(const char *kit, size_t *size)
{
    ExchangeError err = { { 0 } };
    uint8_t *data = NULL;
    CHECK_EQ_INT(track_kit_road(kit, 1, &data, size, &err), 1);
    return data;
}

/* the bytes of `now` that differ from `before` are exactly field `at` (its offset in the node record) of nodes first..last, each now `value` */
static void only_these_differ(const uint8_t *before, const uint8_t *now, size_t size, int at, int first, int last, int value)
{
    int bad = 0;
    for (size_t i = 0; i < size; ++i) {
        const long rel = (long)i - TRI_NODES_OFFSET;
        const int inside = rel >= 0 && rel % TRI_NODE_SIZE == at && rel / TRI_NODE_SIZE >= first && rel / TRI_NODE_SIZE <= last;
        bad += inside ? now[i] != value : now[i] != before[i];
    }
    CHECK_EQ_INT(bad, 0);
}

static void a_stretch_of_the_road_is_edited(const char *kit)
{
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "";
    size_t size = 0, n = 0;
    uint8_t *before = road(kit, &size);
    CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
    CHECK_EQ_INT(plan.field[KIT_ROAD_LEFT_WALL][10], before[TRI_NODES_OFFSET + 10 * TRI_NODE_SIZE + 2]);
    CHECK_EQ_INT(plan.changed[10], 0);
    const int value = plan.field[KIT_ROAD_LEFT_WALL][10] ^ 1;

    CHECK_EQ_INT(kit_road_can(&history, 0), 0);
    CHECK_EQ_INT(kit_road_set(kit, 1, KIT_ROAD_LEFT_WALL, 10, 20, value, &history, why, sizeof why), 1);
    uint8_t *edited = road(kit, &n);
    CHECK_EQ_INT((int)n, (int)size);
    only_these_differ(before, edited, size, 2, 10, 20, value);
    CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
    CHECK_EQ_INT(plan.field[KIT_ROAD_LEFT_WALL][20], value);
    CHECK(plan.changed[10] && plan.changed[20] && !plan.changed[9] && !plan.changed[21]);

    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
    uint8_t *undone = road(kit, &n);
    CHECK(memcmp(undone, before, size) == 0);
    CHECK_EQ_INT(kit_road_can(&history, 1), 1);
    CHECK_EQ_INT(kit_road_step(&history, 1, why, sizeof why), 1);
    uint8_t *redone = road(kit, &n);
    CHECK(memcmp(redone, edited, size) == 0);

    /* a table changed outside Studio is not overwritten by Undo */
    char path[1100];
    snprintf(path, sizeof path, "%s/stage1/road/nodes.tsv", kit);
    FILE *f = fopen(path, "ab");
    CHECK(f != NULL && fputs("# mine\n", f) >= 0 && fclose(f) == 0);
    why[0] = '\0';
    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 0);
    CHECK(why[0] != '\0');

    CHECK_EQ_INT(kit_road_set(kit, 1, KIT_ROAD_LEFT_WALL, 20, 10, value, &history, why, sizeof why), 0);
    CHECK_EQ_INT(kit_road_set(kit, 1, KIT_ROAD_LEFT_WALL, 0, 100000, value, &history, why, sizeof why), 0);
    CHECK_EQ_INT(kit_road_set(kit, 1, KIT_ROAD_LEFT_WALL, 0, 1, 256, &history, why, sizeof why), 0);
    kit_road_history_free(&history);
    kit_plan_free(&plan);
    free(before), free(edited), free(undone), free(redone);
}

/* lanes, kind of wall and ground beside the road share their bytes, a half for each side: the other half stays */
static void a_packed_field_changes_its_half_alone(const char *kit)
{
    static const struct { KitRoadField field; int at, shift, bits; } PACKED[] = {
        { KIT_ROAD_LEFT_LANES, 4, 4, 4 }, { KIT_ROAD_RIGHT_LANES, 4, 0, 4 }, { KIT_ROAD_LEFT_WALL_KIND, 5, 4, 4 }, { KIT_ROAD_RIGHT_WALL_KIND, 5, 0, 4 },
        { KIT_ROAD_LEFT_GROUND, 6, 4, 4 }, { KIT_ROAD_RIGHT_GROUND, 6, 0, 4 }, { KIT_ROAD_PROPERTY, 7, 0, 8 },
    };
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "";
    for (size_t f = 0; f < sizeof PACKED / sizeof PACKED[0]; ++f) {
        const int at = PACKED[f].at, shift = PACKED[f].shift, top = (1 << PACKED[f].bits) - 1;
        size_t size = 0, n = 0;
        uint8_t *before = road(kit, &size);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        const int first = before[TRI_NODES_OFFSET + 30 * TRI_NODE_SIZE + at] >> shift & top, value = first ^ 1;
        CHECK_EQ_INT(plan.field[PACKED[f].field][30], first);
        CHECK_EQ_INT(kit_road_set(kit, 1, PACKED[f].field, 30, 32, value, &history, why, sizeof why), 1);
        uint8_t *now = road(kit, &n);
        int bad = 0;
        for (size_t i = 0; i < size && i < n; ++i) {
            const long rel = (long)i - TRI_NODES_OFFSET;
            const int inside = rel >= 0 && rel % TRI_NODE_SIZE == at && rel / TRI_NODE_SIZE >= 30 && rel / TRI_NODE_SIZE <= 32;
            bad += now[i] != (inside ? (uint8_t)((before[i] & ~(top << shift)) | value << shift) : before[i]);
        }
        CHECK_EQ_INT(bad, 0);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        CHECK(plan.changed[30] && !plan.changed[33]);
        CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
        CHECK_EQ_INT(kit_road_set(kit, 1, PACKED[f].field, 30, 32, top + 1, &history, why, sizeof why), 0);
        free(before), free(now);
    }
    kit_road_history_free(&history);
    kit_plan_free(&plan);
}

/* the fence and the computer drivers' speeds belong to a segment of 4 nodes: a stretch changes every segment it reaches, and only their bytes */
static void a_segment_field_changes_its_segments_alone(const char *kit)
{
    static const struct { KitRoadField field; int brightness, at, shift, bits; } SEGMENT[] = {
        { KIT_ROAD_LEFT_FENCE, 0, 0x0d, 7, 1 }, { KIT_ROAD_RIGHT_FENCE, 0, 0x0d, 6, 1 }, { KIT_ROAD_LOW_FENCE, 0, 0x0d, 5, 1 },
        { KIT_ROAD_FENCE_PICTURE, 0, 0x0d, 0, 5 }, { KIT_ROAD_SPEED_LIMIT, 1, 0, 0, 8 }, { KIT_ROAD_CHASE_SPEED, 1, 1, 0, 8 },
        { KIT_ROAD_SPEED_CAP, 1, 2, 0, 8 },
    };
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "";
    for (size_t f = 0; f < sizeof SEGMENT / sizeof SEGMENT[0]; ++f) {
        const int top = (1 << SEGMENT[f].bits) - 1, shift = SEGMENT[f].shift;
        size_t size = 0, n = 0;
        uint8_t *before = road(kit, &size);
        Tri tri;
        CHECK_EQ_INT(tri_open(&tri, before, size), TRI_OK);
        const size_t base = SEGMENT[f].brightness ? 0x15B0C : tri.terrain_offset, width = SEGMENT[f].brightness ? 3 : TRI_SEGMENT_SIZE;
        const int first = before[base + 10 * width + SEGMENT[f].at] >> shift & top, value = first ^ 1;
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        CHECK_EQ_INT(plan.field[SEGMENT[f].field][41], first);
        CHECK_EQ_INT(kit_road_set(kit, 1, SEGMENT[f].field, 42, 45, value, &history, why, sizeof why), 1);   /* segments 10 and 11: nodes 40 to 47 */
        uint8_t *now = road(kit, &n);
        int bad = 0;
        for (size_t i = 0; i < size && i < n; ++i) {
            const int inside = i == base + 10 * width + SEGMENT[f].at || i == base + 11 * width + SEGMENT[f].at;
            const int old = before[i] >> shift & top;
            const uint8_t want = inside ? (uint8_t)((before[i] & ~(top << shift)) | value << shift) : before[i];
            bad += (!inside || old != value) ? now[i] != want : now[i] != before[i];
        }
        CHECK_EQ_INT(bad, 0);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        CHECK_EQ_INT(plan.field[SEGMENT[f].field][40], value);
        CHECK(plan.changed[40] && !plan.changed[39] && !plan.changed[48]);
        CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
        CHECK_EQ_INT(kit_road_set(kit, 1, SEGMENT[f].field, 42, 45, top + 1, &history, why, sizeof why), 0);
        free(before), free(now);
    }
    kit_road_history_free(&history);
    kit_plan_free(&plan);
}

/* a segment's 10 strips have a picture each, named as the kit's picture folders do: its group and its letter */
static void a_strips_picture_is_set_by_name(const char *kit)
{
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "", name[8];
    kit_road_texture_name(0, name, sizeof name);
    CHECK(strcmp(name, "0A") == 0);
    kit_road_texture_name(112, name, sizeof name);
    CHECK(strcmp(name, "37B") == 0);
    CHECK_EQ_INT(kit_road_texture_value("37B"), 112);
    CHECK_EQ_INT(kit_road_texture_value("47c"), 143);
    CHECK_EQ_INT(kit_road_texture_value("48A"), -1);
    CHECK_EQ_INT(kit_road_texture_value("3D"), -1);
    CHECK_EQ_INT(kit_road_texture_value("12"), -1);
    CHECK_EQ_INT(kit_road_texture_value("B"), -1);
    CHECK_EQ_INT(kit_road_texture_value("1Ax"), -1);
    CHECK_EQ_INT(kit_road_texture_value(""), -1);
    for (int strip = 0; strip < KIT_ROAD_STRIPS; ++strip) {
        const KitRoadField field = (KitRoadField)(KIT_ROAD_TEXTURE + strip);
        size_t size = 0, n = 0;
        uint8_t *before = road(kit, &size);
        Tri tri;
        CHECK_EQ_INT(tri_open(&tri, before, size), TRI_OK);
        const size_t at = tri.terrain_offset + 10 * TRI_SEGMENT_SIZE + 0x0e + (size_t)strip;
        const int value = before[at] == 4 ? 5 : 4;
        CHECK_EQ_INT(kit_road_set(kit, 1, field, 40, 43, value, &history, why, sizeof why), 1);
        uint8_t *now = road(kit, &n);
        int bad = 0;
        for (size_t i = 0; i < size && i < n; ++i) bad += now[i] != (i == at ? (uint8_t)value : before[i]);
        CHECK_EQ_INT(bad, 0);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        CHECK_EQ_INT(plan.field[field][40], value);
        CHECK(plan.changed[40] && !plan.changed[44]);
        CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
        CHECK_EQ_INT(kit_road_set(kit, 1, field, 40, 43, 144, &history, why, sizeof why), 0);
        free(before), free(now);
    }
    kit_road_history_free(&history);
    kit_plan_free(&plan);
}

/* a point of the terrain's row raised along a stretch: that point alone goes up (the next one out is stored from it, so it is stored lower by as much) */
static void a_terrain_point_is_raised_alone(const char *kit)
{
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "";
    static const int POINT[] = { 3, 5, 6, 10 };   /* right 3, right 5 (the last), left 1, left 5 (the last) */
    for (size_t k = 0; k < sizeof POINT / sizeof POINT[0]; ++k) {
        const int point = POINT[k], last = point == 5 || point == 10;
        size_t size = 0, n = 0;
        uint8_t *before = road(kit, &size);
        Tri tri;
        CHECK_EQ_INT(tri_open(&tri, before, size), TRI_OK);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        const double height = plan.profile[41][point].height, side = plan.profile[41][point].side;
        CHECK(point <= 5 ? side > 0 : side < 0);
        double next = last ? 0 : plan.profile[41][point + 1].height;
        CHECK_EQ_INT(kit_road_raise(kit, 1, point, 40, 43, 64, &history, why, sizeof why), 1);   /* half a metre */
        uint8_t *now = road(kit, &n);
        int bad = 0, moved = 0;
        for (size_t i = 0; i < size && i < n; ++i) {
            const long rel = (long)i - (long)(tri.terrain_offset + 10 * TRI_SEGMENT_SIZE + 0x18);
            if (rel >= 0 && rel < 4 * 66 && (rel % 66 == 6 * point + 2 || (!last && rel % 66 == 6 * (point + 1) + 2))) { i++; moved++; continue; }
            bad += now[i] != before[i];
        }
        CHECK_EQ_INT(bad, 0);
        CHECK_EQ_INT(moved, last ? 4 : 8);
        CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
        CHECK(near(plan.profile[41][point].height, height + 0.5));
        if (!last) CHECK(near(plan.profile[41][point + 1].height, next));
        CHECK(plan.changed[40] && !plan.changed[44] && !plan.changed[39]);
        CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
        uint8_t *back = road(kit, &n);
        CHECK(memcmp(back, before, size) == 0);
        free(before), free(now), free(back);
    }
    CHECK_EQ_INT(kit_road_raise(kit, 1, 0, 40, 43, 64, &history, why, sizeof why), 0);    /* the middle is the road itself */
    CHECK_EQ_INT(kit_road_raise(kit, 1, 11, 40, 43, 64, &history, why, sizeof why), 0);
    CHECK_EQ_INT(kit_road_raise(kit, 1, 3, 40, 43, 40000, &history, why, sizeof why), 0);   /* past what a row holds */
    CHECK_EQ_INT(kit_road_can(&history, 0), 0);
    kit_road_history_free(&history);
    kit_plan_free(&plan);
}

/* a bump is evened out over the stretch: each node between the ends takes the mean of itself and its neighbours; the ends and the other points stay */
static void a_terrain_point_is_smoothed_along(const char *kit)
{
    static KitPlan plan;
    static KitRoadHistory history;
    char why[200] = "";
    CHECK_EQ_INT(kit_road_raise(kit, 1, 3, 41, 41, 384, &history, why, sizeof why), 1);   /* 3 m */
    CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
    double was[4], outer[4];
    for (int i = 0; i < 4; ++i) was[i] = plan.profile[40 + i][3].height, outer[i] = plan.profile[40 + i][4].height;
    size_t size = 0, n = 0;
    uint8_t *before = road(kit, &size);
    CHECK_EQ_INT(kit_road_smooth(kit, 1, 3, 40, 43, &history, why, sizeof why), 1);
    CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
    CHECK(near(plan.profile[40][3].height, was[0]) && near(plan.profile[43][3].height, was[3]));
    for (int i = 1; i < 3; ++i) CHECK(fabs(plan.profile[40 + i][3].height - (was[i - 1] + was[i] + was[i + 1]) / 3) <= KIT_ROAD_HEIGHT_UNIT / 2);
    for (int i = 0; i < 4; ++i) CHECK(near(plan.profile[40 + i][4].height, outer[i]));
    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);   /* one step for the whole stretch */
    uint8_t *back = road(kit, &n);
    CHECK(n == size && memcmp(back, before, size) == 0);
    CHECK_EQ_INT(kit_road_step(&history, 0, why, sizeof why), 1);
    CHECK_EQ_INT(kit_road_smooth(kit, 1, 3, 40, 41, &history, why, sizeof why), 0);   /* nothing between two ends */
    CHECK(strstr(why, "3 nodes") != NULL);
    CHECK_EQ_INT(kit_road_can(&history, 0), 0);
    free(before), free(back);
    kit_road_history_free(&history);
    kit_plan_free(&plan);
}

/* the plan, the picked stretch and the steps to take back belong to the project that is open: opening one again starts with none */
static void opening_a_project_starts_over(const char *kit)
{
    static App app;
    CHECK_EQ_INT(app_kit_into(&app, kit), 1);
    CHECK_EQ_INT(app_kit_plan_show(&app, 2), 1);
    app.kit_from = 3, app.kit_to = 5;
    CHECK_EQ_INT(app_kit_road_set(&app, KIT_ROAD_RIGHT_SHOULDER, app.kit_plan->field[KIT_ROAD_RIGHT_SHOULDER][3] ^ 1), 1);
    CHECK_EQ_INT(app.kit_plan->changed[5], 1);
    CHECK_EQ_INT(app_can_undo(&app), 1);
    CHECK_EQ_INT(app_undo(&app), 1);
    CHECK_EQ_INT(app.kit_plan->changed[5], 0);
    CHECK_EQ_INT(app_can_redo(&app), 1);
    CHECK_EQ_INT(app_kit_into(&app, kit), 1);
    CHECK(app.kit_plan == NULL);
    CHECK_EQ_INT(app.kit_to, 0);
    CHECK_EQ_INT(app_can_undo(&app) || app_can_redo(&app), 0);
    app_free(&app);
}

/* a stage of the CD is over 11 km long: the fit holds all of it even in a low window */
static void a_long_stage_fits_the_window(void)
{
    static KitPlan plan;
    plan.nodes = 2;
    plan.left[1].z = plan.right[1].z = plan.centre[1].z = 12000;
    View v = { 0 };
    kit_plan_fit(&plan, &v, 1200, 280);
    /* a long north-south road in a wide panel lies on its side (north to the right): many times the scale of standing up, and both ends on screen */
    double nx, ny, sx, sy;
    view_to_screen(&v, 0, 12000, &nx, &ny);
    view_to_screen(&v, 0, 0, &sx, &sy);
    CHECK(v.turned && nx > sx && nx - sx > 700 && sx >= 0 && nx <= 1200 && fabs(ny - sy) < 1);
    double x, z;
    view_to_world(&v, nx, ny, &x, &z);
    CHECK(fabs(x) < 0.01 && fabs(z - 12000) < 0.01);
    view_to_screen(&v, 100, 0, &x, &z);
    CHECK(x == sx && z > sy);   /* east is down: turned, not mirrored */
    kit_plan_fit(&plan, &v, 280, 1200);
    CHECK(!v.turned);   /* a tall panel keeps north up */
}

static void put(const char *kit, int stage, const char *name, const char *text)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/stage%d/%s", kit, stage, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    CHECK(fputs(text, f) >= 0);
    fclose(f);
}

/* the tunnels of the light file (the track's, and a time's zones) and of the places file, and the lamps of the light file, node by node */
static void the_plan_marks_tunnels_and_lamps(const char *kit)
{
    char why[200] = "";
    static KitPlan plan;
    put(kit, 1, "light.txt", "# tnfs track light 2\ntrack CL1\ntunnel 2 3\ntime N\n  lamp 40 150 ff2000 8\n  tunnel 60 61 50\n  tunnel_lamp 1 2 100\n# tunnel 100 101\n");
    put(kit, 1, "places.txt", "# places\ntrack CL1\ntunnel 80 81\ncanyon 90 91\n");
    CHECK_EQ_INT(kit_plan_load(kit, 1, &plan, why, sizeof why), 1);
    int tunnels = 0, lamps = 0;
    for (int i = 0; i < plan.nodes; ++i) tunnels += (plan.light[i] & KIT_PLAN_TUNNEL) != 0, lamps += (plan.light[i] & KIT_PLAN_LAMP) != 0;
    CHECK_EQ_INT(tunnels, 6);
    CHECK_EQ_INT(lamps, 1);
    CHECK((plan.light[2] & KIT_PLAN_TUNNEL) && (plan.light[61] & KIT_PLAN_TUNNEL) && (plan.light[81] & KIT_PLAN_TUNNEL) && (plan.light[40] & KIT_PLAN_LAMP));
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    stage_equals_the_tri(argv[1], argv[2], 1);
    stage_equals_the_tri(argv[1], argv[2], 2);
    static KitPlan plan;
    char why[200] = "";
    CHECK_EQ_INT(kit_plan_load(argv[1], 3, &plan, why, sizeof why), 0);
    CHECK(why[0] != '\0');
    CHECK_EQ_INT(plan.nodes, 0);
    a_stretch_of_the_road_is_edited(argv[1]);
    opening_a_project_starts_over(argv[1]);
    a_long_stage_fits_the_window();
    a_packed_field_changes_its_half_alone(argv[1]);
    a_segment_field_changes_its_segments_alone(argv[1]);
    a_strips_picture_is_set_by_name(argv[1]);
    a_terrain_point_is_raised_alone(argv[1]);
    a_terrain_point_is_smoothed_along(argv[1]);
    the_plan_marks_tunnels_and_lamps(argc > 1 ? argv[1] : "");
    return TEST_REPORT();
}
