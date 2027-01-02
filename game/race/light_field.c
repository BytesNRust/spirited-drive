#include "game/race/light_field.h"
#include "game/race/headlight_pool.h"
#include "game/race/light_field_list.h"
#include "game/race/light_field_sky.h"
#include "game/sys/port_log.h"
#include <math.h>
#include <string.h>

static int engine = 1;
static const LightFieldList *lamps;
static const float (*lamp_ground)[2];

void light_field_set_lamps(const LightFieldList *list, const float (*ground)[2])
{
    lamps = list;
    lamp_ground = ground;
}

const LightFieldList *light_field_lamps(void) { return lamps; }

void light_field_select(int which)
{
    engine = which == 2 ? 2 : 1;
    port_log("light engine: %d\n", engine);
}

int light_field_engine(void) { return engine; }

static int by_day;
void light_field_set_day(int day) { by_day = day; }

/* port: engine 2's own light is for a light file's tracks (a made light's tunnels are as they are, in this phase) */
static int own_light(const TrackNodeLight *light) { return engine == 2 && light != NULL && light->open_tunnel && light->look_set; }

/* the light the tunnel tables are made for, of full light */
static double table_unit(const TrackNodeLight *light) { return light->look_light > 100.0 ? light->look_light / 100.0 : 1.0; }

/* what a tunnel's bytes are divided by: the unit its tables give back, none when the road's tables draw them */
static double byte_unit(const TrackNodeLight *light) { return light->road_bytes ? 1.0 : table_unit(light); }


/* the tunnel's colour at `node`: its own look's when it has one, else the file's; the strongest channel 1 (how much light there is, the sum says) */
static void node_cast(const TrackNodeLight *light, uint32_t node, float cast[3])
{
    const float *from = light->look_cast;
    const int id = light->tone_id != NULL && light->nodes > 0 ? light->tone_id[track_node_light_old_node(light, node) % light->nodes] : 0;   /* the zones are as the file runs */
    if (id > 0 && id <= light->tone_count && id <= TRACK_NODE_LIGHT_TONES && light->tone[id - 1].look) from = light->tone[id - 1].cast;
    const float top = fmaxf(from[0], fmaxf(from[1], from[2]));
    for (int k = 0; k < 3; k++) cast[k] = top > 0.0f ? from[k] / top : 1.0f;
}

/* the pools of this frame's headlights, the night's or else a tunnel's by day */
static const HeadlightPool *pools(const TrackNodeLight *light) { return light->pool != NULL ? light->pool : light->tunnel_pool; }

int light_field_beam_in_points(const TrackNodeLight *light) { return own_light(light) && pools(light) != NULL && pools(light)->cone; }

/* port (the new light, phase 4): the cars' headlights as lights of the same sum, white but for a half of the tunnel's colour by day, in the cone's shape.
 * `road` is the open road's full light in the units of `rgb`: outside the night a beam brings the place towards it and no further, so a tunnel never shines over the road outside it at dawn, nor in another colour at dusk.
 * At night a beam brings the open road to the night's own light (its tint), and a tunnel's road takes the same: towards full light it was up to twice as strong inside as outside. Without the cone (no Perspective Correction) the beam stays the drawing's (tunnel_beam). */
#define DAY_BEAM_OWN 0.5f
/* `lit`: the tunnel's own light at the place, 0..1 (0 on the open road). That times BEAM_LIT_CUT is taken off the patch everywhere, so in a lit tunnel it is weaker and its faint rim goes: smaller too, and the tunnel's
 * colour shows. A lamp's light does not count: the patch does not beat as the car goes by them. */
