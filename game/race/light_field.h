/* port: the light engine's seam. The renderer asks the light only through these; each is the question track_node_light.h answers under the
 * same name. Engine 1 is that light; engine 2, the new one, answers the same questions here and is, so far, that light too. */
#ifndef TNFS_LIGHT_FIELD_H
#define TNFS_LIGHT_FIELD_H

#include "game/race/track_node_light.h"

/* The engine the next race draws with: 2 the new light, anything else the old one. Logged. */
void light_field_select(int engine);
int light_field_engine(void);

uint8_t light_field_byte(const TrackNodeLight *light, uint32_t node, int point);
uint8_t light_field_at(const TrackNodeLight *light, uint32_t node, int point);
uint8_t light_field_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz);
void light_field_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out);
int light_field_vertex_class(const TrackNodeLight *light, uint32_t node, int point);
int light_field_tunnel_class(const TrackNodeLight *light, uint32_t node);
uint8_t light_field_node(const TrackNodeLight *light, uint32_t node);
uint8_t light_field_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz);
uint8_t light_field_object_node(const TrackNodeLight *light, uint32_t node, const double *xz);
uint8_t light_field_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level);
float light_field_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half);
int light_field_car_pool(const TrackNodeLight *light, uint32_t node, float out[3]);
int light_field_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3]);
int light_field_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max);
float light_field_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3]);

#endif
