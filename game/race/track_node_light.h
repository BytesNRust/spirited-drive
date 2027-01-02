/* port: the light effects' baked light. The PS1 CD has, for each track and time
 * of day (A, B, C), a Z<TRACK><A|B|C>.LGT: u32 node count, u32 scale, 11 bytes of intensity a node (0 black, 255 full)
 * in the order of the node's terrain row (TriRow: middle, right[0..4], left[0..4]), then a 12-byte CRCF trailer. The road's
 * points never darken; the terrain under a bridge does. In a tunnel a 0 beyond a lit wall foot (point 2 / 7 at TRACK_NODE_LIGHT_WALL_FOOT or more) is
 * no data, not black: track_node_light_at gives it TRACK_NODE_LIGHT_WALL, about half light, as the the console version's tunnel walls, pillars and ceiling look. The bytes are the user's own files, read
 * at the race's start; nothing of them is in the repo, and the tests use made-up rows. */
#ifndef TNFS_TRACK_NODE_LIGHT_H
#define TNFS_TRACK_NODE_LIGHT_H

#include "game/race/headlight_pool.h"
#include "game/race/psx_lgs.h"

#include <stddef.h>
#include <stdint.h>

enum { TRACK_NODE_LIGHT_POINTS = 11, TRACK_NODE_LIGHT_FULL = 255, TRACK_NODE_LIGHT_WALL = 128, TRACK_NODE_LIGHT_WALL_FOOT = 64, TRACK_NODE_LIGHT_TUNNEL_ROAD = 100, TRACK_NODE_LIGHT_MOUTH_OPEN = 30 };

enum { TRACK_NODE_LIGHT_BEAM_TUNNEL = 180 };   /* port: the light out of 255 the console version headlight beam gives a tunnel's walls and road and a lit hall's, at night (the exe's TUNNEL_BEAM is 150) */
enum { TRACK_NODE_LIGHT_SNOW_SLOTS = 144 };   /* TRACK_TEXTURE_SLOTS (track_art.h), checked in track_light_file.c */

/* port (track light file, `tone`): a scene tone a track's stretch takes: a colour and how strongly (0..100) the stretch's polygons are seen through it. At most TRACK_NODE_LIGHT_TONES distinct ones a track, a tunnel mouth's gradient steps among them. */
enum { TRACK_NODE_LIGHT_TONES = 31, TRACK_NODE_LIGHT_TONE_BASE_BITS = 3 };   /* a vertex class's scene tone field is 5 bits: 1..31 the tones */

/* port (track light file, `lamp`): a street lamp as light: where it stands, how far it reaches and the colour it adds (the colour already times its percent / 100: 1 is a lamp at 100 percent) */
typedef struct { uint32_t node; float x, z, reach; float rgb[3]; int tunnel; float along[2], reach_along; uint16_t strip; float car_reach_scale; uint8_t inside; } TrackNodeLightLamp;   /* tunnel: a tunnel's or cavern's lamp (tunnel_lamps.h): it lights the tunnel's polygons too, over their own light, and bakes nothing into the rows. strip: the points of the row the lamp stands across (a `lamp` line's STRIP; 0 none). reach_along > 0: its pool is an ellipse, that reach along the road (`along`, the road's direction, a unit vector) and `reach` across it (the walls); 0 round. car_reach_scale > 0: the car takes this lamp that many times as far as the road does (both axes) */
enum { TRACK_NODE_LIGHT_LAMP_RADIUS = 5 };   /* the nodes a lamp with no radius of its own reaches */
/* A slot is a scene tone (look 0: `rgb` and `percent`, the colour the stretch's polygons are seen through) or, shared with them, a tunnel zone's own look (look 1: `light`, percent of full light, and
 * `cast`, 0..1 a channel, as the time's tunnel_tone: a tunnel zone whose look is not the track's). No padding: slots are compared and copied as bytes. */
typedef struct { uint8_t rgb[3]; uint8_t percent; uint8_t look; uint8_t blend; uint8_t own; uint8_t share; float light; float cast[3]; } TrackNodeLightTone;
/* look 3 is a step of the gradient on the OPEN road before a tunnel's mouth and past its other end: `blend` the tunnel's colour's share (percent, as look 2), `share` the percent of the way the road's light goes from the row's byte to
 * TRACK_NODE_LIGHT_MOUTH_OPEN (the open road's light at which it looks as dark as the tunnel's own road surface, so the road meets it with no step); `light` and `cast` the tunnel's.
 * look 2 is a tunnel mouth's gradient step (`tunnel A B gradient N`): `light` and `cast` are the tunnel's, and `blend` (1..99) the percent of the way from the open road's light (the time's own tint) to them; `own` 1: the tunnel's colour is its own (a `tunnel_look A B` colour), kept whole on every step, else the time's, faded by the blend with the light */