#define BEAM_LIT_CUT 0.5f
static void headlights_add(const TrackNodeLight *light, double x, double z, const float road[3], float lit, float rgb[3])
{
    const HeadlightPool *const pool = pools(light);
    if (pool == NULL || !pool->cone || pool->count <= 0) return;
    const float beam = fmaxf((float)headlight_pool_lift_xz(pool, x, z) / 256.0f - BEAM_LIT_CUT * lit, 0.0f);
    const float strength = light->pool != NULL ? track_node_light_time_mean() : 1.0f;
    /* by day half of the beam's colour is the place's own, the other half white: a white beam there cut the asphalt into grey and brown, a polygon each */
    const float top = fmaxf(rgb[0], fmaxf(rgb[1], rgb[2])), own = by_day && top > 0.0f ? DAY_BEAM_OWN : 0.0f;
    for (int k = 0; k < 3; k++) {
        const float white = own > 0.0f ? 1.0f - own + own * rgb[k] / top : 1.0f;
        rgb[k] += fmaxf(white * (light->pool != NULL ? 1.0f : road[k]) - fminf(rgb[k], 1.0f), 0.0f) * beam * strength;
    }
}

/* a lamp out in the open reaches into a tunnel as the sky does at its mouth, but never less than this many nodes (a tunnel with no gradient still takes some of it) */
enum { LAMP_MOUTH_NODES = 2 };

static float lamp_open(const TrackNodeLight *light, uint32_t node, float sky_share)
{
    if (sky_share >= 1.0f || light->nodes == 0) return sky_share;
    const int64_t size = (int64_t)light->nodes, at = (int64_t)(node % light->nodes);
    for (int in = 0; in < LAMP_MOUTH_NODES; in++)   /* `in`: tunnel nodes between this one and the open */
        for (int way = -1; way <= 1; way += 2) {
            int64_t out = at + way * (in + 1);
            if (light->lamp_ring) out = (out + size) % size;
            else if (out < 0 || out >= size) continue;
            if (!track_node_light_tunnel(light, (uint32_t)out)) return fmaxf(sky_share, 1.0f - (float)(in + 1) / (LAMP_MOUTH_NODES + 1));
        }
    return sky_share;
}

/* The one sum of a point's light in engine 2, 0..1 a channel of what is seen: the sky's layer (white where the sky reaches, the tunnel's colour where it does not), then the fixed lamps and the headlights at the place x, z (`placed` 0: the place is not known, neither is added). */
static void light_at_place(const TrackNodeLight *light, uint32_t node, int point, double x, double z, int placed, float rgb[3])
{
    const float sky = light_field_sky(light, node, point), share = light_field_sky_share(light, node);
    float cast[3], open[3];
    node_cast(light, node, cast);
    track_node_light_sky_colour(open);   /* the sky comes in with the hour's colour, as on the road outside: a white one was a grey band at dusk */
    for (int k = 0; k < 3; k++) rgb[k] = sky * (share * open[k] + (1.0f - share) * cast[k]);
    if (!placed) return;
    if (lamps != NULL && lamps->nodes != 0) light_field_list_add(lamps, node, (float)x, (float)z, lamp_open(light, node, share), rgb);
    for (int k = 0; k < 3; k++) open[k] *= track_node_light_time_mean();
    headlights_add(light, x, z, open, sky * (1.0f - share), rgb);
}

/* the same at the place xz, or at the point's own ground place when NULL */
static void point_light(const TrackNodeLight *light, uint32_t node, int point, const double *xz, float rgb[3])
{
    if (xz != NULL) {
        light_at_place(light, node, point, xz[0], xz[1], 1, rgb);
        return;
    }
    const int known = lamps != NULL && lamp_ground != NULL && lamps->nodes != 0 && point >= 0 && point < TRACK_NODE_LIGHT_POINTS;
    const float *const at = known ? lamp_ground[(size_t)(node % lamps->nodes) * TRACK_NODE_LIGHT_POINTS + (size_t)point] : NULL;
    light_at_place(light, node, point, known ? at[0] : 0.0, known ? at[1] : 0.0, known, rgb);
}

enum { MOUTH_HUE_NODES = 3 };
/* how much of its own colour the light of a tunnel's node has, 0..1: over a mouth's gradient it comes in from none at the node that touches the open road, whose pieces have none of it (with the first step's own
 * share there it began on a line across the road) */
