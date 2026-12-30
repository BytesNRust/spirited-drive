/* The light made for a track: the lamps of its tunnels and caverns (drive_light.c makes the rest; drive_light_private.h is what they share).
 * Split out of drive_light.c; no behaviour change. */
#include "viewer/drive_light_private.h"
#include "game/race/light_field.h"
#include "game/race/track_node_light.h"
#include "game/race/track_light_file.h"
#include "game/race/tunnel_lamps.h"

static int tunnel_lamp_by_node(const void *a, const void *b)
{
    const TrackNodeLightLamp *x = a, *y = b;
    return x->node < y->node ? -1 : x->node > y->node;
}

/* port (tunnel_lamps): the lamps of the track's tunnels and caverns (the lamp textures of tunnel_lamp_textures.c) joined to the light's lamp list, at night: each lights a pool under it over the tunnel's own light
 * (view_tables.c's lamp_polygon_tunnel). Their reach is 1.8 nodes (the search window, TUNNEL_LAMP_REACH_NODES, is wider); nothing is baked into the rows, so a dark tunnel_tone is not scaled by them. */
enum { TUNNEL_LAMPS_MAX = 1024, TUNNEL_LAMP_REACH_NODES = 3 };
#define TUNNEL_LAMP_STRENGTH 3.0f   /* 300 percent: at 5.0 the pool saturated the tunnel tables by half its reach and the lamps (every 2 nodes, both sides) joined into one flat band, no pools (chase view, tunnel_tone 50) */
#define TUNNEL_LAMP_DAY_STRENGTH 1.5f   /* by day (tunnel_lamps 2: dawn, day, dusk) the same pools, at half: the day's tunnel is lit more than the night's, and at 3.0 the road turned strongly amber, brighter than at night (the day captures of 2026-11-11) */
#define TUNNEL_LAMP_REACH_ALONG 1.3f   /* along the road a pool reaches 1.3 nodes (8 m): the lamps hang every 2 nodes (12 m), so half way to the next a pool has 5 % of its light and the tunnel alternates light and shadow (at 1.8 round the pools overlapped into one even band; at 1.0 the pools were dim slivers); across it keeps TUNNEL_LAMP_REACH, the walls */
/* TUNNEL_LAMP_REACH (tunnel_lamps.h): a pool reaches 1.8 nodes (11 m at 6 m a node): CY1's lamp pair hangs 6 m apart in the middle of a 19 m tunnel (strips 4 and 9 are lanes, not walls), so at 1.2 the left wall was out of reach (7 m from its lamp) and only the right one (5.8 m) caught a sliver; at 1.8 both walls and the ceiling are lit and the road still has its gaps between lamps */

static TunnelLamp found[TUNNEL_LAMPS_MAX];
static LightFieldList fixed_lights;   /* port (the new light): the race's, while engine 2 draws it */
static float (*lamp_ground)[2];        /* where each row point stands, for them */

void drive_light_field_free(void)
{
    light_field_set_lamps(NULL, NULL);
    light_field_list_free(&fixed_lights);
    free(lamp_ground);
    lamp_ground = NULL;
}

void drive_light_field_make(const Tri *tri, const char *track, const TrackNodeLight *made, const TrackLightTweaks *file)
{
    drive_light_field_free();
    if (light_field_engine() != 2 || tri == NULL) return;
    const LightFieldSources sources = { .nodes = tri->node_count, .ring = tri_is_circuit(tri), .lines = made->lamps, .line_count = made->lamp_n, .line_reach_nodes = made->lamp_reach_nodes,
                                        .tunnel = found, .tunnel_count = port_tunnel_lamps() ? tunnel_lamps_find(tri, track, found, TUNNEL_LAMPS_MAX) : 0, .file = file,
                                        .tunnel_strength = light_letter == 'N' ? TUNNEL_LAMP_STRENGTH : TUNNEL_LAMP_DAY_STRENGTH };
    if (!light_field_list_make(&sources, &fixed_lights)) return;
    lamp_ground = calloc((size_t)tri->node_count * TRACK_NODE_LIGHT_POINTS, sizeof *lamp_ground);
    if (lamp_ground == NULL) return;
    for (uint32_t node = 0; node < tri->node_count; node++) {
        TrackSegment segment;
        if (track_decode_segment(tri, node / TRI_NODES_PER_SEGMENT, &segment) != TRI_OK) continue;
        for (int p = 0; p < TRACK_ROW_POINTS && p < TRACK_NODE_LIGHT_POINTS; p++) {
            const TrackPoint at = segment.rows[node % TRI_NODES_PER_SEGMENT][p];
            float *const to = lamp_ground[(size_t)node * TRACK_NODE_LIGHT_POINTS + (size_t)p];
            to[0] = (float)(at.x / 65536.0), to[1] = (float)(at.z / 65536.0);
        }
    }
    for (int i = 0; i < fixed_lights.count; i++)   /* a `lamp` line at a tunnel's node is the tunnel's */
        if (track_node_light_tunnel(made, fixed_lights.point[i].node)) fixed_lights.point[i].tunnel = 1;
    light_field_set_lamps(&fixed_lights, (const float(*)[2])lamp_ground);
    port_log("light field: %d fixed lights\n", fixed_lights.count);
}

