#include "game/race/light_field.h"
#include "game/sys/port_log.h"

static int engine = 1;

void light_field_select(int which)
{
    engine = which == 2 ? 2 : 1;
    port_log("light engine: %d\n", engine);
}

int light_field_engine(void) { return engine; }

uint8_t light_field_byte(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_byte(light, node, point); }
uint8_t light_field_at(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_at(light, node, point); }
uint8_t light_field_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz) { return track_node_light_at_xz(light, node, point, xz); }

void light_field_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out)
{
    track_node_light_relight_xz(light, world, node, point, count, out);
}

int light_field_vertex_class(const TrackNodeLight *light, uint32_t node, int point) { return track_node_light_vertex_class(light, node, point); }
int light_field_tunnel_class(const TrackNodeLight *light, uint32_t node) { return track_node_light_tunnel_class(light, node); }
uint8_t light_field_node(const TrackNodeLight *light, uint32_t node) { return track_node_light_node(light, node); }
uint8_t light_field_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz) { return track_node_light_node_xz(light, node, xz); }
uint8_t light_field_object_node(const TrackNodeLight *light, uint32_t node, const double *xz) { return track_node_light_object_node(light, node, xz); }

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
