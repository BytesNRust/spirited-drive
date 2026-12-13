#include "scenery_ops.h"

#include "formats/tri.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* the node's position and its right on the plan, metres: the heading is 14-bit, 0 along +z, positive to the right */
static void node_axes(const TrackGenNode *n, double *x, double *z, double *rx, double *rz)
{
    const double h = n->heading * (2 * 3.14159265358979323846 / 0x4000);
    *x = n->position[0] / 65536.0, *z = n->position[2] / 65536.0;
    *rx = cos(h), *rz = -sin(h);
}

int scenery_place_at(const TrackGenNode *nodes, int count, double x, double z, int *node, double *side_m)
{
    int best = -1;
    double best_d = 0;
    for (int i = 0; i < count; ++i) {
        const double dx = x - nodes[i].position[0] / 65536.0, dz = z - nodes[i].position[2] / 65536.0, d = dx * dx + dz * dz;
        if (best < 0 || d < best_d) best = i, best_d = d;
    }
    if (best < 0 || best_d > (double)TRACK_SCENERY_SIDE_MAX_M * TRACK_SCENERY_SIDE_MAX_M) return 0;
    double nx, nz, rx, rz;
    node_axes(&nodes[best], &nx, &nz, &rx, &rz);
    *node = best;
    *side_m = round(((x - nx) * rx + (z - nz) * rz) * 2) / 2;
    return 1;
}

void scenery_position(const TrackGenNode *nodes, int count, const TrackSceneryItem *item, double *x, double *z)
{
    if (count <= 0) {
        *x = *z = 0;
        return;
    }
    double nx, nz, rx, rz;
    node_axes(&nodes[item->node < count ? item->node : count - 1], &nx, &nz, &rx, &rz);
    *x = nx + rx * item->side_m, *z = nz + rz * item->side_m;
}

int scenery_add(Trace *t, const TrackSceneryItem *item)
{
    if (t->scenery_count >= TRI_SCENERY_MAX) return 0;
    const TrackSceneryItem copy = *item;   /* it may be one of the list's own */
    TrackSceneryItem *more = realloc(t->scenery, sizeof *more * (size_t)(t->scenery_count + 1));
    if (more == NULL) return 0;
    t->scenery = more;
    t->scenery[t->scenery_count++] = copy;
    return 1;
}

void scenery_remove(Trace *t, int index)
{
    if (index < 0 || index >= t->scenery_count) return;
    memmove(t->scenery + index, t->scenery + index + 1, sizeof *t->scenery * (size_t)(t->scenery_count - index - 1));
    --t->scenery_count;
}

int scenery_copy(Trace *t, int index, int node_count)
{
    if (index < 0 || index >= t->scenery_count) return -1;
    TrackSceneryItem item = t->scenery[index];
    item.node += SCENERY_COPY_NODES;
    if (item.node >= node_count && node_count > 0) item.node = node_count - 1;
    return scenery_add(t, &item) ? t->scenery_count - 1 : -1;
}