typedef struct {
    uint8_t *data;      /* nodes * TRACK_NODE_LIGHT_POINTS bytes (owned), NULL when none is loaded */
    uint8_t *data_open; /* port (tunnel gradient): `data` as it was before track_node_light_mouth_darken (owned), NULL when it changed nothing: what the open road's own light is read from */
    uint8_t *data_plain; /* port (pool_brightness): `data` as it was before the file's `brightness` lines (owned), NULL when the file has none: the headlights' pool takes most of its row from it */
    uint32_t nodes;
    PsxLgs script;      /* the track's light script (track_node_light_set_script), read when `scripted` */
    int scripted;
    HeadlightPool *tunnel_pool; /* port (tunnel_pool): by day, dawn and dusk (pool NULL) the player's beam in a tunnel whose lamps are at 0 %: the pool used for those nodes only (not owned; NULL none) */
    HeadlightPool *pool; /* port (headlight_beams): the cars' pools of light the night's nodes are lifted by (headlight_pool.h); NULL none (not owned: the one who set it
                         * keeps the nodes up to date; the light reads it through a const TrackNodeLight) */
    uint8_t *hall;      /* port (made light): per node (owned), 1 where the node is a lit hall's (light_synth.h: the car takes the lamps' alternation there); NULL none */
    uint8_t *tunnel;    /* port (made_tunnels): 1 per node the road marks a tunnel (owned), the made light's; NULL none (then the rows decide: track_node_light_tunnel) */
    int city_tunnel;    /* port (made_tunnels): 1 CY1, 2 CY2 and CY3, 3 TR3: the road tunnels' tables take the CD's warm cast and the light it needs (ported_view.c) */
    int look_set;       /* port (track light file): 1 the file gives the tunnels' look: look_light (percent of full light: 100 is row 255, at any time of day) and look_cast (the colour, 0..1 a channel); 0 the made light's own (warm_*, neutral_cast) */
    double look_light;
    int road_bytes;     /* port (light_field_open_view): this copy's bytes are read for the road's tables, so they keep nothing back for a tunnel's light over full */
    float look_cast[3];
    int wall_percent;   /* port (walls word): the walls' percent of the road's light in an open tunnel; 0 is TRACK_NODE_LIGHT_WALL_PERCENT (the light file's `tunnel_look walls P`) */
    uint16_t *wall_node; /* a tunnel's own walls percent per node (owned), 0 the time's; NULL none */
    int wall_peak;       /* the largest of wall_node */
    int open_tunnel;    /* port (open tunnel, 2026-12-10): 1 the light comes from a track light file (Restomod): its tunnels are the open road's row x the look, with no cap on the road, no car-only ramp and the walls a TRACK_NODE_LIGHT_WALL_PERCENT of the road's. 0 a made light: the console's dark tunnel road as ever */
    float warm_cast[2][3];   /* port (made_tunnels): city_tunnel's tunnel look [0 day, 1 night]: the cast of the dim levels (red, green, blue) ... */
    int warm_percent[2];     /* ... and its light, the gain over the made tunnel's own in percent (light_synth_warm_look; 0 none) */
    int neutral_cast;   /* port (made_tunnels): 1 where the road tunnels' tables keep the palette's own hue, no olive-orange cast (Burnt Sienna's mine is blue); 0 the cast */
    int car_row;        /* port (cars read the row): 1 the cars take the row's light by their lane (track_node_light_lane) and not canyon, car_dim or car_tone; set when the light comes from a track's file or by TNFS_CAR_ROW=1 */
    uint8_t *canyon;    /* port (canyon_shade): per node (owned), 1 where TR6's property-16 stretch (the canyon) is; NULL none */
    uint8_t *lamps_off; /* port (track light file, `tunnel_lamp ... 0`): per node (owned), 1 in a tunnel or hall whose lamps are at 0 %: the car there has no lamp alternation (an unlit tunnel does not blink the car); NULL none */
    uint8_t *lamp_pct;  /* the written lamp strength (0..100) of a tunnel node, 255 where none is written (owned): by day the player's beam also lights a lit tunnel, by (100 - this) % */
    uint8_t *car_dim;   /* port (parking_dark): per node (owned), 1 where the car keeps the darkest tone of the lamp alternation with no alternating (TR7's parking); NULL none */
    int forest_road;    /* port (forest_neutral): 1 and the file's nodes forest_from..forest_to, which the rows mark as a tunnel (a forest's shade), are drawn with the road's tables, not a tunnel's cast */
    uint32_t forest_from, forest_to;
    int shoulder_road;  /* port (shoulder_light): the shoulder's far edge (points 2 and 7) takes at least the road's light (1 or 6) before the beam and the lamps scale it, in the open night; 0 its own row */
    int shoulder_plain; /* port (shoulder_plain): 1 the pool's row before the file's `brightness` lines (data_plain) takes the shoulder's light from the road too, as the row itself does (the second light engine); 0 it loses it when the file has any such line */
    int lamp_bright;    /* port (lamp_pool_bright): a street lamp's pool (car_pool's classes) is not dimmed by the night's dark floor; 0 it is */
    int night_lift;     /* port (city_lift, vegas_lift): 0..256, how far toward full the open night's dark floor is lifted (0 none: the pools' own floor) */
    int beam_on_top;    /* port (city_lift 3): with night_lift the beam's gain is taken on top of the lifted floor, not as the larger of the two; 0 the larger (city_lift 1 and 2, vegas_lift) */
    int lamp_local;     /* port (city_lift 3): a street lamp's floor (track_node_light_lamp_floor) falls off steeply with the pool's class, full only at the lamp (class 4), so the pools are local and the road between lamps keeps the dark base for the beams; 0 linear in the class */
    int beam_open;      /* port (city_lift 3): the light out of 255 the headlight beam gives the open ground at its full, where the night's own rows are darker (the City's are about 98); 0 the beam only scales the row's light */
    int tunnel_floor;   /* port (city_lift 3): a tunnel's dark floor (of 256) in place of TUNNEL_FLOOR, so its lamps stand out against a darker open night; 0 TUNNEL_FLOOR */
    uint8_t object_floor;   /* port (vegas_objects): the least light (of 255) a 3D object (a building, a sign) takes from its node; 0 none, the node's own light */
    int gate_board;     /* port (finish_gate_light): the stage gate's scenery board plus one, which keeps full light at night (finish_gate_light.h); 0 none */
    int beam_tunnel;    /* port (the tunnel headlight, always on with the headlight beams at night): the light out of 255 the beam gives the walls and road of a tunnel or a lit hall (TRACK_NODE_LIGHT_BEAM_TUNNEL); 0 with no headlights (TUNNEL_BEAM in a tunnel, nothing in a hall) */
    uint8_t *pool_class; /* port (lamp_pool_tint): per node (owned), 0 none, 1..4 how strong a street lamp's pool is there (terrain_light_lamp_classes); NULL none */
    uint8_t snow_map[TRACK_NODE_LIGHT_SNOW_SLOTS];   /* port (snow_weather): the places file's `snow_map from to` lines: texture slot `from` is drawn with slot `to`'s bitmaps in the rally (track_art_remap_slots); to + 1, 0 none */
    int snow;           /* port (snow_weather): the places file's `snow 1`: the track's rain is snow (weather_snow.h), and its rally road is covered in it (rally_gravel.h) */
    int from_places;    /* port (tunnel_dry): the tunnel / canyon / car_dim arrays are a places file's (track_light_place_parse): the only source of the closed zones, the road's bits are not added to them */
    int from_file;      /* port (track light file): the light is a file's, whatever the port's flags: its canyon and tunnel nodes count without canyon_shade / car_tunnel_light on */
    TrackNodeLightTone tone[TRACK_NODE_LIGHT_TONES];   /* port (`tone`): the track's scene tones, tone_count of them */
    int tone_count;
    uint8_t *tone_id;   /* per node (owned): the node's tone's number plus one (1..tone_count), 0 none; NULL no tone at all */
    uint16_t *tone_mask;/* per node (owned): the points of the node's row the tone is on (bit p: p0..p10), all of them for a stretch with no strip */
    uint8_t *car_tone;  /* port (track light file, tono_coche): per node 4 bytes (owned), the car's tone there: red, green, blue and its intensity 0..100; NULL none (light_tint_car_tone_table) */
    uint8_t *car_pool;  /* port (lamp_car_shade): per node (owned), 0 none, 1..4 how strong a street lamp's pool is under a car there (the new node's); NULL none */
    uint32_t *lamp_node;    /* port (track light file export): the nodes of the street lamps the pools were made from (owned), lamp_node_count of them, and whether the track is a ring; the export writes them as `lamp` lines */
    int lamp_node_count, lamp_ring;
    TrackNodeLightLamp *lamps;    /* port (track light file, `lamp`): the file's lamps, by node (owned), lamp_n of them; NULL none. Their x / z / reach are set by track_node_light_lamps_place */
    uint8_t *lamp_lift;     /* port (`lamp`): per row point (nodes * TRACK_NODE_LIGHT_POINTS, owned), how much the lamps lift it, 0..255 (the baked pools: the open night's floor rises by it); NULL none */
    int tunnel_lamp_n;   /* port (tunnel_lamps): how many of the lamps are a tunnel's or cavern's (their `tunnel` set); the car's tunnel light then has no parity alternation, the lamps' pools make it */
    int lamp_n, lamp_placed, lamp_reach_nodes;   /* lamp_placed: x / z / reach are in metres; lamp_reach_nodes: the widest lamp's radius in nodes */
    int pooled;         /* port (lamp_pools): the street lamps' pools are in `data` already (terrain_light_add_pools) */
    int reversed;       /* port: the track runs the other way round (tri_reverse.h): a node and a side are asked as the new file has them, the
                         * file's are the old ones (node j is the file's (nodes - j) mod nodes, the two chains of a row swapped). Last. */
} TrackNodeLight;

