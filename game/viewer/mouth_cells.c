#include "game/race/light_field.h"
#include "game/viewer/mouth_cells.h"

#include "game/race/track_fence.h"
#include "game/race/track_node_light.h"
#include "game/viewer/tunnel_cells.h"
#include "game/viewer/view_tables.h"
#include "viewer/mouth_ratio.h"
#include "viewer/view_shared.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* the point of a row (0..10) whose light is a at node na and b at node nb: the strip the polygon's long side runs along; -1 when none */
static int strip_point(const TrackNodeLight *light, uint32_t na, uint32_t nb, uint8_t a, uint8_t b)
{
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++)
        if (light_field_at(light, na, p) == a && light_field_at(light, nb, p) == b) return p;
    return -1;
}

/* the gradient step (tone id) a node carries, 0 none */
static int step_id(const TrackNodeLight *light, uint32_t node)
{
    if (light->tone_id == NULL || light->nodes == 0) return 0;
    node = track_node_light_old_node(light, node) % light->nodes;   /* the slots are in the file's own direction */
    const int id = light->tone_id[node];
    return id > 0 && id <= light->tone_count && (light->tone[id - 1].look == 2 || light->tone[id - 1].look == 3) ? id : 0;
}

/* the light of a road corner on the tunnel's first node, for a polygon that carries the open road's texture and tables: the one at which it looks as the tunnel's own polygon does there (its texture and its
 * step's look, the wall gain its tables give back), so the two meet with no step on any track. `light_here` is the node's own, `piece_id` and `at_id` the polygon's step and the node's */
static int mouth_corner_light(const TrackNodeLight *light, int light_here, uint32_t at, uint32_t texture_node, uint32_t piece_node)
{
    TrackNodeLight view;   /* its own: the frame's tables keep theirs (table_light) */
    const TrackNodeLight *const look_of = light_field_table_view(light, &view);
    double inside = 100.0, piece = 100.0;
    float cast[3];
    const float mean = track_node_light_time_mean();
    if (!track_node_light_zone_look_blend(look_of, track_node_light_old_node(light, at), mean, &inside, cast) ||
        !track_node_light_zone_look_blend(look_of, track_node_light_old_node(light, piece_node), mean, &piece, cast) || piece <= 0.0)
        return light_here;
    const double shown = (double)light_here * (double)track_node_light_wall_gain(light) * (double)mouth_ratio_between(at, texture_node, track_node_light_tunnel(light, texture_node - texture_node % TRI_NODES_PER_SEGMENT)) * inside / piece;
    /* engine 2: a tunnel's bytes are down by what its tables give back, so the road's byte for the same look may be over the tunnel node's own, up to full */
    const double most = light_field_engine() == 2 ? 255.0 : (double)light_here;
    return (int)((shown < most ? shown : most) + 0.5);
}

