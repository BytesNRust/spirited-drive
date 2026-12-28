#include "game/race/track_node_light.h"
#include "game/race/light_tint.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void track_node_light_free(TrackNodeLight *light)
{
    free(light->data);
    free(light->data_plain);
    light->data_plain = NULL;
    free(light->hall);
    free(light->tunnel);
    free(light->lamps_off);
    free(light->lamp_pct);
    light->lamp_pct = NULL;
    light->lamps_off = NULL;
    free(light->car_dim);
    light->car_dim = NULL;
    free(light->canyon);
    light->canyon = NULL;
    free(light->pool_class);
    free(light->car_pool);
    free(light->car_tone);
    free(light->lamp_lift);
    light->lamp_lift = NULL;
    free(light->lamps);
    light->lamps = NULL, light->lamp_n = 0, light->lamp_placed = 0, light->lamp_reach_nodes = 0;
    free(light->lamp_node);
    light->lamp_node = NULL, light->lamp_node_count = 0, light->lamp_ring = 0;
    free(light->tone_id);
    free(light->tone_mask);
    light->tone_id = NULL, light->tone_mask = NULL, light->tone_count = 0;
    light->car_tone = NULL;
    light->car_pool = NULL;
    light->pool_class = NULL;
    light->data = NULL;
    light->hall = NULL;
    light->tunnel = NULL;
    light->scripted = 0;
    light->pooled = 0;
    light->reversed = 0;
    light->nodes = 0;
}

int track_node_light_set_script(TrackNodeLight *light, const PsxLgs *script)
{
    if (light == NULL || light->data == NULL || script == NULL) return 0;
    light->script = *script;
    light->scripted = 1;
    return 1;
}

int track_node_light_set_reversed(TrackNodeLight *light, int reversed)
{
    if (light == NULL || light->data == NULL) return 0;
    light->reversed = reversed != 0;
    return 1;
}

uint32_t track_node_light_old_node(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || light->nodes == 0) return node;
    node %= light->nodes;
    return light->reversed ? (light->nodes - node) % light->nodes : node;
}

/* a point of a row as the file has it: the chains swap on a reversed track */
static int old_point(const TrackNodeLight *light, int point)
{
    return light->reversed && point > 0 ? (point + 5 - 1) % 10 + 1 : point;
}

uint8_t track_node_light_byte(const TrackNodeLight *light, uint32_t node, int point)
{
    if (light == NULL || light->data == NULL || light->nodes < 2 || point < 0 || point >= TRACK_NODE_LIGHT_POINTS) return TRACK_NODE_LIGHT_FULL;
    node = track_node_light_old_node(light, node);
    point = old_point(light, point);
    if (node == light->nodes - 1) node--;
    return light->data[(size_t)node * TRACK_NODE_LIGHT_POINTS + (size_t)point];
}

static int row_is_tunnel(const uint8_t *row)
{
    return (row[2] >= TRACK_NODE_LIGHT_WALL_FOOT && row[4] == 0 && row[5] == 0) || (row[7] >= TRACK_NODE_LIGHT_WALL_FOOT && row[9] == 0 && row[10] == 0);
}

/* the tunnel test on a node of the file's own direction */
static int tunnel_in_file(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || light->data == NULL || light->nodes < 2) return 0;
    node %= light->nodes;
    if (node == light->nodes - 1) node--;
    if (light->tunnel != NULL && !light->scripted) return light->tunnel[node] != 0;   /* a made light's marks are the road's tunnels (made_tunnels): its ramped approach rows (a foot, 0s beyond) are not one */
    if (light->tunnel != NULL && light->tunnel[node]) return 1;
    if (light->scripted) return psx_lgs_switched(&light->script, (int)(node >> 2));
    return row_is_tunnel(light->data + (size_t)node * TRACK_NODE_LIGHT_POINTS);
}

int track_node_light_tunnel(const TrackNodeLight *light, uint32_t node)
{
    return tunnel_in_file(light, track_node_light_old_node(light, node));
}

int track_node_light_weather_closed(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || light->nodes == 0) return 0;
    const uint32_t at = track_node_light_old_node(light, node) % light->nodes;
    if (light->canyon != NULL && light->canyon[at]) return 0;
    if (light->hall != NULL && light->hall[at]) return 1;   /* a hall is a tunnel with a lot of light: it has a roof */
    if (light->tunnel != NULL) return light->tunnel[at] != 0;
    return track_node_light_tunnel(light, node);
}

int track_node_light_zone_look_at(const TrackNodeLight *light, uint32_t at, double *percent, float cast[3])
{
    if (light == NULL || !light->look_set) return 0;
    *percent = light->look_light;
    memcpy(cast, light->look_cast, 3 * sizeof(float));
    if (light->tone_id != NULL && light->nodes > 0) {
        const int id = light->tone_id[at % light->nodes];
        if (id > 0 && id <= light->tone_count && light->tone[id - 1].look) {
            *percent = (double)light->tone[id - 1].light;
            memcpy(cast, light->tone[id - 1].cast, 3 * sizeof(float));
        }
    }
    return 1;
}

/* port (tunnel gradient): the light of the open road just outside the mouth `at` is a step of: the road light (0..1) of the nearest node that is neither in a tunnel nor a gradient step. 1 when there is none */
static float outside_road_light(const TrackNodeLight *light, uint32_t at)
{
    enum { REACH = 32 };   /* the longest gradient is far shorter */
    for (uint32_t d = 1; d <= REACH && d < light->nodes; d++) {
        const uint32_t ring[2] = { (at + d) % light->nodes, (at + light->nodes - d % light->nodes) % light->nodes };
        for (int side = 0; side < 2; side++) {
            const uint32_t n = ring[side];
            const int id = light->tone_id[n];
            const int step = id > 0 && id <= light->tone_count && (light->tone[id - 1].look == 2 || light->tone[id - 1].look == 3);
            if (step || (light->tunnel != NULL && light->tunnel[n])) continue;
            const float road = track_node_light_road_light(light, n);
            return road > 1.0f || road < 0.01f ? 1.0f : road;   /* a node with no light at all is a track without light data: no reference */
        }
    }
    return 1.0f;
}