/* The track's light script (the LGS, copied): the points' light is then the exe's (light_tint_script_light, by block and node parity, as grey: the luminance of the
 * three channels, 0..255 with 255 the lit road), the tunnels are the script's RAMP contexts, and the fitted rules below are not used. Without one the
 * LGT's bytes are read as they are and the fitted rules stand. 1 on success. */
int track_node_light_set_script(TrackNodeLight *light, const PsxLgs *script);

/* The LGT byte of a point as the file has it (the node taken modulo the nodes, the last node as the one before it; TRACK_NODE_LIGHT_FULL out of range). */
uint8_t track_node_light_byte(const TrackNodeLight *light, uint32_t node, int point);

void track_node_light_free(TrackNodeLight *light);

/* port: the light as a reversed track asks it (see `reversed`). 1 on success. */
int track_node_light_set_reversed(TrackNodeLight *light, int reversed);

/* The node of the file's (and the script's) own direction that node `node` of the track as it runs is: `node` modulo the nodes, mirrored when reversed. */
uint32_t track_node_light_old_node(const TrackNodeLight *light, uint32_t node);

/* 1 when node `node` is in a tunnel: in a script's RAMP context, or without a script its row is a tunnel's: a lit wall foot (point 2 or 7, TRACK_NODE_LIGHT_WALL_FOOT or more) with 0s from point 4 / 9 on, either side.
 * Its road is dimmed (TRACK_NODE_LIGHT_TUNNEL_ROAD), its wall foot capped (TRACK_NODE_LIGHT_WALL) and its darkened light cast (the renderer). 0 without data. */