int mouth_cells_draw(const QuadTarget *q, const View *view, const FshEntry *texture, const int32_t uv[8], const int32_t *const cam[4], int transparent, const uint8_t corner[4])
{
    static int outer_off = -1;   /* read once: a getenv for every polygon of the road was a steady cost */
    if (outer_off < 0) {
        const char *const off = getenv("TNFS_GRADIENT_OUTER");   /* dev: 0 the mouth's polygons are drawn whole, as before the gradient's outer steps */
        outer_off = off != NULL && off[0] == '0' && off[1] == '\0';
    }
    if (outer_off) return 0;
    const TrackNodeLight *const light = light_effects;
    if (light == NULL || light->tone_id == NULL || light->tone_count <= 0 || !track_light_xz_ok || !tables_made) return 0;
    int along;
    const int pieces = tunnel_cells_plan(track_light_node, &along);
    if (pieces < 1) return 0;
    const uint32_t node_a = track_light_node[0], node_b = along ? track_light_node[3] : track_light_node[1];
    const uint32_t lo = node_a < node_b ? node_a : node_b, hi = node_a < node_b ? node_b : node_a;
    if (hi - lo != (uint32_t)pieces) return 0;
    int steps = 0;
    for (uint32_t n = lo; n <= hi; n++) steps += step_id(light, n) != 0;
    if (steps == 0) return 0;
    /* the long sides P and Q (tunnel_cells_piece's ends): their corners' rows */
    static const int ENDS[2][2][2] = { { { 0, 1 }, { 3, 2 } }, { { 0, 3 }, { 1, 2 } } };
    const int pp = strip_point(light, node_a, node_b, corner[ENDS[along][0][0]], corner[ENDS[along][0][1]]);
    const int pq = strip_point(light, node_a, node_b, corner[ENDS[along][1][0]], corner[ENDS[along][1][1]]);
    if (pp < 0 || pq < 0) return 0;
    static const int S[2][4] = { { 0, 1, 1, 0 }, { 0, 0, 1, 1 } };
    static const int T[2][4] = { { 0, 0, 1, 1 }, { 0, 1, 1, 0 } };
    const double xz[4][2] = { { track_light_xz[0][0], track_light_xz[0][1] }, { track_light_xz[1][0], track_light_xz[1][1] }, { track_light_xz[2][0], track_light_xz[2][1] },
                              { track_light_xz[3][0], track_light_xz[3][1] } };
    const int saved_tunnel = track_light_tunnel;
    const uint32_t saved_node[4] = { track_light_node[0], track_light_node[1], track_light_node[2], track_light_node[3] };
    const int base_all = saved_tunnel & 7;
    const float none[4] = { 0, 0, 0, 0 };
    for (int j = 0; j < pieces; j++) {
        TunnelPiece piece;
        tunnel_cells_piece(&piece, along, pieces, 1, j, 0, uv, cam, xz, none);
        const uint32_t from = (uint32_t)lrint((double)node_a + ((double)node_b - (double)node_a) * (double)j / pieces);
        const uint32_t to = (uint32_t)lrint((double)node_a + ((double)node_b - (double)node_a) * (double)(j + 1) / pieces);
        const int in_tunnel = track_node_light_tunnel(light, from) && track_node_light_tunnel(light, to);
        /* the piece's tables: its shallowest step's, in a tunnel when both its nodes are */
        const int a = step_id(light, from), b = step_id(light, to);
        const int id = a != 0 && (b == 0 || a < b) ? a : b;
        /* an open piece's tables give no headroom back, but a step inside the mouth's: its corners are read without it, and taken down for the gain those tables have */
        TrackNodeLight room;
        const TrackNodeLight *const read = in_tunnel ? light : light_field_open_view(light, &room);
        const float gained = read != light && id > 0 && light->tone[id - 1].look == 2 ? track_node_light_wall_gain(light) : 1.0f;
        uint8_t open_light[4];
        for (int k = 0; k < 4; k++) {
            const uint32_t at = S[along][k] ? to : from;
            const int point = T[along][k] ? pq : pp;
            int light_here = light_field_at_xz(read, at, point, piece.xz[k]);   /* at the corner's own place: the headlight pool's lift is in it (the polygon's corners carry it) */
            /* a piece with an open end has the open road's surface, and a corner of it on the tunnel's first node must meet the tunnel's own surface there */
            if (!in_tunnel && track_node_light_tunnel(light, at)) {
                if (point == 0 || point == 1 || point == 6) {
                    const uint32_t open_node = at == to ? from : to;
                    light_here = mouth_corner_light(read, light_here, at, from < to ? from : to, step_id(light, open_node) != 0 ? open_node : at);   /* the piece's texture is its first node's segment's: past a tunnel's far end that is still the tunnel's own */
                } else if ((point == 2 || point == 7) && light_here > TRACK_NODE_LIGHT_WALL) {
                    light_here = TRACK_NODE_LIGHT_WALL;
                }
            }
            open_light[k] = track_node_light_at_open(light, at, point);
            piece.dark[k] = (float)((255.0 - (double)light_here / (double)gained) * (MODERN_FOG_LEVELS - 1) / 255.0);
        }
        track_light_tunnel = (in_tunnel ? 1 : base_all >= 2 ? base_all : 0) | id << 3;
        const int32_t *const pc[4] = { piece.cam[0], piece.cam[1], piece.cam[2], piece.cam[3] };
        const uint8_t (*tables)[256] = lit_tables_for(texture);
        for (int k = 0; k < 4; k++) {   /* port (tunnel beam, walls): as a tunnel's other pieces, at this piece's own corners */
            track_light_node[k] = S[along][k] ? to : from;
            track_light_xz[k][0] = piece.xz[k][0], track_light_xz[k][1] = piece.xz[k][1];
        }
        beam_open_light = open_light;
        tunnel_beam(&tables, piece.dark);
        beam_open_light = NULL;
        float heat[4];
        const uint8_t (*top)[256] = NULL;
        const int pooled = lamp_takes(tables) && lamp_polygon(heat, &top);
        if (pooled && !in_tunnel) light_field_pool_heat(light, track_light_node, heat);   /* an open piece's corners on the tunnel's node: the sum already holds the lamps */
        if (pooled)   /* port (`lamp`): the street lamps' light reaches the mouth over the step's own tables */
            modern_road_cell_lit_warm(q, view, texture, piece.uv, pc, transparent, tables, piece.dark, top, heat, LAMP_STEPS);
        else if (hue_polygon(&tables, &top, heat))
            modern_road_cell_lit_warm(q, view, texture, piece.uv, pc, transparent, tables, piece.dark, top, heat, 0);
        else
            modern_road_cell_lit(q, view, texture, piece.uv, pc, transparent, tables, piece.dark);
        for (int k = 0; k < 4; k++) track_light_node[k] = saved_node[k], track_light_xz[k][0] = xz[k][0], track_light_xz[k][1] = xz[k][1];
    }
    track_light_tunnel = saved_tunnel;
    return 1;
}
