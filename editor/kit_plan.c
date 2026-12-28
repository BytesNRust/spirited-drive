#include "kit_plan.h"
#include "kit_reshape.h"

#include "game/race/light_synth.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <limits.h>
#include <math.h>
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
        const uint8_t *raw = tri->data + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE;   /* the verge bytes a side, the height, the angle of the fall */
        const int angle = ((raw[0x16] | raw[0x17] << 8) + 0x2000) % 0x4000;
        out->height[i] = (float)(node.position.y / 65536.0);
        out->bank[i] = (float)((angle - 0x2000) * 360.0 / 0x4000);
        out->width[i] = (float)((raw[0] + raw[1]) / 8.0);
        for (int f = 0; f < KIT_ROAD_FIELDS; ++f) out->field[f][i] = (uint8_t)kit_road_value(tri, (int)i, (KitRoadField)f);
        kit_road_profile(tri, (int)i, out->profile[i]);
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

/* marks the nodes where a field is not the base's: none when the kit has no base to read */
static void mark_changed(const char *kit, KitPlan *out)
{
    char rel[64], path[PATH_MAX];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    Tri base;
    memset(out->changed, 0, sizeof out->changed);
    snprintf(rel, sizeof rel, "base/%d/road.tri", out->stage);
    uint8_t *data = fsio_find_ci(kit, rel, path, sizeof path) ? fsio_read_file(path, &size, &err) : NULL;
    if (data != NULL && tri_open(&base, data, size) == TRI_OK)
        for (int i = 0; i < out->nodes && (uint32_t)i < base.node_count; ++i) {
            KitRoadPoint was[KIT_ROAD_POINTS];
            kit_road_profile(&base, i, was);
            out->changed[i] |= out->reshaped && hypot(out->centre[i].x - out->base[i].x, out->centre[i].z - out->base[i].z) > 0.01;
            for (int k = 0; k < KIT_ROAD_POINTS; ++k) out->changed[i] |= out->profile[i][k].height != was[k].height;
            for (int f = 0; f < KIT_ROAD_FIELDS; ++f)
                out->changed[i] |= out->field[f][i] != kit_road_value(&base, i, (KitRoadField)f);
        }
    free(data);
}

static int heading_of(const uint8_t *tri, int node)
{
    const uint8_t *p = tri + TRI_NODES_OFFSET + (size_t)node * TRI_NODE_SIZE + 0x18;
    return (p[0] | p[1] << 8) & 0x3fff;
}

/* the road the list's cuts and repeats make of the one in `data` */
static int spliced_road(const uint8_t *data, size_t size, const RoadReshapeList *list, KitPlan *out, char *why, size_t cap)
{
    ExchangeError err = { { 0 } };
    uint8_t *spliced = NULL;
    size_t spliced_size = 0;
    Tri tri;
    if (!road_reshape_splice(data, size, list, &spliced, &spliced_size, &err) || tri_open(&tri, spliced, spliced_size) != TRI_OK) {
        snprintf(why, cap, "%s", err.message[0] != '\0' ? err.message : "the cut road does not read");
        free(spliced);
        return 0;
    }
    out->scenery_left = road_reshape_scenery_left(data, size, list);
    out->built_nodes = (int)tri.node_count;
    for (int i = 0; i < out->built_nodes; ++i) {
        TriNode n;
        tri_node(&tri, (uint32_t)i, &n);
        out->built[i] = point(n.position.x, n.position.z);
    }
    free(spliced);
    return 1;
}

/* the road the game builds: the stretches drawn anew, then the cuts and repeats; the list's numbers stay the tables' */
static int built_road(const char *kit, int stage, const uint8_t *data, size_t size, const RoadReshapeList *list, KitPlan *out, char *why, size_t cap)
{
    uint8_t *road = malloc(size);
    if (road == NULL) return snprintf(why, cap, "out of memory"), 0;
    memcpy(road, data, size);
    size_t made = size;
    RoadReshapeList splices = *list;
    KitNumbering numbering;
    int ok = kit_redraw_apply(kit, stage, &road, &made, &splices, &numbering, why, cap);
    if (ok && (numbering.redraws > 0 || splices.splice_count > 0)) ok = spliced_road(road, made, &splices, out, why, cap);
    free(road);
    if (!ok) return 0;
    out->redraws = numbering.redraws;
    memcpy(out->redraw, numbering.redraw, sizeof out->redraw);
    out->splices = list->splice_count;
    memcpy(out->splice, list->splice, sizeof out->splice);
    return 1;
}