int track_node_light_tunnel(const TrackNodeLight *light, uint32_t node);

/* port (tunnel look): 1 when `node` is in a tunnel of a light that has a look (look_set): its road can be lit above full light (a tunnel_tone over 100), so what is drawn on the road (the car's shadow) is
 * made in the shown palette. 0 otherwise. */
int track_node_light_look_tunnel(const TrackNodeLight *light, uint32_t node);

/* port (weather_zones): 1 when `node` is a closed zone for the weather (no rain, fog or lightning inside): the file's `tunnel` nodes (a made light's road tunnels) and its halls (a tunnel with a lot of light), or the rows' tunnel
 * where the light has no tunnel array. A node the light marks `canyon` is open air. */
int track_node_light_weather_closed(const TrackNodeLight *light, uint32_t node);

/* port (open tunnel): the walls' light in percent of the road's in a file's tunnel (the console's wall / road ratio, 128 / 100); the factor the tables' gain takes when it is over 100, so the road's bytes stay under 255 and the walls' keep their ratio. 1 for a light that is not an open tunnel's */
enum { TRACK_NODE_LIGHT_WALL_PERCENT = 128 };
int track_node_light_wall_percent_at(const TrackNodeLight *light, uint32_t node);   /* a node's: its tunnel's own, else the time's */
int track_node_light_wall_percent(const TrackNodeLight *light);   /* the light's walls percent (its own, or the default) */
float track_node_light_wall_gain(const TrackNodeLight *light);
/* the time's mean tint (drive_light_tint's), which an open tunnel's gradient steps start from in the polygons' light; 1 until set */
void track_node_light_set_time_mean(float mean);
float track_node_light_time_mean(void);
/* port (tunnel hue): the time's tint as shown (the palette is tinted whole): sets the mean above and, unless `night` (its hue stays), the factors that take the hue back inside a file's tunnel */
void track_node_light_set_time_tint(const float shown[3], int night);
/* `cast` times those factors, `weight` of the way (a mouth's step, a car half in): 0 none, 1 all */
void track_node_light_hue_back(float weight, float cast[3]);
/* the colour of the open road's light as the tables that give the time's hue back show it (1 1 1 by day, and at night, which keeps its hue): its mean is the time's */
void track_node_light_sky_colour(float out[3]);

