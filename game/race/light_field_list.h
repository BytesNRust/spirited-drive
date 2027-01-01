/* port (the new light, phase 2 of its plan): the fixed point lights of a race as one list - the tunnels' lamps (where their textures hang, tunnel_lamps.h) and the track light file's `lamp` lines - each
 * with its strength, colour and reach, and the light they add at a point. Light engine 2 draws a race with it (light_field.h); engine 1 makes none.
 *
 * The one rule: a lamp adds to what is there the room left to full light times its own light, a channel at a time, so the order of the lamps does not matter and no sum passes full light. */
#ifndef TNFS_LIGHT_FIELD_LIST_H
#define TNFS_LIGHT_FIELD_LIST_H

#include "game/race/track_light_file.h"
#include "game/race/tunnel_lamps.h"

typedef struct {
    uint32_t node;            /* the road node it stands at, as the track's files number them */
    float x, z;               /* metres */
    float strength;           /* 1 is 100 percent; over 1 the middle of the pool is full further out */
    float colour[3];          /* 0..1 a channel */
    float reach;              /* metres: across the road, or all round */
    float along[2], reach_along;   /* reach_along > 0: the pool is an ellipse, that reach along the road (`along`, a unit vector) */
    uint16_t strip;           /* a `lamp` line's STRIP (bit k: row point k), 0 none */
    uint8_t tunnel;           /* 1 a tunnel's lamp */
    uint8_t inside;           /* 1 a `lamp ... inside` line: under the roof, as a tunnel's */
} LightFieldPoint;

typedef struct {
    LightFieldPoint *point;   /* by node (owned) */
    int count;
    uint32_t nodes;           /* of the track */
    int ring;                 /* 1: a circuit, the pools cross the start */
    int window;               /* how many nodes away a lamp is looked for */
} LightFieldList;

typedef struct {
    uint32_t nodes;
    int ring;
    const TrackNodeLightLamp *lines;   /* the `lamp` lines' lamps, placed (TrackNodeLight's `lamps` after track_node_light_lamps_place); its tunnel entries are passed over */
    int line_count;
    int line_reach_nodes;              /* the widest radius of them, in nodes (TrackNodeLight's lamp_reach_nodes) */
    const TunnelLamp *tunnel;          /* tunnel_lamps_find's */
    size_t tunnel_count;
    const TrackLightTweaks *file;      /* for its `tunnel_lamp` lines (strength percent, colour, reach); NULL none */
    float tunnel_strength;             /* what 100 percent of a tunnel's lamp is at this time of day */
} LightFieldSources;

/* 1 on success (an empty list is one); 0 with no memory, the list left empty */
int light_field_list_make(const LightFieldSources *sources, LightFieldList *list);
void light_field_list_free(LightFieldList *list);
/* the lamps' light at (x, z), a point of node `node`, added into `light` (0..1 a channel: what is there already). A lamp in the open air (`tunnel` 0) is taken `open` of the way (the point's sky share): into a tunnel it
 * comes by the mouth, not through the roof; a tunnel's own lamp and an `inside` one are taken whole. */
void light_field_list_add(const LightFieldList *list, uint32_t node, float x, float z, float open, float light[3]);

extern const float TUNNEL_AMBER[3];   /* the colour of a tunnel's lamps that the file gives none */

#endif