/* the stage's reshape.tsv over the road in `data`, the places and headings before it kept in `out` */
static int reshape(const char *kit, int stage, uint8_t *data, size_t size, KitPlan *out, char *why, size_t cap)
{
    Tri tri;
    if (tri_open(&tri, data, size) != TRI_OK) return 1;   /* read_tri says it */
    int was[TRI_NODE_CAPACITY];
    const int count = (int)tri.node_count;
    for (int i = 0; i < count; ++i) {
        TriNode n;
        tri_node(&tri, (uint32_t)i, &n);
        out->base[i] = point(n.position.x, n.position.z);
        was[i] = heading_of(data, i);
    }
    RoadReshapeList list;
    if (!kit_reshape_apply(kit, stage, data, size, &list, &out->reshaped, why, cap)) return 0;
    out->built_nodes = count;
    if (!built_road(kit, stage, data, size, &list, out, why, cap)) return 0;
    for (int i = 0; i < count; ++i) out->turn[i] = (double)(((heading_of(data, i) - was[i] + 0x6000) & 0x3fff) - 0x2000) / 0x4000 * 2 * 3.14159265358979323846;
    return 1;
}

void kit_plan_to_base(const KitPlan *plan, double *x, double *z)
{
    if (!plan->reshaped || plan->nodes == 0) return;
    int best = 0;
    double reach = -1;
    for (int i = 0; i < plan->nodes; ++i) {
        const double d = hypot(plan->centre[i].x - *x, plan->centre[i].z - *z);
        if (reach < 0 || d < reach) best = i, reach = d;
    }
    const double vx = *x - plan->centre[best].x, vz = *z - plan->centre[best].z, c = cos(plan->turn[best]), s = sin(plan->turn[best]);
    *x = plan->base[best].x + vx * c - vz * s;
    *z = plan->base[best].z + vx * s + vz * c;
}

/* the `tunnel FROM TO` lines of a light or places file (the track's, or a time's zone) and the light file's `lamp NODE`, on the plan's nodes; a file that
 * is not there marks none */
static void mark_lights(const char *kit, int stage, const char *name, KitPlan *out)
{
    char path[PATH_MAX], line[256];
    snprintf(path, sizeof path, "%s/stage%d/%s", kit, stage, name);
    FILE *f = fopen(path, "r");
    if (f == NULL) return;
    while (fgets(line, sizeof line, f) != NULL) {
        unsigned from = 0, to = 0;
        if (sscanf(line, " tunnel %u %u", &from, &to) == 2)
            for (unsigned i = from; i <= to && i < (unsigned)out->nodes; ++i) out->light[i] |= KIT_PLAN_TUNNEL;
        else if (sscanf(line, " lamp %u", &from) == 1 && from < (unsigned)out->nodes)
            out->light[from] |= KIT_PLAN_LAMP;
    }
    fclose(f);
}

/* the road property's roof, by the rule the light synthesis reads it with: the tunnel bit and not the open one beside it */
static void mark_roofs(KitPlan *out)
{
    for (int i = 0; i < out->nodes; ++i)
        if ((out->field[KIT_ROAD_PROPERTY][i] & (LIGHT_SYNTH_PROPERTY_TUNNEL | LIGHT_SYNTH_PROPERTY_OPEN)) == LIGHT_SYNTH_PROPERTY_TUNNEL) out->light[i] |= KIT_PLAN_ROOF;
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
    out->reshaped = out->splices = out->redraws = out->built_nodes = out->scenery_left = 0;
    if (!reshape(kit, stage, data, size, out, why, cap)) {
        free(data);
        return 0;
    }
    const int ok = tri_open(&tri, data, size) == TRI_OK && read_tri(&tri, out);
    if (!ok) snprintf(why, cap, "stage %d: the road does not read", stage), out->nodes = out->marks = 0;
    memset(out->light, 0, sizeof out->light);
    mark_lights(kit, stage, "light.txt", out);
    mark_lights(kit, stage, "places.txt", out);
    mark_roofs(out);
    free(data);
    if (ok) mark_changed(kit, out);
    return ok;
}

#define TURN_GAIN 1.3   /* the road lies on its side only when that draws it this much larger */

void kit_plan_fit(const KitPlan *plan, View *v, int width, int height)
{
    double x0 = plan->centre[0].x, x1 = x0, z0 = plan->centre[0].z, z1 = z0;
    for (int i = 0; i < plan->nodes; ++i) {
        const KitPlanPoint side[2] = { plan->left[i], plan->right[i] };
        for (int s = 0; s < 2; ++s) x0 = fmin(x0, side[s].x), x1 = fmax(x1, side[s].x), z0 = fmin(z0, side[s].z), z1 = fmax(z1, side[s].z);
    }
    v->width = width, v->height = height;
    v->cx = (x0 + x1) / 2, v->cz = (z0 + z1) / 2;
    const double wide = width - 2 * VIEW_MARGIN, high = height - 2 * VIEW_MARGIN, dx = fmax(x1 - x0, VIEW_MIN_SPAN), dz = fmax(z1 - z0, VIEW_MIN_SPAN);
    const double up = fmin(wide / dx, high / dz), aside = fmin(wide / dz, high / dx);
    v->turned = aside > up * TURN_GAIN;
    v->scale = v->turned ? aside : up;
    v->scale = fmin(fmax(v->scale, KIT_PLAN_SCALE_MIN), VIEW_SCALE_MAX);
}

void kit_plan_free(KitPlan *plan)
{
    memset(plan, 0, sizeof *plan);
}