int track_node_light_zone_look_blend(const TrackNodeLight *light, uint32_t at, float mean, double *percent, float cast[3])
{
    if (!track_node_light_zone_look_at(light, at, percent, cast)) return 0;
    if (light->tone_id == NULL || light->nodes == 0) return 1;
    const int id = light->tone_id[at % light->nodes];
    if (id <= 0 || id > light->tone_count || (light->tone[id - 1].look != 2 && light->tone[id - 1].look != 3)) return 1;
    /* the steps inside the mouth start from the road outside it (a shaded road gives steps no brighter than it is), the time's mean when that road is in full light */
    const float outside = light->tone[id - 1].look == 2 && light->data != NULL && !light->open_tunnel ? outside_road_light(light, at % light->nodes) : 1.0f;   /* an open tunnel's steps start from the open road's own light: the look only is interpolated */
    const float f = (float)light->tone[id - 1].blend / 100.0f, open = (mean > 0.0f ? mean * 100.0f : 100.0f) * outside;
    *percent = (double)(open + ((float)*percent - open) * f);
    if (!light->tone[id - 1].own)   /* the time's colour fades with the light; a tunnel's own colour stays whole on every step */
        for (int k = 0; k < 3; k++) cast[k] = 1.0f + (cast[k] - 1.0f) * f;
    return 1;
}

uint32_t track_node_light_gradient_ids(const TrackNodeLight *light)
{
    uint32_t ids = 0;
    for (int i = 0; light != NULL && i < light->tone_count && i < TRACK_NODE_LIGHT_TONES; i++)
        if (light->tone[i].look == 2 || light->tone[i].look == 3) ids |= 1u << (i + 1);
    return ids;
}

static float hue_back[3] = { 1.0f, 1.0f, 1.0f };
void track_node_light_set_time_tint(const float shown[3], int night)
{
    static const float MOST = 4.0f;   /* a channel the tint all but took out is not made back from nothing */
    const float mean = (shown[0] + shown[1] + shown[2]) / 3.0f;
    track_node_light_set_time_mean(mean);
    for (int k = 0; k < 3; k++) hue_back[k] = night || shown[k] <= 0.05f ? 1.0f : mean / shown[k] > MOST ? MOST : mean / shown[k];
}
void track_node_light_hue_back(float weight, float cast[3])
{
    for (int k = 0; k < 3; k++) cast[k] *= 1.0f + (hue_back[k] - 1.0f) * weight;
}

void track_node_light_tunnel_look(const TrackNodeLight *light, const float shown[3], const float lit_tint[3], int lamp_count, TrackNodeTunnelLook *out)
{
    static const float TUNNEL_CAST[3] = { 1.0f, 0.8f, 0.15f }, NO_CAST[3] = { 1, 1, 1 };
    static const float LEAST = 0.6f;   /* the least light a tunnel's surfaces take (the dusk's mean): its own lamps light it */
    memset(out, 0, sizeof *out);
    for (int k = 0; k < 3; k++) out->tint[k] = lit_tint[k];
    if (light == NULL) return;
    const float mean = (shown[0] + shown[1] + shown[2]) / 3.0f;
    out->min_light = light->tunnel != NULL ? 0.0f : LEAST;
    if (light->look_set) {   /* the file's: its light is of full light at any time of day, so the tables take it over the time's own tint */
        const float gain = (float)(mean > 0.05f ? light->look_light / 100.0 / (double)mean : light->look_light / 100.0) * track_node_light_wall_gain(light);   /* an open tunnel's bytes are down by the wall gain: the tables give it back */
        out->cast_on = 1;
        out->tint[0] = out->tint[1] = out->tint[2] = gain;
        memcpy(out->cast, light->look_cast, sizeof out->cast);
        track_node_light_hue_back(1.0f, out->cast);
        return;
    }
    const int dark = mean < LEAST;
    const int warm = light->city_tunnel != 0 && light->tunnel != NULL && !light->neutral_cast;
    const float *warm_cast = warm && light->warm_percent[dark] > 0 ? light->warm_cast[dark] : NULL;   /* the made light's look of this kind of tunnel */
    const int percent = warm_cast != NULL ? light->warm_percent[dark] : 0;
    const int kind = warm_cast != NULL ? 3 : light->neutral_cast ? 2 : lamp_count > 0 || light->tunnel != NULL;   /* a tunnel track: its darkened levels take the olive cast and the tunnel's least light */
    if (light->tunnel != NULL) {   /* the palette shown is the night's, so the tables are made brighter by as much as it takes off, to LEAST on the screen */
        const float base = mean > 0.05f && mean < LEAST ? LEAST / mean : 1.0f, gain = warm_cast != NULL ? base * (float)percent / 100.0f : base;
        out->tint[0] = out->tint[1] = out->tint[2] = gain;
    }
    out->cast_on = kind != 0;
    memcpy(out->cast, warm_cast != NULL ? warm_cast : kind == 2 ? NO_CAST : TUNNEL_CAST, sizeof out->cast);
}

/* port (tunnel_pool): at night (with the pool) a tunnel whose lamps are at 0 % is as dark as the open road and the car's beam lights it as it lights the open road: it is lit and drawn as the open night.
 * `node` is a file's node (track_node_light_old_node) */
static int unlit_open_at(const TrackNodeLight *light, uint32_t file_node)
{
    return light != NULL && (light->pool != NULL || light->tunnel_pool != NULL) && light->lamps_off != NULL && light->nodes > 0 && light->lamps_off[file_node % light->nodes] != 0;
}

static int lit_pool_share(const TrackNodeLight *light, uint32_t node);