static float mouth_hue(const TrackNodeLight *light, uint32_t node)
{
    if (light->nodes == 0 || light_field_sky_share(light, node) <= 0.0f) return 1.0f;
    const uint32_t at = node % light->nodes;
    for (uint32_t in = 0; in < MOUTH_HUE_NODES && in + 1 < light->nodes; in++)
        if (!track_node_light_tunnel(light, (at + in + 1) % light->nodes) || !track_node_light_tunnel(light, (at + light->nodes - in - 1) % light->nodes)) return (float)in / MOUTH_HUE_NODES;
    return 1.0f;
}

int light_field_hue(const TrackNodeLight *light, uint32_t node, double x, double z, float hue[3])
{
    if (!own_light(light) || !track_node_light_tunnel(light, node)) return 0;
    float rgb[3];
    light_at_place(light, node, 0, x, z, 1, rgb);
    const float top = fmaxf(rgb[0], fmaxf(rgb[1], rgb[2]));
    if (top <= 0.0f) node_cast(light, node, hue);
    else
        for (int k = 0; k < 3; k++) hue[k] = rgb[k] / top;
    const float own = mouth_hue(light, node);
    if (own >= 1.0f) return 1;
    float open[3];
    track_node_light_sky_colour(open);
    const float sky = fmaxf(open[0], fmaxf(open[1], open[2]));
    for (int k = 0; k < 3; k++) hue[k] = own * hue[k] + (1.0f - own) * (sky > 0.0f ? open[k] / sky : 1.0f);
    const float most = fmaxf(hue[0], fmaxf(hue[1], hue[2]));
    for (int k = 0; k < 3; k++) hue[k] /= most;
    return 1;
}

int light_field_polygon_hue(const TrackNodeLight *light, int tone, const uint32_t node[4], const double xz[4][2], float hue[3])
{
    float sum[3] = { 0.0f, 0.0f, 0.0f }, one[3];
    if (tone > 0 && tone <= light->tone_count && light->tone[tone - 1].look == 3) return 0;   /* a mouth's step outside it: the open road's (one inside fades its colour with the sky's share) */
    int said = 0;
    for (int i = 0; i < 4; i++) {
        if (!light_field_hue(light, node[i], xz[i][0], xz[i][1], one)) continue;
        for (int k = 0; k < 3; k++) sum[k] += one[k];
        said++;
    }
    const float top = fmaxf(sum[0], fmaxf(sum[1], sum[2]));
    if (said == 0 || top <= 0.0f) return 0;
    for (int k = 0; k < 3; k++) hue[k] = sum[k] / top;
    return 1;
}

/* each corner's place along the line between two colours, 0 `from` .. 1 `to`; the furthest any corner is from the line */
static float weigh_hues(const float hue[4][3], LightFieldHues *out)
{
    float line[3], length2 = 0.0f, off2 = 0.0f;
    for (int k = 0; k < 3; k++) line[k] = out->to[k] - out->from[k], length2 += line[k] * line[k];
    for (int i = 0; i < 4; i++) {
        float along = 0.0f, d2 = 0.0f;
        for (int k = 0; k < 3; k++) along += (hue[i][k] - out->from[k]) * line[k];
        out->weight[i] = length2 > 0.0f ? fminf(fmaxf(along / length2, 0.0f), 1.0f) : 0.0f;
        for (int k = 0; k < 3; k++) {
            const float d = hue[i][k] - (out->from[k] + line[k] * out->weight[i]);
            d2 += d * d;
        }
        off2 = fmaxf(off2, d2);
    }
    return sqrtf(off2);
}

/* the coloured end of a tunnel's line to white: its own colour, or its lamps' amber where its own is about white */
static void coloured_end(const TrackNodeLight *light, const uint32_t node[4], float end[3])
{
    int i = 0;
    while (i < 3 && !track_node_light_tunnel(light, node[i])) i++;
    node_cast(light, node[i], end);
    if (fminf(end[0], fminf(end[1], end[2])) > 0.85f) memcpy(end, TUNNEL_AMBER, sizeof TUNNEL_AMBER);
}