/* A file tunnel's mouths (open_tunnel): the open road's outer gradient steps darken toward the tunnel's road texture, which is darker data than the open road's. `ratio(user, tunnel_node, outside_node)` is the tunnel's
 * road texture's brightness over the open road's at one mouth (the nodes are the light's own); clamped to (0, 1]. The open node e out from the mouth, of N outer steps, has its row scaled by 1 - (1 - ratio) * (N + 1 - e) / (N + 1),
 * so the row (the polygons, the car) meets the tunnel's surface. Returns the nodes changed; a light that is not an open_tunnel, and a mouth with no outer steps, change nothing. */
typedef float (*TrackNodeLightMouthRatio)(void *user, uint32_t tunnel_node, uint32_t outside_node);
int track_node_light_mouth_darken(TrackNodeLight *light, TrackNodeLightMouthRatio ratio, void *user);

/* port (tunnel zone looks): the light the road gets at `node` (the game's node), 0..1: the mean of the row's road points (0, 1 and 6) as the world takes them (a tunnel's road is capped at
 * TRACK_NODE_LIGHT_TUNNEL_ROAD of 255), without the headlights' pools; 1 with no rows. A car in a tunnel is never brighter than this. */
float track_node_light_road_light(const TrackNodeLight *light, uint32_t node);

/* port (tunnel zone looks): the look of the tunnel at file node `at` (the node as the file numbers it, 0..nodes - 1): the light (percent of full light) and the colour its zone gives, or the time's
 * tunnel_tone when the zone has none of its own. 0 (outputs untouched) when the light has no look (look_set 0). */
int track_node_light_zone_look_at(const TrackNodeLight *light, uint32_t at, double *percent, float cast[3]);
/* the same with a gradient step's blend taken: the light and colour part of the way from the open road's (the time's mean tint `mean`, 1 when 0 or less) to the zone's. Equal to zone_look_at elsewhere. */
int track_node_light_zone_look_blend(const TrackNodeLight *light, uint32_t at, float mean, double *percent, float cast[3]);
/* the tone ids (bit id) that are gradient steps: a polygon whose corners are in different steps takes the shallowest (the lowest id, steps are numbered by depth), see track_fence.h */
uint32_t track_node_light_gradient_ids(const TrackNodeLight *light);

/* port (track light file): how the polygons of a tunnel are tabled for the time whose ambient tint is `shown` (drive_light_tint): the tables' tint (three equal channels in a tunnel's own light), the
 * cast of its darkened levels and the least light, or no cast at all (`cast_on` 0: the open road's tables). `lit_tint` is the open road's. `lamp_count`: the CD's lamps the track has. The look is the file's
 * (look_set: the light's percent is of full light, so the gain is it over the time's own tint) else the made light's (light_synth_warm_look, the mine's, the olive default). */
typedef struct { int cast_on; float tint[3]; float cast[3]; float min_light; } TrackNodeTunnelLook;
void track_node_light_tunnel_look(const TrackNodeLight *light, const float shown[3], const float lit_tint[3], int lamp_count, TrackNodeTunnelLook *out);

/* port (`tone`): the class of the point `point` (a row's point as track_node_light_at takes it) of node `node`: track_node_light_tunnel_class in the low TRACK_NODE_LIGHT_TONE_BASE_BITS bits and the point's tone (1..TRACK_NODE_LIGHT_TONES, 0 none) above them */
int track_node_light_vertex_class(const TrackNodeLight *light, uint32_t node, int point);