int track_node_light_tunnel_class(const TrackNodeLight *light, uint32_t node)
{
    const uint32_t file_node = light != NULL ? track_node_light_old_node(light, node) : 0;
    const int forest = light != NULL && light->forest_road && file_node >= light->forest_from && file_node <= light->forest_to;   /* port (forest_neutral): its shade is not a tunnel's */
    if (unlit_open_at(light, file_node) || lit_pool_share(light, node) > 0) return TRACK_NODE_LIGHT_CLASS_UNLIT;   /* port (tunnel_pool): and a lit tunnel's under 100 % lamps by day, so the pool's light and the dark are in the same tables from 1 % to 0 % */
    if (!forest && track_node_light_tunnel(light, node)) return 1;
    if (light == NULL || light->pool_class == NULL || light->nodes == 0) return 0;
    const uint8_t c = light->pool_class[node % light->nodes];
    return c > 0 ? 1 + c : 0;
}

int track_node_light_vertex_class(const TrackNodeLight *light, uint32_t node, int point)
{
    int cls = track_node_light_tunnel_class(light, node);
    if (light != NULL && light->tone_id != NULL && light->nodes > 0 && point >= 0 && point < TRACK_NODE_LIGHT_POINTS) {
        const uint32_t at = track_node_light_old_node(light, node) % light->nodes;
        const int id = light->tone_id[at];
        if (id > 0 && id <= TRACK_NODE_LIGHT_TONES && (light->tone_mask[at] >> old_point(light, point) & 1u)) cls |= id << TRACK_NODE_LIGHT_TONE_BASE_BITS;
    }
    return cls;
}

int track_node_light_wall_percent(const TrackNodeLight *light)
{
    return light != NULL && light->wall_percent > 0 ? light->wall_percent : TRACK_NODE_LIGHT_WALL_PERCENT;
}

float track_node_light_wall_gain(const TrackNodeLight *light)
{
    const int wall = track_node_light_wall_percent(light);
    return light != NULL && light->open_tunnel && wall > 100 ? (float)wall / 100.0f : 1.0f;
}

/* port (open tunnel): a file's tunnel node reads its row as the open road's, the road's bytes taken down by the wall gain (the tables give it back, track_node_light_tunnel_look) and the walls' kept at their ratio to it:
 * the road 100 / Gp of the row, the walls (every other point, and a wall's 0 beyond a lit foot, which is no data) WALL_PERCENT / Gp, Gp the larger of 100 and WALL_PERCENT, so no byte is over the row's.
 * On a mouth's gradient step the walls' extra over the road comes in by the step's blend, as the light does: whole only on the tunnel's own nodes, so no wall is lighter than the open one just outside */
static uint8_t open_tunnel_byte(const TrackNodeLight *light, uint32_t node, int row_byte, int point)
{
    const int wall = track_node_light_wall_percent(light);
    const int peak = wall > 100 ? wall : 100;
    const int id = light->tone_id != NULL ? light->tone_id[node] : 0;
    const int blend = id > 0 && id <= light->tone_count && light->tone[id - 1].look == 2 ? light->tone[id - 1].blend : 100;
    const int share = point == 0 || point == 1 || point == 6 ? 100 : 100 + (wall - 100) * blend / 100;
    const int v = (row_byte * share + peak / 2) / peak;
    return (uint8_t)(v > 255 ? 255 : v);
}

/* `outer` 0: without the gradient's outer steps (the row as the pool lights it: a beam's light on the open road is not the mouth's ramp); `allow_clamp` 0: a tunnel's road is not held at the tunnel's level (the unlit reading) */
static uint8_t light_at_rows_x(const TrackNodeLight *light, const uint8_t *rows, uint32_t node, int point, int outer, int allow_clamp)
{
    if (light == NULL || rows == NULL || light->nodes < 2 || point < 0 || point >= TRACK_NODE_LIGHT_POINTS) return TRACK_NODE_LIGHT_FULL;
    node = track_node_light_old_node(light, node);
    point = old_point(light, point);
    if (node == light->nodes - 1) node--;
    const uint8_t *row = rows + (size_t)node * TRACK_NODE_LIGHT_POINTS;
    if (light->scripted) {   /* the exe's light: the context's colour or the LGT through T, as the luminance of the three channels */
        float f[3];
        light_tint_script_light(&light->script, (int)node, row[point], f);
        const float y = 0.30f * f[0] + 0.59f * f[1] + 0.11f * f[2];
        return (uint8_t)(y >= 1.0f ? 255 : y <= 0.0f ? 0 : y * 255.0f + 0.5f);
    }
    const int tunnel = tunnel_in_file(light, node);
    const int road_clamps = allow_clamp && tunnel && !(unlit_open_at(light, node) && light->pool != NULL);   /* port (tunnel_pool): at night an unlit tunnel reads its road as open ground (its walls stay the tunnel's); by day the road keeps the tunnel's level, so lamps 1 % -> 0 % never brightens it */
    /* in a tunnel a 0 beyond a lit wall foot (point 2 right, 7 left) is no data, not black: the console version shows its walls and pillars at about half light;
     * anywhere else (a cutting, a bridge's shade) a 0 is the black it says */
    const int foot = point >= 3 && point <= 5 ? row[2] : point >= 8 ? row[7] : 0;
    const int open_tunnel = light->open_tunnel && tunnel;   /* a file's tunnel: the open road's row, no cap; its walls are the road's x the wall factor */
    if (open_tunnel && road_clamps) return open_tunnel_byte(light, node, row[point] == 0 && foot >= TRACK_NODE_LIGHT_WALL_FOOT ? TRACK_NODE_LIGHT_FULL : row[point], point);
    if (tunnel && row[point] == 0 && foot >= TRACK_NODE_LIGHT_WALL_FOOT) return TRACK_NODE_LIGHT_WALL;
    /* the road inside a tunnel (a lit foot with 0s from point 4 on, either side) is dark on the console version although its bytes say 255 */
    /* a tunnel mouth's gradient: over its steps the clamp comes in by the step's blend and a half of it (25, 50, 75 % come in as 37, 75, 100 %): the tunnel's floor is a dark road surface of its own, so the light on the first nodes in has to give way
 * fast for the road not to rise again after the open road's last step; the road darkens node by node instead of all at the first tunnel node */
    if (outer && !tunnel && !light->open_tunnel && light->tone_id != NULL && light->tone_mask != NULL && !unlit_open_at(light, node)) {   /* the open road before a mouth: toward the light at which it is as dark as the tunnel's own road surface */
        const int id = light->tone_id[node];
        if (id > 0 && id <= light->tone_count && light->tone[id - 1].look == 3) {
            const int share = light->tone[id - 1].share;
            if ((point == 0 || point == 1 || point == 6) && row[point] > TRACK_NODE_LIGHT_MOUTH_OPEN) return (uint8_t)(row[point] - (row[point] - TRACK_NODE_LIGHT_MOUTH_OPEN) * share / 100);
            if ((point == 2 || point == 7) && row[point] > TRACK_NODE_LIGHT_WALL) return (uint8_t)(row[point] - (row[point] - TRACK_NODE_LIGHT_WALL) * share / 100);
        }
    }
    int step = 100;
    if (road_clamps && light->tone_id != NULL && light->tone_mask != NULL) {
        const int id = light->tone_id[node];
        if (id > 0 && id <= light->tone_count && light->tone[id - 1].look == 2) step = light->tone[id - 1].blend * 3 / 2 > 100 ? 100 : light->tone[id - 1].blend * 3 / 2;
    }
    if (road_clamps && (point == 0 || point == 1 || point == 6) && row[point] > TRACK_NODE_LIGHT_TUNNEL_ROAD) return (uint8_t)(row[point] - (row[point] - TRACK_NODE_LIGHT_TUNNEL_ROAD) * step / 100);
    if (road_clamps && (point == 2 || point == 7) && row[point] > TRACK_NODE_LIGHT_WALL) return (uint8_t)(row[point] - (row[point] - TRACK_NODE_LIGHT_WALL) * step / 100);   /* the shoulder's far edge: half light too */
    return row[point];
}