#define HUE_LINE_OFF 0.2f   /* further than this from the line is another colour; the default lamps' amber is within 0.17 of the line of every shipped tunnel that has lamps */

int light_field_polygon_hues(const TrackNodeLight *light, int tone, const uint32_t node[4], const double xz[4][2], LightFieldHues *out)
{
    float mean[3], hue[4][3], far2 = 0.0f;
    if (!light_field_polygon_hue(light, tone, node, xz, mean)) return 0;
    int a = 0, b = 0;   /* the two corners whose colours are furthest apart */
    for (int i = 0; i < 4; i++) {
        if (!light_field_hue(light, node[i], xz[i][0], xz[i][1], hue[i])) memcpy(hue[i], mean, sizeof mean);
        for (int j = 0; j < i; j++) {
            float d2 = 0.0f;
            for (int k = 0; k < 3; k++) d2 += (hue[i][k] - hue[j][k]) * (hue[i][k] - hue[j][k]);
            if (d2 > far2) far2 = d2, a = i, b = j;
        }
    }
    coloured_end(light, node, out->from);
    float sky[3];   /* the other end: the open road's colour, white by day */
    track_node_light_sky_colour(sky);
    const float top = fmaxf(sky[0], fmaxf(sky[1], sky[2]));
    for (int k = 0; k < 3; k++) out->to[k] = sky[k] / top;
    if (weigh_hues((const float(*)[3])hue, out) <= HUE_LINE_OFF) return 1;
    if (hue[a][0] + hue[a][1] + hue[a][2] > hue[b][0] + hue[b][1] + hue[b][2]) {
        const int whiter = a;
        a = b, b = whiter;
    }
    memcpy(out->from, far2 > 0.0f ? hue[a] : mean, sizeof mean);
    memcpy(out->to, far2 > 0.0f ? hue[b] : mean, sizeof mean);
    (void)weigh_hues((const float(*)[3])hue, out);
    return 1;
}

/* port (BYTES-774): by day, dawn and dusk the pool is in any dark place of the open road too, by the same rule as in a tunnel (the beam's share of
 * the room left), so the darker the place the more it shows; the night's pools are the old light's own */
static uint8_t shade_byte(const TrackNodeLight *light, const double *xz, uint8_t old)
{
    if (light->pool != NULL || light->tunnel_pool == NULL || xz == NULL || !light_field_beam_in_points(light)) return old;
    float rgb[3] = { (float)old / TRACK_NODE_LIGHT_FULL, 0.0f, 0.0f };
    rgb[1] = rgb[2] = rgb[0];
    static const float ROAD[3] = { 1.0f, 1.0f, 1.0f };
    headlights_add(light, xz[0], xz[1], ROAD, 0.0f, rgb);   /* a byte of the road's: its tables bring it to the time's light */
    const double byte = (double)rgb[0] * TRACK_NODE_LIGHT_FULL;
    return (uint8_t)(byte >= 255.0 ? 255 : byte + 0.5);
}

/* `old` (the old light's byte, lit in the shade by the headlights) on the open road; in a tunnel the sum, as the byte its tables show so */
static uint8_t point_byte(const TrackNodeLight *light, uint32_t node, int point, const double *xz, uint8_t old)
{
    if (!own_light(light)) return old;
    if (!track_node_light_tunnel(light, node)) {
        const int known = lamps != NULL && lamp_ground != NULL && lamps->nodes != 0 && point >= 0 && point < TRACK_NODE_LIGHT_POINTS;
        double place[2] = { 0.0, 0.0 };
        if (xz == NULL && known) {
            const float *const at = lamp_ground[(size_t)(node % lamps->nodes) * TRACK_NODE_LIGHT_POINTS + (size_t)point];
            place[0] = at[0], place[1] = at[1];
        }
        return shade_byte(light, xz != NULL ? xz : known ? place : NULL, old);
    }
    float rgb[3];
    point_light(light, node, point, xz, rgb);
    const double byte = (double)fmaxf(rgb[0], fmaxf(rgb[1], rgb[2])) *   /* white in this phase: a lamp's warmth is its tables' */ TRACK_NODE_LIGHT_FULL / (byte_unit(light) * (double)track_node_light_wall_gain(light));
    return (uint8_t)(byte >= 255.0 ? 255 : byte + 0.5);
}