/* port (`lamp`): a lamp's light at a distance: (1 - distance / reach)^2 under reach, else 0: full under the lamp, smooth to nothing at the reach, no step anywhere */
float track_node_light_lamp_falloff(float distance, float reach);

/* port (`lamp`): the lamps within reach of the four nodes of a polygon (the track as it runs; TRACK_NODE_LIGHT_NO_NODE ones count for none): their indexes into `lamps`, at most `max`. Returns how many. */
int track_node_light_lamps_near(const TrackNodeLight *light, const uint32_t node[4], int out[], int max);

/* port (`lamp`): the light of the lamps `idx` (n of them) at the ground point x, z (metres): the sum of their strengths times their falloffs (0 none), and in `rgb` their colour (the mean weighted by what each gives, 0..1 a channel). */
float track_node_light_lamp_at(const TrackNodeLight *light, const int idx[], int n, double x, double z, float rgb[3]);

/* port (`lamp`): a car at ground point x, z (node `node`) lit by the lamps: their colour times LAMP_CAR_ADD added to the ratio `out` (never darkened, to the ceiling the old pool had): 1 when it changed. */
#define LAMP_ADD 0.4f        /* what a lamp at 100 percent adds under it, as a share of full (255) */
#define LAMP_CAR_ADD 0.6f
#define LAMP_BAKE 1.0f       /* how far toward full light a lamp at 100 percent lifts the rows and the night's floor under it */
int track_node_light_lamp_car(const TrackNodeLight *light, uint32_t node, double x, double z, float out[3]);
/* the same, with a tunnel lamp never counted farther to the side of the car than `tunnel_across_max` metres (0: its true distance) */
int track_node_light_lamp_car_within(const TrackNodeLight *light, uint32_t node, double x, double z, double tunnel_across_max, float out[3]);

/* port (`lamp`): the light level `level` of an object at the ground point x, z (metres) beside node `node` (its terrain's mean, as track_node_light_node), raised to what the lamps' pool gives there. The rows' bake lifts the
 * terrain points of the node by the lamps' falloff at each point's own place (lamp_lift), and an object takes their mean: where the object's own place is lit more than that mean (a building nearer the lamp than the
 * verge's points are), the level rises by the difference, as the bake would have put it (the same toward-full lift, not added twice). Unchanged with no lamps, no bake (lamp_lift NULL), or where the lamps give the
 * object no more than its terrain's. */
uint8_t track_node_light_object_lamp(const TrackNodeLight *light, uint32_t node, double x, double z, uint8_t level);

/* port (lamp_pool_tint): what the light of the polygons at `node` is tabled by: 1 a tunnel (track_node_light_tunnel), 2..5 a street lamp's pool of class 1..4 (the road there takes a warm tint), 0 else. */
/* 1 where the player's lamps are lit by day in a tunnel for its beam: its lamps are at 0 %, or written under 100 % (the beam fades as they go up) */
int track_node_light_tunnel_class(const TrackNodeLight *light, uint32_t node);

/* port (lamp_car_shade): a car's light ratio (`out`, 0..1 a channel) times a warm lamp gain by the pool at `node` (car_pool, 2.6 / 2.4 / 1.8 at the strongest, fading with its class, at most 2, never darkened): 1 when it
 * changed, 0 with no pool there. */
int track_node_light_car_pool(const TrackNodeLight *light, uint32_t node, float out[3]);

/* port (cars read the row): the light 0..1 a car has from the row of `node` at `side` metres from the road's centre (positive to the right; `left_half`, `right_half` the road's half widths in metres):
 * the centre (point 0) at 0, the right edge (point 1) at the right half, the left edge (point 6) at the left half, linear between and held beyond. Without data 1. In a tunnel node the road's mean
 * is divided out (the tunnel's own look already has it: only the lateral difference remains, never above 1). */
/* port (cars read the row): the metres a car at (px, pz) is to the right of the road's centre line at the node (ax, az), the road running on to the next node (bx, bz): the heading's right is (fz, -fx). Checked in a
 * real run: TNFS_START_SIDE=-5 (left) reads about -5, +5 about +5. 0 when the two nodes are the same place. */
double track_node_light_side(double ax, double az, double bx, double bz, double px, double pz);