static uint8_t light_at_rows(const TrackNodeLight *light, const uint8_t *rows, uint32_t node, int point) { return light_at_rows_x(light, rows, node, point, 1, 1); }
static uint8_t light_at_rows_ex(const TrackNodeLight *light, const uint8_t *rows, uint32_t node, int point, int allow_clamp) { return light_at_rows_x(light, rows, node, point, 1, allow_clamp); }

static uint8_t light_at(const TrackNodeLight *light, uint32_t node, int point)
{
    return light_at_rows(light, light != NULL ? light->data : NULL, node, point);
}

/* port (pool_brightness): the share (of 256) of the file's `brightness` retouches the headlights' pool keeps. Our rule: none, the pool lights as it would with no retouch at all (a real
 * headlight does not depend on the scene's brightness); a `tone` is not in the rows and acts as ever */
enum { POOL_BRIGHTNESS_KEEP = 0 };

/* the row point the pool lights: `v` (the row after the retouches) moved back toward the row before them by all but POOL_BRIGHTNESS_KEEP/256; `v` itself when the file has no brightness line */
static uint8_t pool_row(const TrackNodeLight *light, uint32_t node, int point, uint8_t v, int clamp)
{
    /* without the gradient's outer steps whatever the file's retouches: the beam's light on the open road before a mouth is not the mouth's ramp (the ramp is the scene's light, the pool lifts over it) */
    if (light->data_plain == NULL) {
        const int ramp = (int)light_at_rows_x(light, light->data, node, point, 0, clamp) - (int)light_at_rows_x(light, light->data, node, point, 1, clamp);   /* what the outer step took off the row, 0 away from one */
        const int vp = (int)v + ramp;
        return (uint8_t)(vp > 255 ? 255 : vp);
    }
    const int plain = light_at_rows_x(light, light->data_plain, node, point, 0, clamp);
    return (uint8_t)(v + (plain - (int)v) * (256 - POOL_BRIGHTNESS_KEEP) / 256);
}

float track_node_light_road_light(const TrackNodeLight *light, uint32_t node)
{
    return ((float)light_at(light, node, 0) + (float)light_at(light, node, 1) + (float)light_at(light, node, 6)) / (3.0f * (float)TRACK_NODE_LIGHT_FULL);
}

int track_node_light_heading_nodes(int32_t node, uint32_t count, int circuit, uint32_t *at, uint32_t *from, uint32_t *to)
{
    if (count < 2 || at == NULL || from == NULL || to == NULL) return 0;
    int64_t n = node;
    if (circuit) {
        n %= (int64_t)count;
        if (n < 0) n += count;
    } else {
        n = n < 0 ? 0 : n >= (int64_t)count ? (int64_t)count - 1 : n;
    }
    *at = (uint32_t)n;
    if (circuit) *from = *at, *to = (*at + 1u) % count;
    else if (*at + 1u < count) *from = *at, *to = *at + 1u;
    else *from = *at - 1u, *to = *at;
    return 1;
}

double track_node_light_side(double ax, double az, double bx, double bz, double px, double pz)
{
    const double fx = bx - ax, fz = bz - az, len = sqrt(fx * fx + fz * fz);
    return len > 0.0 ? ((px - ax) * fz - (pz - az) * fx) / len : 0.0;
}

float track_node_light_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half)
{
    if (light == NULL || light->data == NULL) return 1.0f;
    const double half = side >= 0.0 ? right_half : left_half;
    const double t = half > 0.0 ? fmin(fabs(side) / half, 1.0) : 0.0;
    const float centre = (float)light_at(light, node, 0), edge = (float)light_at(light, node, side >= 0.0 ? 1 : 6);
    float lane = (centre + (edge - centre) * (float)t) / (float)TRACK_NODE_LIGHT_FULL;
    if (light->open_tunnel && track_node_light_tunnel(light, node)) {   /* a file's tunnel: the car reads the row under it as the open road's (the world's bytes are taken down by the wall gain: the row itself) */
        const float c = (float)light_at_rows_ex(light, light->data, node, 0, 0), e = (float)light_at_rows_ex(light, light->data, node, side >= 0.0 ? 1 : 6, 0);
        lane = (c + (e - c) * (float)t) / (float)TRACK_NODE_LIGHT_FULL;
    } else if (track_node_light_tunnel(light, node)) {   /* the tunnel's look has the road's mean: only the lateral difference is new */
        const float mean = track_node_light_road_light(light, node);
        lane = mean > 0.01f ? lane / mean : 1.0f;
    }
    return lane > 1.0f ? 1.0f : lane < 0.0f ? 0.0f : lane;
}

