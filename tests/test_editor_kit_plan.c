/* The plan of a whole track's stage (editor/kit_plan.h) against the CD's TRI the kit was made from: every node, the terrain rows' outline and the scenery.
 * usage: test_editor_kit_plan KIT CD (run by editor_kit_plan.sh) */
#include "kit_plan.h"

#include "formats/tri.h"
#include "race/track_geometry.h"
#include "race/track_objects.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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
    return TEST_REPORT();
}
