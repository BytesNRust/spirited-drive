/* port: the light engine's seam. The renderer asks the light only through these; each is the question track_node_light.h answers under the
 * same name. Engine 1 is that light; engine 2, the new one, answers the same questions with its own light: in a tunnel the sum of the fixed lamps,
 * the sky at the mouths and the headlights, with its colour; on the open road the walls' sky and sun. */
#ifndef TNFS_LIGHT_FIELD_H
#define TNFS_LIGHT_FIELD_H

#include "game/race/light_field_list.h"
#include "game/race/track_node_light.h"

/* The engine the next race draws with: 2 the new light, anything else the old one. Logged. */
void light_field_select(int engine);
int light_field_engine(void);
/* Whether the race's hour is the day: by day engine 2's headlights take half of a tunnel's colour, at dawn, dusk and night they are white. */
void light_field_set_day(int day);

/* The light the tunnel's colour tables are made from. Engine 2 with a light file holds a tunnel's fill and the sky coming in at its mouths in the points' light, so its tables are the whole light's (100 percent, or the
 * file's when over), one look from mouth to mouth: `view`, the caller's, made a copy of `light` saying so (its arrays are `light`'s). Otherwise `light` itself, `view` untouched. */
const TrackNodeLight *light_field_table_view(const TrackNodeLight *light, TrackNodeLight *view);

/* The race's fixed point lights and where each row point stands (`ground`: x, z in metres, TRACK_NODE_LIGHT_POINTS a node, list->nodes nodes, as the race runs); engine 2's. The caller keeps both until it sets others.
 * NULL, NULL none. */
void light_field_set_lamps(const LightFieldList *list, const float (*ground)[2]);
const LightFieldList *light_field_lamps(void);

/* The colour of the light at the place x, z of the tunnel node `node`, its strongest channel 1; 0 where engine 2 has no light of its own (the open road, engine 1). */
int light_field_hue(const TrackNodeLight *light, uint32_t node, double x, double z, float hue[3]);
/* The same for a polygon from its four corners' nodes and places (metres): the mean of those that have one; 0 none has, or its tone slot `tone` (the slot plus one, 0 none) is a mouth's gradient step, part
 * open road, which keeps the step's own tables. */
int light_field_polygon_hue(const TrackNodeLight *light, int tone, const uint32_t node[4], const double xz[4][2], float hue[3]);
/* The same as two colours and each corner's weight between them (0 `from`, 1 `to`), for a polygon drawn in both by a dither: `from` the tunnel's own colour (its lamps' amber where that is about white), `to` white.
 * Every polygon of a tunnel has the same two, so along a shared edge both draw the same; a polygon with a light of a colour off that line takes its own two furthest corners instead. A corner with no colour of its own has
 * the others' mean. */
typedef struct { float from[3], to[3], weight[4]; } LightFieldHues;
int light_field_polygon_hues(const TrackNodeLight *light, int tone, const uint32_t node[4], const double xz[4][2], LightFieldHues *out);

/* The light as what is drawn with the road's tables reads it: engine 2 with walls or a tunnel's light over 100 keeps headroom in a tunnel's bytes that only the tunnel's tables give back, so `plain`, a copy of `light`
 * without it (its arrays are `light`'s), for reading bytes only. Otherwise `light` itself. */
const TrackNodeLight *light_field_open_view(const TrackNodeLight *light, TrackNodeLight *plain);

/* The street lamps' pool over a polygon with corners at `node`: 0 where engine 2's sum already holds the lamps (a tunnel's node), so a mouth's half-open piece does not count them twice. */
void light_field_pool_heat(const TrackNodeLight *light, const uint32_t node[4], float heat[4]);

/* 1 when engine 2's points carry the headlights themselves (its tunnels, with the cone): the drawing adds no beam of its own there */
int light_field_beam_in_points(const TrackNodeLight *light);

uint8_t light_field_byte(const TrackNodeLight *light, uint32_t node, int point);
uint8_t light_field_at(const TrackNodeLight *light, uint32_t node, int point);
uint8_t light_field_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz);
void light_field_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out);
uint8_t light_field_open_corner(const TrackNodeLight *light, uint32_t node, int point, const double *xz, uint8_t own);
int light_field_vertex_class(const TrackNodeLight *light, uint32_t node, int point);
int light_field_tunnel_class(const TrackNodeLight *light, uint32_t node);
uint8_t light_field_node(const TrackNodeLight *light, uint32_t node);
uint8_t light_field_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz);
uint8_t light_field_object_node(const TrackNodeLight *light, uint32_t node, const double *xz);
/* what stands at (x, z): `level` as it was made, but the old light's (`xz` as object_node's) when engine 2 and it stands beyond the road of a tunnel's node */
uint8_t light_field_standing(const TrackNodeLight *light, uint32_t node, const double *xz, double x, double z, uint8_t level);
uint8_t light_field_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level);
float light_field_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half);
/* The row's light 0..1 under a car at xz (metres) by `node`, as the road is drawn there: between the row's points at their own places, the ground beside the road too, and from the node's row to the
 * next one's. 0 (`lane` untouched) where engine 2 does not draw the track or does not know the points' places, and in a made tunnel: the caller takes light_field_lane. */
int light_field_car_lane(const TrackNodeLight *light, uint32_t node, const double xz[2], float *lane);
int light_field_car_pool(const TrackNodeLight *light, uint32_t node, float out[3]);
int light_field_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3]);
int light_field_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max);
float light_field_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3]);

/* port (walls word): 1 the polygon of these corners (16.16, y up; `cam` the same ones in camera space) is a tunnel's road, flat and under the eye, 0 a wall or the ceiling; -1 the old light, which says it itself */
int light_field_road(const TrackNodeLight *light, const int32_t world[4][3], const int32_t *const cam[4]);

#endif