int track_node_light_look_tunnel(const TrackNodeLight *light, uint32_t node) { return light != NULL && light->look_set && track_node_light_tunnel(light, node); }

static int made_tunnel(const TrackNodeLight *light, uint32_t node)
{
    return light->tunnel != NULL && light->nodes > 0 && light->tunnel[node % light->nodes] != 0;
}

/* xz: the point's place on the ground in metres, or NULL when only the node is known (the node's centre is used with headlight_cone) */
enum { DARK_AS_IS = 0, DARK_AS_UNLIT = 1, DARK_AS_UNLIT_NO_BEAM = 2 };

static float time_mean = 1.0f;
void track_node_light_set_time_mean(float mean) { time_mean = mean; }
float track_node_light_time_mean(void) { return time_mean; }

static uint8_t light_at_dark_as(const TrackNodeLight *light, uint32_t node, int point, const double *xz, int mode)
{
    uint8_t v = mode != DARK_AS_IS && light != NULL && light->pool != NULL ? light_at_rows_ex(light, light->data, node, point, 0) : light_at(light, node, point);   /* at night the unlit reading is the open ground's: no road clamp */
    if (light == NULL) return v;
    const HeadlightPool *const pool = light->pool != NULL ? light->pool : light->tunnel_pool;   /* port (tunnel_pool): by day only an unlit tunnel's nodes have a pool */
    const int unlit = mode != DARK_AS_IS || unlit_open_at(light, track_node_light_old_node(light, node));
    if (pool == NULL || (light->pool == NULL && !unlit)) return v;
    const int lift = mode == DARK_AS_UNLIT_NO_BEAM ? 0 : pool->cone && xz != NULL ? headlight_pool_lift_xz(pool, xz[0], xz[1]) : headlight_pool_beam(pool, node);   /* port (headlight_cone): the beam at the point itself */
    if (light->shoulder_road && (point == 2 || point == 7) && !track_node_light_tunnel(light, node)) {   /* port (shoulder_light): where the beam is, the shoulder's far edge takes the road's light (the made rows leave it near black and the beam only scales the row's light); the more of the beam, the more of it, so far ground is as it was */
        const int road = light_at(light, node, point == 2 ? 1 : 6);
        if (road > v) v = (uint8_t)(v + (road - v) * (lift * lift / 256) / 256);   /* the beam's weight squared: the far, faint end of the cone leaves the row alone */
    }
    if (unlit || (!track_node_light_tunnel(light, node) && !headlight_pool_tunnel(pool, node))) {
        double look_percent = light->look_light;
        float look_cast[3];
        if (light->pool == NULL && light->open_tunnel) track_node_light_zone_look_blend(light, track_node_light_old_node(light, node), time_mean, &look_percent, look_cast);   /* an open tunnel's step: part of the way from the open road's light to the look, in the polygons' own light */
        else if (light->pool == NULL) track_node_light_zone_look_at(light, track_node_light_old_node(light, node), &look_percent, look_cast);   /* the zone's own look, when it has one */
        int base_dark = light->pool != NULL ? HEADLIGHT_FLOOR : (int)(256.0 * look_percent / 100.0 * (double)track_node_light_wall_gain(light));   /* an open tunnel's bytes are down by the wall gain, which the lit tables give back and these polygon lights carry */
        double unlit_dark = 1.0;
        if (light->pool != NULL && unlit && light->look_set) {   /* at night an unlit tunnel's dark is its own: the open night's by the tunnel's Light %, a mouth's step part of the way to it */
            track_node_light_zone_look_blend(light, track_node_light_old_node(light, node), 1.0f, &look_percent, look_cast);
            unlit_dark = look_percent / 100.0;
            base_dark = (int)(HEADLIGHT_FLOOR * unlit_dark);
        }
        if (light->pool == NULL && light->data != NULL) {   /* by day the tunnel's road is held at the tunnel's level (as a lit tunnel's is) and the beam lifts it toward the row's own light: the dark is that level, the beam's full light the row */
            const int open_row = light_at_rows_ex(light, light->data, node, point, 0);
            if (open_row > v) base_dark = base_dark * v / open_row, v = (uint8_t)open_row;
        }   /* by day the unlit tunnel stays as dark as its look says, and the beam lifts it */
        int gain = headlight_pool_gain_at_lift(base_dark < 16 ? 16 : base_dark > 256 ? 256 : base_dark, lift);   /* the pool is as wide as the road and its shoulders: the ground beyond takes less of it */
        int floor = base_dark < 16 ? 16 : base_dark > 256 ? 256 : base_dark;
        if (unlit_dark != 1.0) floor = HEADLIGHT_FLOOR;   /* the look is taken off the open night's dark after its lift, or the City's lift would wash it out */
        if (light->night_lift > 0) floor += (256 - floor) * light->night_lift / 256;   /* port (city_lift, vegas_lift): the dark of the open night is less deep, a lit pool keeps its full light */
        if (unlit_dark != 1.0) {
            const double own = floor * unlit_dark;
            floor = own < 16.0 ? 16 : own > 256.0 ? 256 : (int)own;
        }
        const int share = pool->cone && xz != NULL ? 256 : headlight_pool_width(point);   /* port (headlight_cone): the cone has its own sides, so the verges and what stands beyond take the beam by where they are */
        const int lamp_floor = track_node_light_lamp_floor(light, node);   /* port (lamp_pool_bright): under a street lamp the floor lifts toward full, by the pool's class (1..4 of 4) */
        if (lamp_floor > floor) floor = lamp_floor;
        if (light->lamp_lift != NULL && light->nodes > 0) {   /* port (`lamp`): the baked pool lifts the floor toward full by the point's weight */
            const int w = light->lamp_lift[(size_t)track_node_light_old_node(light, node) * TRACK_NODE_LIGHT_POINTS + (size_t)old_point(light, point)];
            if (w > 0) floor += (256 - floor) * w / 255;
        }
        if (light->night_lift > 0 && light->beam_on_top) gain = headlight_pool_gain_at_lift(floor, lift);   /* port (city_lift 3): the beam adds on top of the lifted floor, it is not lost under it */
        if (gain < floor) gain = floor;
        const int reach = floor + (gain - floor) * share / 256;
        uint8_t open = headlight_pool_apply(v, reach);
        if (reach > floor) {   /* port (pool_brightness): the pool's added light is the row's before the retouches and the mouth's outer steps, mostly; the dark around it keeps them */
            const uint8_t vp = pool_row(light, node, point, v, !(mode != DARK_AS_IS && light->pool != NULL));
            const int dark = headlight_pool_apply(v, floor), lit = headlight_pool_apply(vp, reach), dark_vp = headlight_pool_apply(vp, floor);
            const int share_of_pool = (reach - floor) * 256 / (256 - floor);
            const int away = 256 - share_of_pool;   /* 0 in the pool's full light, 256 outside it; cubed, so the retouch's darkness fades in only well outside the lit patch (no seam at its edge) */
            const int mixed = lit - (int)((int64_t)(dark_vp - dark) * away * away * away / (256 * 256 * 256));
            open = (uint8_t)(mixed < 0 ? 0 : mixed > 255 ? 255 : mixed);
        }
        if (light->beam_open > 0) {   /* port (city_lift 3): a visible patch where the rows are dark: the beam lights the ground to beam_open at its full, not only a share of the row's own light */
            const int lit = light->beam_open * lift / 256 * share / 256;
            if (lit > open) open = (uint8_t)lit;
        }
        if (light->beam_tunnel > 0 && light->nodes > 0 && (unlit || (light->hall != NULL && light->hall[node % light->nodes]))) {   /* port (the tunnel headlight): the lit hall's walls and pillars take the beam too */
            const int hall_lit = light->beam_tunnel * lift / 256;
            return hall_lit > open ? (uint8_t)hall_lit : open;
        }
        return open;
    }
    /* a tunnel: less dark than the open night (its own lamps), and the beam lights it to TUNNEL_BEAM where its own rows are darker (a tunnel with no lamps is black) */
    const uint8_t scaled = made_tunnel(light, node) ? v : headlight_pool_apply(v, headlight_pool_gain_at_lift(light->tunnel_floor > 0 ? light->tunnel_floor : TUNNEL_FLOOR, lift));   /* a made light's tunnel (made_tunnels) keeps the dusk's light its rows carry: the night's floor is the open road's */
    const int lit = (light->beam_tunnel > 0 ? light->beam_tunnel : TUNNEL_BEAM) * lift / 256;
    return lit > scaled ? (uint8_t)lit : scaled;
}

