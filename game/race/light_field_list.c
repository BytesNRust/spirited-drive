/* port (the new light): the list of fixed point lights; light_field_list.h says what it is. The numbers of a tunnel's lamp are those of the light the game draws today (drive_light_tunnel_lamps.c, which
 * says why), copied: that code is to go when this one takes its place. */
#include "game/race/light_field_list.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TUNNEL_REACH 1.8f         /* nodes, across the road */
#define TUNNEL_REACH_ALONG 1.3f   /* nodes, along it */
static const float TUNNEL_AMBER[3] = { 1.0f, 0.82f, 0.5f };
enum { WINDOW_SPARE = 2 };        /* a point of a node's row may stand this many nodes' length from the node's place */

static int by_node(const void *a, const void *b)
{
    const LightFieldPoint *x = a, *y = b;
    return x->node < y->node ? -1 : x->node > y->node;
}

static void widen(LightFieldList *list, int nodes) { list->window = nodes + WINDOW_SPARE > list->window ? nodes + WINDOW_SPARE : list->window; }

static void add_line(LightFieldList *list, const TrackNodeLightLamp *lamp)
{
    const float top = fmaxf(lamp->rgb[0], fmaxf(lamp->rgb[1], lamp->rgb[2]));
    if (lamp->tunnel || top <= 0.0f) return;
    LightFieldPoint *const p = &list->point[list->count++];
    *p = (LightFieldPoint){ .node = lamp->node, .x = lamp->x, .z = lamp->z, .strength = top, .reach = lamp->reach,
                            .along = { lamp->along[0], lamp->along[1] }, .reach_along = lamp->reach_along, .strip = lamp->strip, .inside = lamp->inside };
    for (int k = 0; k < 3; k++) p->colour[k] = lamp->rgb[k] / top;
}

static void add_tunnel(LightFieldList *list, const LightFieldSources *sources, const TunnelLamp *lamp)
{
    float reach = TUNNEL_REACH, along = TUNNEL_REACH_ALONG, strength = sources->tunnel_strength, colour[3];
    memcpy(colour, TUNNEL_AMBER, sizeof colour);
    double percent = 0.0, nodes = 0.0;
    float cast[3];
    const int written = sources->file != NULL ? track_light_tunnel_lamp_at(sources->file, lamp->node, &percent, cast, &nodes) : 0;
    if (written & TRACK_LIGHT_TUNNEL_LAMP_STRENGTH) strength *= (float)(percent / 100.0);
    if (written & TRACK_LIGHT_TUNNEL_LAMP_COLOUR) memcpy(colour, cast, sizeof colour);
    if (written & TRACK_LIGHT_TUNNEL_LAMP_REACH) reach = (float)nodes, along = reach * (TUNNEL_REACH_ALONG / TUNNEL_REACH);
    if (strength <= 0.0f) return;   /* Lamps 0: no lamp */
    LightFieldPoint *const p = &list->point[list->count++];
    *p = (LightFieldPoint){ .node = lamp->node, .x = lamp->x, .z = lamp->z, .strength = strength, .reach = reach * lamp->spacing,
                            .along = { lamp->along[0], lamp->along[1] }, .reach_along = along * lamp->spacing, .tunnel = 1 };
    memcpy(p->colour, colour, sizeof p->colour);
    widen(list, (int)ceilf(reach));
}

int light_field_list_make(const LightFieldSources *sources, LightFieldList *list)
{
    memset(list, 0, sizeof *list);
    list->nodes = sources->nodes, list->ring = sources->ring;
    widen(list, sources->line_reach_nodes);
    const size_t most = (size_t)(sources->line_count > 0 ? sources->line_count : 0) + sources->tunnel_count;
    if (most == 0) return 1;
    list->point = calloc(most, sizeof *list->point);
    if (list->point == NULL) return 0;
    for (int i = 0; i < sources->line_count; i++) add_line(list, &sources->lines[i]);
    for (size_t i = 0; i < sources->tunnel_count; i++) add_tunnel(list, sources, &sources->tunnel[i]);
    qsort(list->point, (size_t)list->count, sizeof *list->point, by_node);
    return 1;
}

void light_field_list_free(LightFieldList *list)
{
    free(list->point);
    memset(list, 0, sizeof *list);
}

static void add_one(const LightFieldPoint *p, float x, float z, float open, float light[3])
{
    double dx = x - p->x, dz = z - p->z, distance;
    if (p->reach_along > 0.0f) {   /* an ellipse: the distance along the road counts as reach / reach_along times as far */
        const double on = (dx * p->along[0] + dz * p->along[1]) * p->reach / p->reach_along, across = dx * p->along[1] - dz * p->along[0];
        distance = sqrt(on * on + across * across);
    } else
        distance = sqrt(dx * dx + dz * dz);
    const float f = track_node_light_lamp_falloff((float)distance, p->reach);
    if (f <= 0.0f) return;
    const float through = p->tunnel || p->inside ? 1.0f : open;
    const float amount = through * fminf(p->strength * f, 1.0f);   /* clipped before the colour: a strong lamp is brighter near, not whiter */
    for (int k = 0; k < 3; k++) {
        const float own = p->colour[k] * amount, room = 1.0f - light[k];
        if (room > 0.0f) light[k] += room * own;
    }
}

void light_field_list_add(const LightFieldList *list, uint32_t node, float x, float z, float open, float light[3])
{
    if (list->count == 0 || list->nodes == 0) return;
    const int64_t size = (int64_t)list->nodes, at = (int64_t)(node % list->nodes);
    const int turns = list->ring && 2 * (int64_t)list->window < size ? 1 : 0;   /* a ring shorter than the window is all in it once */
    const int64_t window = list->ring && !turns ? size : list->window;
    for (int w = -turns; w <= turns; w++) {   /* the lamps just past the end are just before the start */
        const int64_t lo = at - window - (int64_t)w * size, hi = at + window - (int64_t)w * size;
        int a = 0, b = list->count;
        while (a < b) {
            const int mid = (a + b) / 2;
            if ((int64_t)list->point[mid].node < lo) a = mid + 1;
            else b = mid;
        }
        for (int i = a; i < list->count && (int64_t)list->point[i].node <= hi; i++) add_one(&list->point[i], x, z, open, light);
    }
}
