// A whole track's road reshaped from the plan (editor/kit_reshape.h): a drag writes one line of stage1/reshape.tsv, the plan shows the moved road,
// a place on it maps back to the base road's, a second drag of the same stretch adds to that line, a refused one writes nothing, Undo takes it back.
// usage: test_editor_kit_reshape KIT
#include "kit_plan.h"
#include "kit_points.h"
#include "kit_reshape.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

#include "formats/road_reshape.h"

#include <math.h>
#include <stdlib.h>

static KitPlan base, moved;
static char text[4096], path[1024], why[320];

static const char *list_text(const char *kit)
{
    snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_RESHAPE_FILE);
    FILE *f = fopen(path, "rb");
    text[0] = '\0';
    if (f != NULL) {
        text[fread(text, 1, sizeof text - 1, f)] = '\0';
        fclose(f);
    }
    return text;
}

static void write_stage_file(const char *kit, const char *name, const char *with)
{
    snprintf(path, sizeof path, "%s/stage1/%s", kit, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        fputs(with, f);
        fclose(f);
    }
}

/* a stretch drawn anew makes the road longer: the plan draws it, and every node past it is numbered so much higher */
static void test_redrawn(const char *kit)
{
    static KitNumbering numbering;
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_RESHAPE_FILE), path));
    CHECK(kit_plan_load(kit, 1, &base, why, sizeof why) && base.redraws == 0);
    write_stage_file(kit, KIT_REDRAW_FILE, "redraw 4 36 40 120\n");
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(moved.redraws == 1 && moved.built_nodes > moved.nodes);
    const int added = moved.built_nodes - moved.nodes;
    CHECK(added > 0 && hypot(moved.built[36 + added].x - base.centre[36].x, moved.built[36 + added].z - base.centre[36].z) < 0.5);

    kit_numbering(kit, 1, &numbering);
    unsigned built = 0;
    CHECK(kit_reshape_built_node(&numbering, 100, (unsigned)base.nodes, &built) == (unsigned)(100 + added) && built == (unsigned)(base.nodes + added));
    CHECK(kit_reshape_built_node(&numbering, 2, (unsigned)base.nodes, &built) == 2);
    CHECK(kit_reshape_built_node(&numbering, 20, (unsigned)base.nodes, &built) == (unsigned)(4 + (20 - 4) * (32 + added) / 32));
    size_t size = strlen("lamp 100\n");
    char *out = kit_reshape_built_text(&numbering, strdup("lamp 100\n"), &size);
    char want[32];
    snprintf(want, sizeof want, "lamp %d\n", 100 + added);
    CHECK(out != NULL && size == strlen(want) && memcmp(out, want, size) == 0);
    free(out);

    /* a cut past it: in the tables' nodes, on the road already longer */
    write_stage_file(kit, KIT_RESHAPE_FILE, "first\tat\tlast\tdx\tdz\ncut\t60\t8\n");
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why) && moved.built_nodes == moved.nodes + added - 8);
    kit_numbering(kit, 1, &numbering);
    CHECK(kit_reshape_built_node(&numbering, 100, (unsigned)base.nodes, &built) == (unsigned)(100 + added - 8));
    size = strlen("lamp 100\n");
    out = kit_reshape_built_text(&numbering, strdup("lamp 100\n"), &size);
    snprintf(want, sizeof want, "lamp %d\n", 100 + added - 8);
    CHECK(out != NULL && size == strlen(want) && memcmp(out, want, size) == 0);
    free(out);
}