static int lit_pool_share(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || (light->pool == NULL && light->tunnel_pool == NULL) || light->lamp_pct == NULL || light->nodes == 0) return 0;
    const uint32_t at = track_node_light_old_node(light, node) % light->nodes;
    const int pct = light->lamp_pct[at];
    if (pct < 1 || pct >= 100 || !made_tunnel(light, at)) return 0;
    return (100 - pct) * 256 / 100;
}

/* by day the beam comes into a tunnel gradually: none at its first node, half at the second, full from the third (from either mouth): the road does not rise at the mouth where the beam starts. 0..256 */
static int day_beam_edge(const TrackNodeLight *light, uint32_t node)
{
    const uint32_t at = track_node_light_old_node(light, node) % light->nodes;
    for (uint32_t k = 1; k <= 2; k++)
        if (!made_tunnel(light, (at + k) % light->nodes) || !made_tunnel(light, (at + light->nodes - k) % light->nodes)) return (int)(k - 1) * 128;
    return 256;
}

/* xz: the point's place on the ground in metres, or NULL when only the node is known (the node's centre is used with headlight_cone) */
static uint8_t light_at_dark(const TrackNodeLight *light, uint32_t node, int point, const double *xz)
{
    if (light == NULL) return light_at_dark_as(light, node, point, xz, DARK_AS_IS);
    int share = lit_pool_share(light, node);
    if (light->pool == NULL && share <= 0 && unlit_open_at(light, track_node_light_old_node(light, node))) share = 256;   /* lamps at 0 %: the whole beam, by day too */
    if (share <= 0) return light_at_dark_as(light, node, point, xz, DARK_AS_IS);
    if (light->pool != NULL) {   /* at night: from the lit tunnel's own light (100 %) to the unlit one's, the open night with its beam (0 %), by the share the lamps leave */
        const int lit = light_at_dark_as(light, node, point, xz, DARK_AS_IS), unlit = light_at_dark_as(light, node, point, xz, DARK_AS_UNLIT);
        return (uint8_t)(lit + (unlit - lit) * share / 256);
    }
    /* by day a tunnel with lamps under 100 % is drawn in the unlit tables (its class): the dark is its look in the polygons' light and the beam's light comes on top, by the share the lamps leave and as far in as the mouth lets it */
    const int with = light_at_dark_as(light, node, point, xz, DARK_AS_UNLIT), without = light_at_dark_as(light, node, point, xz, DARK_AS_UNLIT_NO_BEAM);
    const int out = without + (with > without ? (with - without) * share / 256 * day_beam_edge(light, node) / 256 : 0);
    return (uint8_t)(out > 255 ? 255 : out);
}

int track_node_light_lamps_beam(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || light->nodes == 0) return 0;
    const uint32_t at = node % light->nodes;
    if (light->lamps_off != NULL && light->lamps_off[at]) return 1;
    return light->lamp_pct != NULL && light->lamp_pct[at] >= 1 && light->lamp_pct[at] < 100;
}

int track_node_light_lamp_floor(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || !light->lamp_bright || light->car_pool == NULL || light->nodes == 0 || node == TRACK_NODE_LIGHT_NO_NODE) return 0;
    const int pc = light->car_pool[node % light->nodes];
    if (pc <= 0) return 0;
    if (light->lamp_local) {   /* port (city_lift 3): local pools, full at the lamp and a few metres round it, the dark base between lamps */
        static const int LOCAL[5] = { 0, 0, 24, 96, 256 };   /* the share (of 256) of the way from the night's floor to full, by class */
        return HEADLIGHT_FLOOR + (256 - HEADLIGHT_FLOOR) * LOCAL[pc > 4 ? 4 : pc] / 256;
    }
    return HEADLIGHT_FLOOR + (256 - HEADLIGHT_FLOOR) * pc / 4;
}