/* The two nodes whose line is the road's heading at `node` of a track of `count` nodes: `node` and the next on a circuit (wrapping), on an open track the next too, but at its last node the
 * one before it and `node` (the node past the end holds no position: a heading to it pointed at the origin). `*at` is the node itself, kept inside the track (a node past the end of an open track is
 * its last). 0 when the track has fewer than two nodes. */
int track_node_light_heading_nodes(int32_t node, uint32_t count, int circuit, uint32_t *at, uint32_t *from, uint32_t *to);
/* The file's light at a row point of `node` as the car reads it, the headlights' pool and the lamps not in it; in a file's tunnel the row itself. */
uint8_t track_node_light_car_point(const TrackNodeLight *light, uint32_t node, int point);
float track_node_light_lane(const TrackNodeLight *light, uint32_t node, double side, double left_half, double right_half);

/* The intensity of terrain-row point `point` (0..10, TriRow order) of node `node` (taken modulo the nodes); the file's last
 * node is not light (random bytes) and takes the one before it; TRACK_NODE_LIGHT_FULL without data or for a point out of range. */
/* a row of TRACK_NODE_LIGHT_POINTS bytes as a file has it: 1 when its bytes are a tunnel's, and 1 when point `point` of a tunnel's row is no data (written 0 beyond a lit wall foot: drawn lit) */
int track_node_light_row_tunnel(const uint8_t *row);
int track_node_light_row_no_data(const uint8_t *row, int point);
uint8_t track_node_light_at(const TrackNodeLight *light, uint32_t node, int point);
/* the same without the darkening of the gradient's outer steps: the open road's own light at that place */
uint8_t track_node_light_at_open(const TrackNodeLight *light, uint32_t node, int point);

/* port (headlight_cone): the same for a point of the row at the ground place xz = { x, z } in metres (NULL: as track_node_light_at, the node's own place): with the pool's cone on the beam is the
 * cone's at that place, so the light changes inside a polygon's corners and not a node's row at a time. */
uint8_t track_node_light_at_xz(const TrackNodeLight *light, uint32_t node, int point, const double *xz);

/* The light of what stands at a node (a scenery object): the mean of its terrain points' intensities, the road's left out;
 * TRACK_NODE_LIGHT_FULL without data. */
uint8_t track_node_light_node(const TrackNodeLight *light, uint32_t node);

/* The light of an object standing at `node` (xz as track_node_light_node_xz: its own place in the cones, NULL the node's): track_node_light_node_xz, except at a tunnel's mouth (a node that is not in the tunnel with
 * the tunnel on the next or the one before: where the portal stands), which takes the OPEN road's light: the mean of its row's road points 0, 1, 2, 6, 7, with the time of day and the sun's shadow on the road and
 * nothing of the tunnel's darkening or of the mountain's shade on the terrain beside it. TRACK_NODE_LIGHT_FULL without data. */
uint8_t track_node_light_object_node(const TrackNodeLight *light, uint32_t node, const double *xz);

/* port (lamp_pool_bright): the floor (0..256, 0 none) a street lamp's pool lifts a node to (0 for TRACK_NODE_LIGHT_NO_NODE); and the open night's gain (0..256) at a beam lift 0..256 with such a floor: what
 * track_node_light_at multiplies a row's byte by outside a tunnel, the dark's floor and the night lift in it (256 without a pool) */
int track_node_light_lamp_floor(const TrackNodeLight *light, uint32_t node);
int track_node_light_open_gain_floor(const TrackNodeLight *light, int lift, int lamp_floor);

/* a node that is not known (a polygon drawn by a pass that has none): no street lamp's floor is read for it, the open night's is used */
#define TRACK_NODE_LIGHT_NO_NODE 0xffffffffu

/* port (headlight_cone): the light of `count` points of a built road, each at its own ground place (world: 16.16 metres x y z; node and point: the node and the place in its row of each, as the build
 * keeps them), into out[]; the follow camera's relight. Only with a cone pool: without one (NULL pool or cone 0) out[] is left as it is. */
void track_node_light_relight_xz(const TrackNodeLight *light, const int32_t (*world)[3], const uint32_t *node, const uint8_t *point, int32_t count, uint8_t *out);

/* port (headlight_cone): the same for an object that stands at the ground place xz = { x, z } in metres (NULL: as track_node_light_node): the cone's light at its own place */
uint8_t track_node_light_node_xz(const TrackNodeLight *light, uint32_t node, const double *xz);

#endif
