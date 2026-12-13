#include "kit_plan.h"

#include "studio/track_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The TRI's own units, as the game reads them (game/race/track_geometry.c, track_objects.c): positions 16.16 m, a row's deltas * 0x200, a scenery offset * 0x100.
 * The editor links none of the game's code; test_editor_kit_plan compares these with the game's decoders. */
enum { ROW_DELTA = 1 << 9, SCENERY_OFFSET = 1 << 8 };

static KitPlanPoint point(int64_t x, int64_t z) { return (KitPlanPoint){ (double)x / 65536.0, (double)z / 65536.0 }; }

/* the outermost point of a chain of five deltas from the row's middle */
static KitPlanPoint outer(const TriNode *node, const TriPoint *middle, const TriPoint chain[5])
{
    int64_t x = middle->x, z = middle->z;
    for (int i = 0; i < 5; ++i) x += chain[i].x, z += chain[i].z;
    return point(node->position.x + x * ROW_DELTA, node->position.z + z * ROW_DELTA);
}

static int read_tri(const Tri *tri, KitPlan *out)
{
    if (tri->node_count > TRI_NODE_CAPACITY || tri->scenery_count > TRI_SCENERY_MAX) return 0;
    TriSegment segment;
    for (uint32_t i = 0; i < tri->node_count; ++i) {
        TriNode node;
        if (tri_node(tri, i, &node) != TRI_OK) return 0;
        if (i % TRI_NODES_PER_SEGMENT == 0 && tri_segment(tri, i / TRI_NODES_PER_SEGMENT, &segment) != TRI_OK) return 0;
        const TriRow *row = &segment.rows[i % TRI_NODES_PER_SEGMENT];
        out->centre[i] = point(node.position.x, node.position.z);
        out->right[i] = outer(&node, &row->middle, row->right);
        out->left[i] = outer(&node, &row->middle, row->left);
    }
    for (uint32_t i = 0; i < tri->scenery_count; ++i) {
        TriScenery object;
        TriNode node;
        if (tri_scenery(tri, i, &object) != TRI_OK || tri_node(tri, (uint32_t)object.node & (tri->ring_nodes - 1), &node) != TRI_OK) return 0;
        out->mark[i] = point(node.position.x + (int64_t)object.x * SCENERY_OFFSET, node.position.z + (int64_t)object.z * SCENERY_OFFSET);
    }
    out->nodes = (int)tri->node_count;
    out->marks = (int)tri->scenery_count;
    out->circuit = tri_is_circuit(tri);
    return 1;
}

int kit_plan_load(const char *kit, int stage, KitPlan *out, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    uint8_t *data = NULL;
    size_t size = 0;
    Tri tri;
    out->stage = stage;
    out->nodes = out->marks = out->circuit = 0;
    if (!track_kit_road(kit, stage, &data, &size, &err)) {
        snprintf(why, cap, "%s", err.message);
        return 0;
    }
    const int ok = tri_open(&tri, data, size) == TRI_OK && read_tri(&tri, out);
    if (!ok) snprintf(why, cap, "stage %d: the road does not read", stage), out->nodes = out->marks = 0;
    free(data);
    return ok;
}

void kit_plan_free(KitPlan *plan)
{
    memset(plan, 0, sizeof *plan);
}