void light_field_pool_heat(const TrackNodeLight *light, const uint32_t node[4], float heat[4])
{
    if (!own_light(light) || lamps == NULL || lamps->nodes == 0) return;
    for (int k = 0; k < 4; k++)
        if (track_node_light_tunnel(light, node[k])) heat[k] = 0.0f;
}

/* whether `node` is a step of a mouth's gradient */
static int gradient_step(const TrackNodeLight *light, uint32_t node)
{
    if (light->tone_id == NULL) return 0;
    const int id = light->tone_id[track_node_light_old_node(light, node) % light->nodes];   /* the slots are in the file's own direction */
    return id > 0 && id <= light->tone_count && (light->tone[id - 1].look == 2 || light->tone[id - 1].look == 3);
}

/* the open road's light by a tunnel's mouth, for a corner of an open road's polygon standing on a tunnel node: the nearest open node's same point (`own` when engine 1, no tunnel there, none near, or the mouth has a gradient: mouth_cells draws that one) */
uint8_t light_field_open_corner(const TrackNodeLight *light, uint32_t node, int point, const double *xz, uint8_t own)
{
    enum { REACH = 8 };   /* longer than any road polygon */
    if (!own_light(light) || light->nodes == 0 || !track_node_light_tunnel(light, node)) return own;
    for (uint32_t d = 1; d <= REACH; d++) {
        const uint32_t side[2] = { (node + light->nodes - d) % light->nodes, (node + d) % light->nodes };
        for (int s = 0; s < 2; s++)
            if (!track_node_light_tunnel(light, side[s])) {
                const uint32_t edge = (side[s] + (s == 0 ? 1u : light->nodes - 1u)) % light->nodes;
                return gradient_step(light, edge) ? own : track_node_light_at_xz(light, side[s], point, xz);
            }
    }
    return own;
}

uint8_t light_field_byte(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_byte(light, node, point); }
uint8_t light_field_at(const TrackNodeLight *light, uint32_t node, int point) { return point_byte(light, node, point, NULL, track_node_light_at(light, node, point)); }

uint8_t light_field_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz)
{
    return point_byte(light, node, point, xz, track_node_light_at_xz(light, node, point, xz));
}

void light_field_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out)
{
    track_node_light_relight_xz(light, world, node, point, count, out);
    if (!own_light(light) || world == NULL || node == NULL || point == NULL || out == NULL) return;
    if (!light_field_beam_in_points(light)) return;   /* the old light wrote nothing: `out` keeps the build's */
    for (int32_t i = 0; i < count; i++) {
        const double xz[2] = { world[i][0] / 65536.0, world[i][2] / 65536.0 };
        out[i] = point_byte(light, node[i], point[i], xz, out[i]);
    }
}

/* what stands at a tunnel's node takes the mean of its terrain points, as the old light's does */
static uint8_t node_byte(const TrackNodeLight *light, uint32_t node, const double *xz, uint8_t old)
{
    static const int TERRAIN[] = { 2, 3, 4, 5, 7, 8, 9, 10 };
    enum { COUNT = sizeof TERRAIN / sizeof *TERRAIN };
    if (!own_light(light) || !track_node_light_tunnel(light, node)) return old;
    unsigned sum = 0;
    for (int i = 0; i < COUNT; i++) sum += light_field_at_xz(light, node, TERRAIN[i], xz);
    return (uint8_t)((sum + COUNT / 2) / COUNT);
}

int light_field_vertex_class(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_vertex_class(light, node, point); }
int light_field_tunnel_class(const TrackNodeLight *light, uint32_t node) { return track_node_light_tunnel_class(light, node); }
uint8_t light_field_node(const TrackNodeLight *light, uint32_t node) { return node_byte(light, node, NULL, track_node_light_node(light, node)); }
uint8_t light_field_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz) { return node_byte(light, node, xz, track_node_light_node_xz(light, node, xz)); }
uint8_t light_field_object_node(const TrackNodeLight *light, uint32_t node, const double *xz) { return node_byte(light, node, xz, track_node_light_object_node(light, node, xz)); }