void add_tunnel_lamps(const Tri *tri, const char *track, TrackNodeLight *made, const TrackLightTweaks *file)
{
    if (!port_tunnel_lamps() || tri == NULL || made->nodes == 0) return;
    const size_t n = tunnel_lamps_find(tri, track, found, TUNNEL_LAMPS_MAX);
    if (n == 0) return;
    TrackNodeLightLamp *const list = calloc((size_t)made->lamp_n + n, sizeof *list);
    if (list == NULL) return;
    if (made->lamps != NULL && made->lamp_n > 0) memcpy(list, made->lamps, (size_t)made->lamp_n * sizeof *list);
    const float strength = light_letter == 'N' ? TUNNEL_LAMP_STRENGTH : TUNNEL_LAMP_DAY_STRENGTH;
    for (size_t i = 0; i < n; i++) {
        TrackNodeLightLamp *const l = &list[(size_t)made->lamp_n + i];
        l->node = found[i].node, l->x = found[i].x, l->z = found[i].z;
        float reach = TUNNEL_LAMP_REACH, along = TUNNEL_LAMP_REACH_ALONG, own = strength, cast[3] = { 1.0f, 0.82f, 0.5f };   /* the amber of the street lamps' warm light, a little paler, 300 percent */
        double written_strength = 0.0, written_reach = 0.0;
        const int written = file != NULL ? track_light_tunnel_lamp_at(file, found[i].node, &written_strength, cast, &written_reach) : 0;   /* a `tunnel_lamp` line: as written at any time of day */
        if (written & TRACK_LIGHT_TUNNEL_LAMP_STRENGTH) own = strength * (float)(written_strength / 100.0);   /* `lamps S`: a percent of the time's own strength, so 100 is as nothing written */
        if (written & TRACK_LIGHT_TUNNEL_LAMP_REACH) reach = (float)written_reach, along = reach * (TUNNEL_LAMP_REACH_ALONG / TUNNEL_LAMP_REACH);   /* across the road; along it the proportion stays */
        l->reach = reach * found[i].spacing;
        l->reach_along = along * found[i].spacing;
        l->along[0] = found[i].along[0], l->along[1] = found[i].along[1];
        /* port (car in a tunnel): at night a reach written alone (no `lamps` strength) narrows the road's pools, not the car's: 0.21.0 ignored such a line, and the car between two lamps keeps that level (our pick) */
        const int alone = (written & TRACK_LIGHT_TUNNEL_LAMP_REACH) != 0 && (written & TRACK_LIGHT_TUNNEL_LAMP_STRENGTH) == 0;
        l->car_reach_scale = light_letter == 'N' && alone && reach > 0.0f && reach < TUNNEL_LAMP_REACH ? TUNNEL_LAMP_REACH / reach : 0.0f;
        l->rgb[0] = cast[0] * own, l->rgb[1] = cast[1] * own, l->rgb[2] = cast[2] * own;
        l->tunnel = 1;
    }
    const int total = made->lamp_n + (int)n;
    qsort(list, (size_t)total, sizeof *list, tunnel_lamp_by_node);
    free(made->lamps);
    made->lamps = list, made->lamp_n = total;
    made->tunnel_lamp_n += (int)n;
    made->lamp_placed = 1;
    made->lamp_ring = tri_is_circuit(tri);
    if (made->lamp_reach_nodes < TUNNEL_LAMP_REACH_NODES) made->lamp_reach_nodes = TUNNEL_LAMP_REACH_NODES;
    port_log_detail("tunnel_lamps: %zu lamps placed (%d lamps in all, %.1f m between nodes)\n", n, total, (double)found[0].spacing);
}
