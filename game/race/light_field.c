#include "game/race/light_field.h"
#include "game/race/headlight_pool.h"
#include "game/race/light_field_sky.h"
#include "game/sys/port_log.h"
#include <math.h>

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

/* port: engine 2's own light is for a light file's tracks (a made light's tunnels are as they are, in this phase) */
static int own_light(const TrackNodeLight *light) { return engine == 2 && light != NULL && light->open_tunnel && light->look_set; }

/* the light the tunnel tables are made for, of full light */
static double table_unit(const TrackNodeLight *light) { return light->look_light > 100.0 ? light->look_light / 100.0 : 1.0; }

/* The one sum of a point's light in engine 2, 0..1 a channel of what is seen: the sky's layer, then the fixed lamps at the point's ground place. */
static void point_light(const TrackNodeLight *light, uint32_t node, int point, float rgb[3])
{
    rgb[0] = rgb[1] = rgb[2] = light_field_sky(light, node, point);
    if (lamps == NULL || lamp_ground == NULL || lamps->nodes == 0 || point < 0 || point >= TRACK_NODE_LIGHT_POINTS) return;
    const float *const at = lamp_ground[(size_t)(node % lamps->nodes) * TRACK_NODE_LIGHT_POINTS + (size_t)point];
    light_field_list_add(lamps, node, at[0], at[1], light_field_sky_share(light, node), rgb);
}

/* `old` (the old light's byte) on the open road; in a tunnel the sum, as the byte its tables show so */
static uint8_t point_byte(const TrackNodeLight *light, uint32_t node, int point, uint8_t old)
{
    if (!own_light(light) || !track_node_light_tunnel(light, node)) return old;
    float rgb[3];
    point_light(light, node, point, rgb);
    const double byte = (double)fmaxf(rgb[0], fmaxf(rgb[1], rgb[2])) *   /* white in this phase: a lamp's warmth is its tables' */ TRACK_NODE_LIGHT_FULL / (table_unit(light) * (double)track_node_light_wall_gain(light));
    return (uint8_t)(byte >= 255.0 ? 255 : byte + 0.5);
}

uint8_t light_field_byte(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_byte(light, node, point); }
uint8_t light_field_at(const TrackNodeLight *light, uint32_t node, int point) { return point_byte(light, node, point, track_node_light_at(light, node, point)); }

uint8_t light_field_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz)
{
    return point_byte(light, node, point, track_node_light_at_xz(light, node, point, xz));
}

void light_field_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out)
{
    track_node_light_relight_xz(light, world, node, point, count, out);
    if (!own_light(light) || world == NULL || node == NULL || point == NULL || out == NULL) return;
    const HeadlightPool *const pool = light->pool != NULL ? light->pool : light->tunnel_pool;
    if (pool == NULL || !pool->cone) return;   /* the old light wrote nothing: `out` keeps the build's */
    for (int32_t i = 0; i < count; i++) out[i] = point_byte(light, node[i], point[i], out[i]);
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

uint8_t light_field_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level)
{
    return track_node_light_object_lamp(light, node, x, z, level);
}

float light_field_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half)
{
    return track_node_light_lane(light, node, side, left_half, right_half);
}

int light_field_car_pool(const TrackNodeLight *light, uint32_t node, float out[3]) { return track_node_light_car_pool(light, node, out); }

int light_field_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3])
{
    return track_node_light_lamp_car(light, node, x, z, out);
}

int light_field_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max) { return track_node_light_lamps_near(light, node, out, max); }

float light_field_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3])
{
    return track_node_light_lamp_at(light, idx, n, x, z, rgb);
}

const TrackNodeLight *light_field_table_view(const TrackNodeLight *light)
{
    static TrackNodeLight view;
    if (!own_light(light)) return light;
    view = *light;
    view.look_light = 100.0 * table_unit(light);
    for (int i = 0; i < view.tone_count && i < TRACK_NODE_LIGHT_TONES; i++) {
        TrackNodeLightTone *const slot = &view.tone[i];
        if (slot->look == 2) slot->blend = 100;   /* a step inside the mouth has the tunnel's tables: its share of sky is in the points */
        if (slot->look == 1 || slot->look == 2) slot->light = (float)view.look_light;
    }
    return &view;
}