/* the stretch drawn from the plan: written whole segments, taken back and made again by Undo, refused without a change */
static void test_drawn_from_the_plan(const char *kit)
{
    static KitPlan drawn;
    KitRoadHistory history = { 0 };
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_RESHAPE_FILE), path));
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_REDRAW_FILE), path));
    const double through[1][2] = { { 40, 120 } };
    CHECK(kit_redraw_set(kit, 1, 5, 33, through, 1, &history, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 1 && drawn.redraw[0].first == 4 && drawn.redraw[0].last == 36);

    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 0);
    CHECK(kit_road_step(&history, 1, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 1);

    CHECK(!kit_redraw_set(kit, 1, 40, 48, through, 1, &history, why, sizeof why) && why[0] != '\0');   /* too short to draw anew */
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 1);

    const double other[1][2] = { { 60, 120 } };   /* the same stretch drawn again takes its place */
    CHECK(kit_redraw_set(kit, 1, 4, 36, other, 1, &history, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 1);

    CHECK(!kit_redraw_remove(kit, 1, 100, 120, &history, why, sizeof why));
    CHECK(kit_redraw_remove(kit, 1, 20, 20, &history, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 0);
    kit_road_history_free(&history);
}

/* a stretch mirrored: a line of its own, the same way again takes it back, the two ways add up; a drawn stretch is not mirrored over */
static void test_mirrored_from_the_plan(const char *kit)
{
    static KitPlan drawn;
    KitRoadHistory history = { 0 };
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_RESHAPE_FILE), path));
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_REDRAW_FILE), path));
    CHECK(kit_redraw_mirror(kit, 1, 5, 33, ROAD_MIRROR_LEFT_RIGHT, &history, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 1 && drawn.redraw[0].first == 4 && drawn.redraw[0].last == 36);
    CHECK(drawn.built_nodes == drawn.nodes);
    CHECK(kit_redraw_mirrored(kit, 1, 4, 36) == ROAD_MIRROR_LEFT_RIGHT);
    CHECK(kit_redraw_mirror(kit, 1, 4, 36, ROAD_MIRROR_FRONT_BACK, &history, why, sizeof why));
    CHECK(kit_redraw_mirrored(kit, 1, 4, 36) == (ROAD_MIRROR_LEFT_RIGHT | ROAD_MIRROR_FRONT_BACK));
    CHECK(kit_redraw_mirror(kit, 1, 4, 36, ROAD_MIRROR_LEFT_RIGHT, &history, why, sizeof why));
    CHECK(kit_redraw_mirror(kit, 1, 4, 36, ROAD_MIRROR_FRONT_BACK, &history, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &drawn, why, sizeof why) && drawn.redraws == 0);
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_redraw_mirrored(kit, 1, 4, 36) == ROAD_MIRROR_FRONT_BACK);

    const double through[1][2] = { { 40, 312 } };
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_REDRAW_FILE), path));
    CHECK(kit_redraw_set(kit, 1, 36, 68, through, 1, &history, why, sizeof why));
    CHECK(!kit_redraw_mirror(kit, 1, 36, 68, ROAD_MIRROR_LEFT_RIGHT, &history, why, sizeof why) && why[0] != '\0');
    remove((snprintf(path, sizeof path, "%s/stage1/%s", kit, KIT_REDRAW_FILE), path));   /* the kit goes on to the script's steps */
    kit_road_history_free(&history);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const char *kit = argc == 2 ? argv[1] : "";
    KitRoadHistory history = { 0 };
    CHECK(kit_plan_load(kit, 1, &base, why, sizeof why));
    CHECK(!base.reshaped);

    CHECK(kit_reshape_drag(kit, 1, 4, 24, 44, 6.0, 0.0, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "4\t24\t44\t6\t0\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(moved.reshaped);
    CHECK(fabs(moved.centre[24].x - base.centre[24].x - 6.0) < 0.01);
    CHECK(fabs(moved.centre[4].x - base.centre[4].x) < 0.01 && fabs(moved.centre[44].x - base.centre[44].x) < 0.01);
    CHECK(moved.changed[24] && !moved.changed[60]);

    double x = moved.centre[24].x, z = moved.centre[24].z;
    kit_plan_to_base(&moved, &x, &z);
    CHECK(fabs(x - base.centre[24].x) < 0.01 && fabs(z - base.centre[24].z) < 0.01);
    x = moved.centre[100].x + 3, z = moved.centre[100].z;
    kit_plan_to_base(&moved, &x, &z);
    CHECK(fabs(x - base.centre[100].x - 3) < 0.01 && fabs(z - base.centre[100].z) < 0.01);

    CHECK(kit_reshape_drag(kit, 1, 4, 24, 44, 2.0, 0.0, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "4\t24\t44\t8\t0\n") != NULL && strstr(text, "\t6\t0\n") == NULL);

    char *const before = strdup(list_text(kit));
    CHECK(!kit_reshape_drag(kit, 1, 4, 24, 44, 400.0, 0.0, &history, why, sizeof why));
    CHECK(why[0] != '\0' && strcmp(before, list_text(kit)) == 0);
    /* said in plain words, by the point: no file name, no node number */
    CHECK(strncmp(why, "point ", 6) == 0 && strstr(why, "the road would") != NULL);
    CHECK(strstr(why, "reshape.tsv") == NULL && strstr(why, "node") == NULL);
    CHECK(!kit_reshape_drag(kit, 1, 4, 5, 7, 1.0, 0.0, &history, why, sizeof why));
    free(before);

    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(strstr(list_text(kit), "4\t24\t44\t6\t0\n") != NULL);
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(fabs(moved.centre[24].x - base.centre[24].x) < 0.01);

    /* whole segments: nodes 42 to 57 picked are segments 10 to 14, nodes 40 to 59 */
    CHECK(kit_plan_load(kit, 1, &base, why, sizeof why));
    const int nodes = base.nodes;
    CHECK(kit_reshape_splice(kit, 1, 42, 57, 1, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "insert\t60\t20\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(moved.nodes == nodes && moved.built_nodes == nodes + 20 && moved.splices == 1);
    CHECK(!kit_reshape_splice(kit, 1, 50, 70, -1, &history, why, sizeof why));   /* over the repeated one */
    CHECK(strstr(why, "already cut or repeated") != NULL && strstr(why, "Take cut or repeat away") != NULL && strstr(list_text(kit), "cut\t") == NULL);
    CHECK(kit_reshape_splice(kit, 1, 42, 57, 1, &history, why, sizeof why));   /* Repeat pressed again: one more copy */
    CHECK(strstr(list_text(kit), "insert\t60\t20\ninsert\t60\t20\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(moved.built_nodes == nodes + 40 && moved.splices == 2);
    CHECK(!kit_reshape_splice(kit, 1, 46, 57, 1, &history, why, sizeof why));   /* part of a repeated stretch */
    CHECK(strstr(why, "already cut or repeated") != NULL);
    CHECK(kit_reshape_unsplice(kit, 1, 44, 44, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "insert\t") == NULL);
    CHECK(!kit_reshape_unsplice(kit, 1, 44, 44, &history, why, sizeof why));
    CHECK(kit_reshape_splice(kit, 1, 42, 57, -1, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "cut\t40\t20\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(moved.built_nodes == nodes - 20);
    CHECK(!kit_reshape_splice(kit, 1, 0, 3, -1, &history, why, sizeof why));   /* the first segment stays */
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(strstr(list_text(kit), "cut\t") == NULL);
    kit_road_history_free(&history);

    /* where the road nears what a reshape refuses: three nodes 5 m apart on a straight, on a curve of 30 m, on one of 22 m; nodes over 9.8 m apart */
    CHECK(kit_road_limit(0, 0, 0, 5, 0, 10) == KIT_ROAD_EASY);
    CHECK(kit_road_limit(30, 0, 30 * cos(1.0 / 6), 30 * sin(1.0 / 6), 30 * cos(2.0 / 6), 30 * sin(2.0 / 6)) == KIT_ROAD_TIGHT);
    CHECK(kit_road_limit(22, 0, 22 * cos(5.0 / 22), 22 * sin(5.0 / 22), 22 * cos(10.0 / 22), 22 * sin(10.0 / 22)) == KIT_ROAD_LIMIT);
    CHECK(kit_road_limit(0, 0, 0, 9.9, 0, 19.8) == KIT_ROAD_LIMIT);

    /* the road's points (kit_points.h): handles on its nodes, one every 16 and one on the last; a point dragged reshapes between its neighbours */
    KitPoints points;
    CHECK(kit_points_load(kit, 1, &points, why, sizeof why));
    CHECK(points.count > 3 && points.node[0] == 0 && points.node[1] == 16 && points.node[2] == 32 && points.node[points.count - 1] == nodes - 1);
    for (int i = 1; i < points.count; ++i) CHECK(points.node[i] - points.node[i - 1] >= 2);
    CHECK(!kit_points_movable(&points, 0) && kit_points_movable(&points, 1) && !kit_points_movable(&points, points.count - 1));
    CHECK(kit_plan_load(kit, 1, &base, why, sizeof why));
    CHECK(kit_points_move(kit, 1, 2, 3.0, 0.0, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "16\t32\t48\t3\t0\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(fabs(moved.centre[32].x - base.centre[32].x - 3.0) < 0.01 && fabs(moved.centre[16].x - base.centre[16].x) < 0.01);
    CHECK(!kit_points_move(kit, 1, 0, 1.0, 0.0, &history, why, sizeof why) && why[0] != '\0');

    const int count = points.count;
    CHECK(kit_points_insert(kit, 1, 1, &history, why, sizeof why));   /* a point halfway to the next: the road stays */
    CHECK(kit_points_load(kit, 1, &points, why, sizeof why));
    CHECK(points.count == count + 1 && points.node[2] == 24 && points.node[3] == 32);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why) && fabs(moved.centre[32].x - base.centre[32].x - 3.0) < 0.01);
    CHECK(kit_points_remove(kit, 1, 2, &history, why, sizeof why));
    CHECK(kit_points_load(kit, 1, &points, why, sizeof why) && points.count == count && points.node[2] == 32);
    CHECK(!kit_points_remove(kit, 1, 0, &history, why, sizeof why));
    CHECK(kit_road_step(&history, 0, why, sizeof why));   /* Undo: the removed point is back */
    CHECK(kit_points_load(kit, 1, &points, why, sizeof why) && points.count == count + 1);
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_points_load(kit, 1, &points, why, sizeof why) && points.count == count);
    CHECK(strstr(list_text(kit), "16\t32\t48") == NULL);
    kit_road_history_free(&history);

    /* a point's height, bank and width: changes by so much, one line of the list however many times */
    CHECK(kit_plan_load(kit, 1, &base, why, sizeof why));
    CHECK(kit_points_shape(kit, 1, 2, 0.5, 0.0, 0.0, &history, why, sizeof why));
    CHECK(kit_points_shape(kit, 1, 2, 0.0, 2.0, 1.0, &history, why, sizeof why));
    CHECK(strstr(list_text(kit), "16\t32\t48\t0\t0\t0.5\t2\t1\n") != NULL);
    CHECK(kit_plan_load(kit, 1, &moved, why, sizeof why));
    CHECK(fabsf(moved.height[32] - base.height[32] - 0.5f) < 0.01f);
    CHECK(fabsf(moved.bank[32] - base.bank[32] - 2.0f) < 0.05f);
    CHECK(fabsf(moved.width[32] - base.width[32] - 1.0f) < 0.01f);
    CHECK(fabsf(moved.width[16] - base.width[16]) < 0.01f && moved.changed[32]);
    CHECK(!kit_points_shape(kit, 1, 2, 0.0, 0.0, 100.0, &history, why, sizeof why) && why[0] != '\0');
    CHECK(!kit_points_shape(kit, 1, 0, 1.0, 0.0, 0.0, &history, why, sizeof why));
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(kit_road_step(&history, 0, why, sizeof why));
    CHECK(strstr(list_text(kit), "16\t32\t48") == NULL);
    kit_road_history_free(&history);

    /* where a node of the tables is on the road the game builds: nodes 100..199 are cut and the 20 before node 60 repeated */
    KitNumbering list = { 0 };
    list.list.splice_count = 2;
    list.list.splice[0] = (RoadSplice){ 60, 20 };
    list.list.splice[1] = (RoadSplice){ 100, -100 };
    unsigned built = 0;
    CHECK(kit_reshape_built_node(&list, 10, 400, &built) == 10 && built == 320);
    CHECK(kit_reshape_built_node(&list, 75, 400, &built) == 95);
    CHECK(kit_reshape_built_node(&list, 150, 400, &built) == 120);   /* cut: the road goes on at the join */
    CHECK(kit_reshape_built_node(&list, 399, 400, &built) == 319);
    test_redrawn(kit);
    test_drawn_from_the_plan(kit);
    test_mirrored_from_the_plan(kit);
    return TEST_REPORT();
}