int track_node_light_open_gain_floor(const TrackNodeLight *light, int lift, int lamp_floor)
{
    if (light == NULL || light->pool == NULL) return 256;
    int gain = headlight_pool_gain_at_lift(HEADLIGHT_FLOOR, lift);
    int floor = HEADLIGHT_FLOOR;
    if (light->night_lift > 0) floor += (256 - floor) * light->night_lift / 256;
    if (lamp_floor > floor) floor = lamp_floor;
    if (light->night_lift > 0 && light->beam_on_top) gain = headlight_pool_gain_at_lift(floor, lift);   /* the beam on top of the lifted floor, as light_at_dark */
    if (gain < floor) gain = floor;
    return gain;
}

void track_node_light_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out)
{
    if (light == NULL || (light->pool == NULL && light->tunnel_pool == NULL) || !(light->pool != NULL ? light->pool : light->tunnel_pool)->cone || world == NULL || node == NULL || point == NULL || out == NULL) return;
    for (int32_t i = 0; i < count; i++) {
        const double at[2] = { world[i][0] / 65536.0, world[i][2] / 65536.0 };
        out[i] = track_node_light_at_xz(light, node[i], point[i], at);
    }
}

uint8_t track_node_light_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz)
{
    const uint8_t v = light_at_dark(light, node, point, xz);
    /* port (vegas_objects): the points beyond the road's shoulder (3, 4, 5, 8..10: the walls and the buildings) keep almost full light, the road's own (0, 1, 2, 6, 7) take the dark and the pools */
    const int beyond = point == 3 || point == 4 || point == 5 || point >= 8;
    return light != NULL && light->object_floor > v && beyond ? light->object_floor : v;
}

uint8_t track_node_light_at(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_at_xz(light, node, point, NULL); }

uint8_t track_node_light_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz)
{
    static const int TERRAIN[] = { 2, 3, 4, 5, 7, 8, 9, 10 };
    if (light == NULL || light->data == NULL) return TRACK_NODE_LIGHT_FULL;
    unsigned sum = 0;
    for (size_t i = 0; i < sizeof TERRAIN / sizeof *TERRAIN; i++) sum += track_node_light_at_xz(light, node, TERRAIN[i], xz);
    return (uint8_t)((sum + sizeof TERRAIN / sizeof *TERRAIN / 2) / (sizeof TERRAIN / sizeof *TERRAIN));
}

uint8_t track_node_light_node(const TrackNodeLight *light, uint32_t node) { return track_node_light_node_xz(light, node, NULL); }

uint8_t track_node_light_object_node(const TrackNodeLight *light, uint32_t node, const double *xz)
{
    if (light == NULL || light->data == NULL || light->nodes == 0) return TRACK_NODE_LIGHT_FULL;
    if (light->tunnel != NULL && !track_node_light_tunnel(light, node) && (track_node_light_tunnel(light, node + 1) || track_node_light_tunnel(light, node + light->nodes - 1))) {
        static const int ROAD[] = { 0, 1, 2, 6, 7 };
        unsigned sum = 0;
        for (size_t i = 0; i < sizeof ROAD / sizeof *ROAD; i++) sum += track_node_light_at_xz(light, node, ROAD[i], xz);
        return (uint8_t)((sum + sizeof ROAD / sizeof *ROAD / 2) / (sizeof ROAD / sizeof *ROAD));
    }
    return track_node_light_node_xz(light, node, xz);
}

float track_node_light_lamp_falloff(float distance, float reach)
{
    if (reach <= 0.0f || distance >= reach) return 0.0f;
    const float u = 1.0f - (distance < 0.0f ? 0.0f : distance) / reach;
    return u * u;
}

int track_node_light_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max)
{
    int n = 0;
    if (light == NULL || light->lamps == NULL || light->lamp_n <= 0 || light->nodes == 0 || node[0] == TRACK_NODE_LIGHT_NO_NODE) return 0;
    const int64_t at = track_node_light_old_node(light, node[0]), reach = light->lamp_reach_nodes + 2, size = (int64_t)light->nodes;
    for (int w = -1; w <= 1; w++) {   /* the ring's seam: the lamps just past the end are just before the start */
        if (w != 0 && !light->lamp_ring) continue;
        const int64_t lo = at - reach - (int64_t)w * size, hi = at + reach - (int64_t)w * size;   /* the lamp node range this wrap sees */
        int a = 0, b = light->lamp_n;
        while (a < b) {
            const int mid = (a + b) / 2;
            if ((int64_t)light->lamps[mid].node < lo) a = mid + 1;
            else b = mid;
        }
        for (int i = a; i < light->lamp_n && (int64_t)light->lamps[i].node <= hi && n < max; i++) out[n++] = i;
    }
    return n;
}

float track_node_light_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3])
{
    float heat = 0.0f, sum[3] = { 0, 0, 0 };
    rgb[0] = rgb[1] = rgb[2] = 0.0f;   /* none where no lamp reaches */
    for (int i = 0; i < n; i++) {
        const TrackNodeLightLamp *const l = &light->lamps[idx[i]];
        const double dx = x - l->x, dz = z - l->z;
        double distance = sqrt(dx * dx + dz * dz);
        if (l->reach_along > 0.0f) {   /* an ellipse: the distance along the road counts as reach / reach_along times as far */
            const double on = dx * l->along[0] + dz * l->along[1], across = dx * l->along[1] - dz * l->along[0];
            const double stretched = on * l->reach / l->reach_along;
            distance = sqrt(stretched * stretched + across * across);
        }
        const float f = track_node_light_lamp_falloff((float)distance, l->reach);
        if (f <= 0.0f) continue;
        heat += f;
        for (int k = 0; k < 3; k++) sum[k] += l->rgb[k] * f;
    }
    if (heat <= 0.0f) return 0.0f;
    float top = 0.0f;
    for (int k = 0; k < 3; k++) top = sum[k] > top ? sum[k] : top;
    for (int k = 0; k < 3; k++) rgb[k] = sum[k] / top;
    return top;
}