/* farther from the road's middle than the row's outermost point (and a lamp post's step): not under the tunnel's roof */
static int beside_the_road(uint32_t node, double x, double z)
{
    static const double STEP = 2.0;
    if (lamps == NULL || lamp_ground == NULL || lamps->nodes == 0) return 0;
    const float (*const row)[2] = lamp_ground + (size_t)(node % lamps->nodes) * TRACK_NODE_LIGHT_POINTS;
    double width = 0.0;
    for (int p = 1; p < TRACK_NODE_LIGHT_POINTS; p++) width = fmax(width, hypot((double)(row[p][0] - row[0][0]), (double)(row[p][1] - row[0][1])));
    return hypot(x - (double)row[0][0], z - (double)row[0][1]) > width + STEP;
}

const TrackNodeLight *light_field_open_view(const TrackNodeLight *light, TrackNodeLight *plain)
{
    if (!own_light(light) || (track_node_light_wall_gain(light) == 1.0f && table_unit(light) == 1.0)) return light;
    *plain = *light;
    plain->wall_percent = plain->wall_peak = 100;
    plain->road_bytes = 1;
    return plain;
}

uint8_t light_field_standing(const TrackNodeLight *light, uint32_t node, const double *xz, double x, double z, uint8_t level)
{
    if (!own_light(light) || !track_node_light_tunnel(light, node)) return level;
    const int beside = beside_the_road(node, x, z);
    /* what stands is drawn with the road's tables */
    TrackNodeLight room;
    const TrackNodeLight *const open = light_field_open_view(light, &room);
    if (beside) return track_node_light_object_node(open, node, xz);
    return open == light ? level : light_field_object_node(open, node, xz);
}

uint8_t light_field_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level)
{
    return track_node_light_object_lamp(light, node, x, z, level);
}

float light_field_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half)
{
    return track_node_light_lane(light, node, side, left_half, right_half);
}

/* the light of one node's row at xz: along its points from the centre out on the car's side, each at its own place (a wall's points stand over its foot: the last place out holds) */
static float row_light(const TrackNodeLight *light, uint32_t node, const double xz[2])
{
    const float (*const row)[2] = lamp_ground + (size_t)node * TRACK_NODE_LIGHT_POINTS;
    const double rx = row[1][0] - row[0][0], rz = row[1][1] - row[0][1], length = hypot(rx, rz);
    const float centre = (float)track_node_light_car_point(light, node, 0);
    if (length <= 0.0) return centre;
    const double side = ((xz[0] - row[0][0]) * rx + (xz[1] - row[0][1]) * rz) / length, off = fabs(side);
    const int first = side >= 0.0 ? 1 : 6, points = track_node_light_tunnel(light, node) ? 1 : 2;   /* the edge, and on the open road the ground to the foot of what stands there */
    double from = 0.0;
    float at = centre;
    for (int p = first; p < first + points; p++) {
        const double to = hypot(row[p][0] - row[0][0], row[p][1] - row[0][1]);
        if (to <= from) break;
        const float next = (float)track_node_light_car_point(light, node, p);
        if (off < to) return at + (next - at) * (float)((off - from) / (to - from));
        from = to, at = next;
    }
    return at;
}