uint8_t track_node_light_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level)
{
    static const int TERRAIN[] = { 2, 3, 4, 5, 7, 8, 9, 10 };   /* track_node_light_node_xz's points */
    enum { NEAR_MAX = 24 };
    if (light == NULL || light->lamp_lift == NULL || light->lamps == NULL || light->lamp_n <= 0 || !light->lamp_placed || light->nodes == 0 || node == TRACK_NODE_LIGHT_NO_NODE) return level;
    const uint32_t nodes[4] = { node, node, node, node };
    int idx[NEAR_MAX];
    const int n = track_node_light_lamps_near(light, nodes, idx, NEAR_MAX);
    if (n == 0) return level;
    float rgb[3];
    float own = LAMP_BAKE * track_node_light_lamp_at(light, idx, n, x, z, rgb);
    if (own > 1.0f) own = 1.0f;
    const size_t base = (size_t)(track_node_light_old_node(light, node) % light->nodes) * TRACK_NODE_LIGHT_POINTS;
    unsigned sum = 0;
    for (size_t i = 0; i < sizeof TERRAIN / sizeof *TERRAIN; i++) sum += light->lamp_lift[base + (size_t)old_point(light, TERRAIN[i])];
    const float baked = (float)sum / (255.0f * (float)(sizeof TERRAIN / sizeof *TERRAIN));
    if (own <= baked || baked >= 1.0f) return level;
    const float lift = (own - baked) / (1.0f - baked);
    return (uint8_t)((float)level + (float)(TRACK_NODE_LIGHT_FULL - level) * lift + 0.5f);
}

int track_node_light_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3])
{
    enum { RATIO_MAX = 2, NEAR_MAX = 16 };
    int idx[NEAR_MAX];
    const uint32_t nodes[4] = { node, node, node, node };
    const int n = track_node_light_lamps_near(light, nodes, idx, NEAR_MAX);
    float rgb[3];
    const float top = n > 0 ? track_node_light_lamp_at(light, idx, n, x, z, rgb) : 0.0f;
    if (top <= 0.0f) return 0;
    int changed = 0, tunnel_only = 1;   /* port (tunnel_lamps): a tunnel's lamps lift the car to full light, not to the street lamp's ceiling */
    for (int i = 0; i < n; i++) tunnel_only = tunnel_only && light->lamps[idx[i]].tunnel;
    const float ceiling = tunnel_only ? 1.0f : (float)RATIO_MAX;
    for (int k = 0; k < 3; k++) {
        const float lifted = out[k] + LAMP_CAR_ADD * top * rgb[k];
        if (lifted > out[k]) out[k] = lifted < ceiling ? lifted : (out[k] > ceiling ? out[k] : ceiling), changed = 1;
    }
    return changed;
}

int track_node_light_car_pool(const TrackNodeLight *light, uint32_t node, float out[3])
{
    static const float LAMP_GAIN[3] = { 2.6f, 2.4f, 1.8f };   /* at the lamp: the car's ratio times this, warm (the world's tint is dark, a ratio of 1 is the night as it is) */
    enum { RATIO_MAX = 2 };
    if (light == NULL || light->car_pool == NULL || light->nodes == 0 || out == NULL) return 0;
    const uint8_t c = light->car_pool[node % light->nodes];
    if (c == 0) return 0;
    for (int k = 0; k < 3; k++) {
        const float lifted = out[k] * (1.0f + (LAMP_GAIN[k] - 1.0f) * (float)c / 4.0f);
        if (lifted > out[k]) out[k] = lifted < (float)RATIO_MAX ? lifted : (out[k] > (float)RATIO_MAX ? out[k] : (float)RATIO_MAX);
    }
    return 1;
}

static uint32_t ring_step(const TrackNodeLight *light, uint32_t node, int by)
{
    const int64_t n = (int64_t)light->nodes;
    return (uint32_t)((((int64_t)node + by) % n + n) % n);
}

static int outer_step_node(const TrackNodeLight *light, uint32_t node)
{
    if (light->tunnel[node] != 0) return 0;
    const int id = light->tone_id[node];
    return id > 0 && id <= light->tone_count && light->tone[id - 1].look == 3 && light->tone[id - 1].share > 0;
}

int track_node_light_mouth_darken(TrackNodeLight *light, TrackNodeLightMouthRatio ratio, void *user)
{
    if (light == NULL || ratio == NULL || !light->open_tunnel || light->data == NULL || light->tunnel == NULL || light->tone_id == NULL || light->nodes < 3) return 0;
    int changed = 0;
    for (uint32_t t = 0; t < light->nodes; t++) {
        if (light->tunnel[t] == 0) continue;
        for (int dir = -1; dir <= 1; dir += 2) {
            const uint32_t out = ring_step(light, t, dir);   /* the node on the open side */
            if (light->tunnel[out] != 0 || !outer_step_node(light, out)) continue;
            int count = 0;
            while (count < 8 && outer_step_node(light, ring_step(light, t, dir * (count + 1)))) count++;
            float r = ratio(user, t, out);
            if (!(r > 0.0f) || r >= 1.0f) continue;
            for (int e = 1; e <= count; e++) {
                const uint32_t n = ring_step(light, t, dir * e);
                const float f = 1.0f - (1.0f - r) * (float)(count + 1 - e) / (float)(count + 1);
                for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
                    if (p != 0 && p != 1 && p != 6) continue;   /* the road's points (the car reads these): the ratio is of road textures, the rock beside the mouth keeps its own light */
                    uint8_t *const b = &light->data[(size_t)n * TRACK_NODE_LIGHT_POINTS + (size_t)p];
                    *b = (uint8_t)(*b * f + 0.5f);
                }
                changed++;
            }
        }
    }
    return changed;
}