int light_field_car_lane(const TrackNodeLight *light, uint32_t node, const double xz[2], float *lane)
{
    if (engine != 2 || light == NULL || light->data == NULL || !light->car_row || xz == NULL || lamps == NULL || lamp_ground == NULL || lamps->nodes < 2) return 0;
    const uint32_t size = lamps->nodes, n = node % size;
    if (!light->open_tunnel && track_node_light_tunnel(light, n)) return 0;   /* a made tunnel: its look has the road's mean in it, the lane is over that mean (track_node_light_lane) */
    float lit = row_light(light, n, xz);
    for (int way = 1; way >= -1; way -= 2) {   /* toward the next node, or back to the one before */
        if (!lamps->ring && (way > 0 ? n + 1 >= size : n == 0)) continue;
        const uint32_t other = (n + (way > 0 ? 1 : size - 1)) % size;
        const float *const a = lamp_ground[(size_t)n * TRACK_NODE_LIGHT_POINTS], *const b = lamp_ground[(size_t)other * TRACK_NODE_LIGHT_POINTS];
        const double dx = b[0] - a[0], dz = b[1] - a[1], length2 = dx * dx + dz * dz;
        const double along = length2 > 0.0 ? ((xz[0] - a[0]) * dx + (xz[1] - a[1]) * dz) / length2 : 0.0;
        if (along <= 0.0) continue;
        if (track_node_light_tunnel(light, n) == track_node_light_tunnel(light, other))   /* a tunnel's row is read apart from the open road's: its mouth has its own steps */
            lit += (row_light(light, other, xz) - lit) * (float)fmin(along, 1.0);
        break;
    }
    *lane = lit / (float)TRACK_NODE_LIGHT_FULL;
    return 1;
}

int light_field_car_pool(const TrackNodeLight *light, uint32_t node, float out[3]) { return track_node_light_car_pool(light, node, out); }

int light_field_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3])
{
    /* port (light engine 2): a tunnel's lamp is placed in the middle of its side's lit strips, and where the walls stand far apart (City 3's wide stretch: 10 to
     * 23 m from the car) that is out of its reach (12 m) though the ceiling's lights hang over the road: to the car it is never farther to the side than this, and
     * the car's light comes and goes by 0.14 a lamp there, near the narrow stretch's 0.15 to 0.18 */
    static const double TUNNEL_LAMP_CAR_ACROSS = 7.5;
    return track_node_light_lamp_car_within(light, node, x, z, engine == 2 ? TUNNEL_LAMP_CAR_ACROSS : 0.0, out);
}

int light_field_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max) { return track_node_light_lamps_near(light, node, out, max); }

float light_field_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3])
{
    return track_node_light_lamp_at(light, idx, n, x, z, rgb);
}

const TrackNodeLight *light_field_table_view(const TrackNodeLight *light, TrackNodeLight *view)
{
    if (!own_light(light)) return light;
    *view = *light;
    view->road_bytes = 0;   /* the tables' view: what is read from it is a tunnel's */
    view->look_light = 100.0 * table_unit(light);
    for (int i = 0; i < view->tone_count && i < TRACK_NODE_LIGHT_TONES; i++) {
        TrackNodeLightTone *const slot = &view->tone[i];
        if (slot->look == 2) slot->blend = 100;   /* a step inside the mouth has the tunnel's tables: its share of sky is in the points */
        if (slot->look == 1 || slot->look == 2) slot->light = (float)view->look_light;
    }
    return view;
}

int light_field_road(const TrackNodeLight *light, const int32_t world[4][3], const int32_t *const cam[4])
{
    if (!own_light(light)) return -1;
    double a[3], b[3], c[3], d[3];
    for (int k = 0; k < 3; k++) {
        a[k] = (double)world[2][k] - world[0][k], b[k] = (double)world[3][k] - world[1][k];
        c[k] = (double)cam[2][k] - cam[0][k], d[k] = (double)cam[3][k] - cam[1][k];
    }
    const double up = a[2] * b[0] - a[0] * b[2], side = a[1] * b[2] - a[2] * b[1], along = a[0] * b[1] - a[1] * b[0];
    if (!(up * up > 0.5 * (side * side + up * up + along * along))) return 0;   /* steeper than 45 degrees: a wall */
    /* the eye is above the plane when the turn of the corners, seen from the eye (camera space), runs against their turn seen from above */
    const double seen = cam[0][0] * (c[1] * d[2] - c[2] * d[1]) + cam[0][1] * (c[2] * d[0] - c[0] * d[2]) + cam[0][2] * (c[0] * d[1] - c[1] * d[0]);
    return up * seen < 0.0;
}
