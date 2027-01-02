/* The baked light of a track the CD has none for (light_synth.h). */
#include "game/race/light_synth.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* the road property of a covered road: the tunnel bit and not the one beside it (TR7 778..818, property 5, is an open truss bridge: the sky shows through) */
static int is_tunnel(uint8_t property) { return (property & (LIGHT_SYNTH_PROPERTY_TUNNEL | LIGHT_SYNTH_PROPERTY_OPEN)) == LIGHT_SYNTH_PROPERTY_TUNNEL; }

/* a hall: TR7's steelworks (the start straight, nodes 1011..1023 and 0..62, property 17): a roof over the road, lit by lamps */
static int is_hall(uint8_t property) { return (property & LIGHT_SYNTH_PROPERTY_HALL) != 0; }

/* `value` in `flags` for each node of a run of LIGHT_SYNTH_MIN_RUN or more nodes `in` holds for; `blocks` is the bits that start a run, so the scan of a ring
 * starts on a node outside any (no run is cut in two) */
static void mark_runs(const uint8_t *property, uint32_t count, int ring, int (*in)(uint8_t), uint8_t blocks, uint8_t value, uint8_t *flags)
{
    uint32_t first = 0;
    if (ring) {
        while (first < count && (property[first] & blocks)) first++;
        if (first == count) first = 0;
    }
    uint32_t run = 0;
    for (uint32_t k = 0; k <= count; k++) {
        const uint32_t i = (first + k) % count;
        if (k < count && in(property[i])) {
            run++;
            continue;
        }
        if (run >= LIGHT_SYNTH_MIN_RUN)
            for (uint32_t j = 0; j < run; j++) flags[(first + k - run + j) % count] = value;
        run = 0;
    }
}

static int is_rain_cover(uint8_t property)
{
    return (property & LIGHT_SYNTH_PROPERTY_TUNNEL) != 0 && ((property & LIGHT_SYNTH_PROPERTY_OPEN) == 0 || (property & 2) != 0);
}

void light_synth_rain_cover(const uint8_t *property, uint32_t count, int ring, uint8_t *flags)
{
    for (uint32_t i = 0; i < count; i++) flags[i] = 0;
    mark_runs(property, count, ring, is_rain_cover, LIGHT_SYNTH_PROPERTY_TUNNEL, 1, flags);
}

/* CL2's galleries (nodes 1144..1175 and 1464..1575, property 7): the tunnel bit with the open bit and the one beside it, a roof over the road with the sea open to one side. The CD's light darkens them as tunnels */
static int is_gallery(uint8_t property) { return (property & 7) == 7; }

void light_synth_tunnels_ex(const uint8_t *property, uint32_t count, int ring, int gallery, uint8_t *flags)
{
    for (uint32_t i = 0; i < count; i++) flags[i] = 0;
    mark_runs(property, count, ring, is_hall, LIGHT_SYNTH_PROPERTY_HALL, LIGHT_SYNTH_FLAG_HALL, flags);
    mark_runs(property, count, ring, is_tunnel, LIGHT_SYNTH_PROPERTY_TUNNEL, LIGHT_SYNTH_FLAG_TUNNEL, flags);
    if (gallery) mark_runs(property, count, ring, is_gallery, LIGHT_SYNTH_PROPERTY_TUNNEL, LIGHT_SYNTH_FLAG_TUNNEL, flags);
}

void light_synth_tunnels(const uint8_t *property, uint32_t count, int ring, uint8_t *flags)
{
    light_synth_tunnels_ex(property, count, ring, 0, flags);
}

int light_synth_gallery_track(const char *track)
{
    return track != NULL && strcasecmp(track, "CL2") == 0;
}

/* the distance from node i forward (ahead along the nodes) to the nearest flagged one, and back to it, up to `limit` (limit + 1 when none is that near) */
static uint32_t distance(const uint8_t *flags, uint32_t count, int ring, uint32_t i, uint32_t limit, int forward)
{
    for (uint32_t d = 0; d <= limit; d++) {
        if (ring) {
            if (flags[forward ? (i + d) % count : (i + count - d % count) % count] == LIGHT_SYNTH_FLAG_TUNNEL) return d;
        } else if (forward ? (i + d < count && flags[i + d] == LIGHT_SYNTH_FLAG_TUNNEL) : (i >= d && flags[i - d] == LIGHT_SYNTH_FLAG_TUNNEL)) {
            return d;
        }
    }
    return limit + 1;
}

/* the points beyond the wall foot at `d` nodes from the tunnel (d 1 is the node next to its first or last), the CD's CY1 values by day; 255 past the table */
static const uint8_t BEYOND_ENTRY[LIGHT_SYNTH_BEYOND_ENTRY + 1] = { 0, 0, 0, 11, 99, 150, 192, 225 };
static const uint8_t BEYOND_EXIT[LIGHT_SYNTH_BEYOND_EXIT + 1] = { 0, 0, 0, 12, 30, 125, 162, 190, 206, 230, 255 };

/* a smooth S, 0 at step 0 and 1 at step `steps` (smoothstep) */
static float smooth(uint32_t step, uint32_t steps)
{
    const float t = (float)step / (float)steps;
    return t * t * (3.0f - 2.0f * t);
}

/* `inside` where the tunnel is, 255 beyond LIGHT_SYNTH_FOOT_RAMP nodes of it, an S between */
static uint8_t door_value(int inside, uint32_t d)
{
    if (d >= LIGHT_SYNTH_FOOT_RAMP) return TRACK_NODE_LIGHT_FULL;
    return (uint8_t)(inside + (TRACK_NODE_LIGHT_FULL - inside) * smooth(d, LIGHT_SYNTH_FOOT_RAMP) + 0.5f);
}

void light_synth_rows(const uint8_t *flags, uint32_t count, int ring, int time, uint8_t *data)
{
    /* CY1 inside, by the time of the CD's files A, B, C: the road and the wall foot */
    static const int ROAD_INSIDE[4] = { 215, 255, 214, 255 }, FOOT_INSIDE[4] = { 196, 130, 106, 255 };   /* the night's: the tint darkens it */
    const int road_inside = ROAD_INSIDE[time >= 0 && time <= 3 ? time : LIGHT_SYNTH_DAY], foot_inside = FOOT_INSIDE[time >= 0 && time <= 3 ? time : LIGHT_SYNTH_DAY];
    static const int ROAD[] = { 0, 1, 6 }, FOOT[] = { 2, 7 }, BEYOND[] = { 3, 4, 5, 8, 9, 10 };
    for (uint32_t n = 0; n < count; n++) {
        uint8_t *row = data + (size_t)n * TRACK_NODE_LIGHT_POINTS;
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) row[p] = TRACK_NODE_LIGHT_FULL;
        const uint32_t ahead = distance(flags, count, ring, n, LIGHT_SYNTH_BEYOND_EXIT, 1), behind = distance(flags, count, ring, n, LIGHT_SYNTH_BEYOND_EXIT, 0);
        const uint32_t near = ahead < behind ? ahead : behind;   /* nodes to the tunnel, either way (0 inside) */
        int beyond = TRACK_NODE_LIGHT_FULL, road = TRACK_NODE_LIGHT_FULL, foot = TRACK_NODE_LIGHT_FULL;
        if (near == 0) {
            beyond = 0, road = road_inside, foot = foot_inside;
        } else {
            if (ahead <= LIGHT_SYNTH_BEYOND_ENTRY && BEYOND_ENTRY[ahead] < beyond) beyond = BEYOND_ENTRY[ahead];   /* the entry: the tunnel is ahead */
            if (behind <= LIGHT_SYNTH_BEYOND_EXIT && BEYOND_EXIT[behind] < beyond) beyond = BEYOND_EXIT[behind];   /* the exit: it is behind */
            const int r = door_value(road_inside, near), f = door_value(foot_inside, near);
            road = r, foot = f;
        }
        for (size_t k = 0; k < sizeof ROAD / sizeof *ROAD; k++) row[ROAD[k]] = (uint8_t)road;
        for (size_t k = 0; k < sizeof FOOT / sizeof *FOOT; k++) row[FOOT[k]] = (uint8_t)foot;
        for (size_t k = 0; k < sizeof BEYOND / sizeof *BEYOND; k++) row[BEYOND[k]] = (uint8_t)beyond;
        if (flags[n] == LIGHT_SYNTH_FLAG_HALL) row[LIGHT_SYNTH_HALL_POINT] = LIGHT_SYNTH_HALL_MARK;   /* the world's light unchanged (254 of 255), the car's alternation marked */
    }
}

int light_synth_ex(const Tri *tri, int time, int gallery, TrackNodeLight *out)
{
    const uint32_t count = tri->node_count;
    if (count < 2) return 0;
    uint8_t *property = malloc(count), *flags = malloc(count), *data = malloc((size_t)count * TRACK_NODE_LIGHT_POINTS);
    int any = 0;
    if (property != NULL && flags != NULL && data != NULL) {
        for (uint32_t i = 0; i < count; i++) {
            TriNode node;
            property[i] = tri_node(tri, i, &node) == TRI_OK ? node.property : 0;
        }
        light_synth_tunnels_ex(property, count, tri_is_circuit(tri), gallery, flags);
        for (uint32_t i = 0; i < count; i++) any |= flags[i] != 0;
        if (any) {
            light_synth_rows(flags, count, tri_is_circuit(tri), time, data);
            out->data = data;
            out->nodes = count;
            out->scripted = 0;
            out->reversed = 0;
            out->tunnel = flags;   /* the road's tunnel nodes go with it (made_tunnels) */
            flags = NULL;
            data = NULL;
        }
    }
    free(property), free(flags), free(data);
    return any;
}

int light_synth(const Tri *tri, int time, TrackNodeLight *out)
{
    return light_synth_ex(tri, time, 0, out);
}

int light_synth_city_track(const char *track)
{
    if (track == NULL) return 0;
    if (strcasecmp(track, "CY1") == 0) return 1;
    if (strcasecmp(track, "CY2") == 0 || strcasecmp(track, "CY3") == 0) return 2;
    return strcasecmp(track, "TR3") == 0 ? 3 : 0;
}

int light_synth_mine(const char *track)
{
    return track != NULL && strcasecmp(track, "TR6") == 0;
}

int light_synth_track(const char *track)
{
    return track != NULL && (strcasecmp(track, "TR6") == 0 || strcasecmp(track, "TR7") == 0);
}

int light_synth_hall(const char *track, uint32_t *from, uint32_t *to)
{
    if (track == NULL || strcasecmp(track, "TR7") != 0) return 0;
    if (from != NULL) *from = 471;
    if (to != NULL) *to = 570;
    return 1;
}

/* CY1's lamp context through the exe's table (psx_lgs.h): 128,115,96 under a lamp (even nodes), 60,60,60 between (odd) */
static const float LAMP_LIT[3] = { 96.0f / 160, 89.0f / 160, 80.0f / 160 };
static const float LAMP_DIM[3] = { 62.0f / 160, 62.0f / 160, 62.0f / 160 };
/* the steelworks hall's, warm orange like TR3's tunnel contexts (150,96,32 over the full 160): lit under a lamp, dimmer between */
static const float HALL_LIT[3] = { 150.0f / 160, 96.0f / 160, 32.0f / 160 };
static const float HALL_DIM[3] = { 96.0f / 160, 62.0f / 160, 21.0f / 160 };

/* the factors of a tunnel's lamp alternation at `node`: a hall's, else CY1's day context (a light with a look has the zone's own: car_tunnel_look) */
static const float *lamp_factors(uint32_t node, int hall)
{
    const int odd = (node & 1u) != 0;
    if (hall) return odd ? HALL_DIM : HALL_LIT;
    return odd ? LAMP_DIM : LAMP_LIT;
}

void light_synth_car(const TrackNodeLight *light, uint32_t node, float out[3])
{
    const int beyond = light == NULL || light->data == NULL ? TRACK_NODE_LIGHT_FULL : track_node_light_byte(light, node, LIGHT_SYNTH_HALL_POINT);
    /* a hall: the made light's flag (the terrain's light, lower than the mark, replaces the mark in the row's byte), or the mark itself in a light that is the synth's alone */
    const uint32_t at = light != NULL ? track_node_light_old_node(light, node) : node;   /* the file's arrays are of its own direction (a reversed track) */
    const int hall = light != NULL && ((light->hall != NULL && at < light->nodes && light->hall[at] != 0) || beyond == LIGHT_SYNTH_HALL_MARK);
    const float dark = hall ? 1.0f : 1.0f - (float)beyond / (float)TRACK_NODE_LIGHT_FULL;   /* how far the points beyond the foot have gone: 0 open, 1 in the tunnel */
    const float *lamp = lamp_factors(node, hall);
    for (int k = 0; k < 3; k++) out[k] = 1.0f - (1.0f - lamp[k]) * dark;
}

/* port (open tunnel): a car in a file's tunnel is lit as the world draws the road under it: the row under it (the lane, in the viewer) x the look, with the look's part of the way over a gradient step, no ramp of its own
 * outside the mouth and no lift. The look's percent is of full light, so the ratio is it over the time's mean tint (the car is then shaded by that tint again). The lamps' alternation stays in a lit tunnel. */
static void car_open_tunnel(const TrackNodeLight *light, uint32_t at, uint32_t node, int match, float mean, float out[3]);

/* port (open tunnel): how lit the car is on the nearest outer step of the mouth `at` is a step of (the gradient's look-3 nodes on the open road, up to 8 away): its own ratio times the row's light at the
 * centre of the road, the number the car shows there. False when the mouth has no outer step (the steps then start from the open road's light, as before). */
static int outer_car_level(const TrackNodeLight *light, uint32_t at, int match, float mean, float level[3], uint32_t *outer)
{
    enum { REACH = 8 };
    for (uint32_t d = 1; d <= REACH && d < light->nodes; d++) {
        const uint32_t ring[2] = { (at + d) % light->nodes, (at + light->nodes - d % light->nodes) % light->nodes };
        for (int side = 0; side < 2; side++) {
            const uint32_t n = ring[side];
            const int id = light->tone_id[n];
            if (light->tunnel[n] != 0 || id <= 0 || id > light->tone_count || light->tone[id - 1].look != 3) continue;
            const uint32_t seen = track_node_light_old_node(light, n);   /* the node as the run counts it: the row's lane is asked there */
            car_open_tunnel(light, n, seen, match, mean, level);
            const float lane = light->car_row ? track_node_light_lane(light, seen, 0.0, 1.0, 1.0) : 1.0f;
            for (int k = 0; k < 3; k++) level[k] *= lane;
            *outer = seen;
            return 1;
        }
    }
    return 0;
}

/* port (tunnel hue): how much of the time's hue is taken back at node `n`: all inside a tunnel, a mouth's step by its blend */
static float hue_weight(const TrackNodeLight *light, uint32_t n)
{
    const int id = light->tone_id != NULL ? light->tone_id[n] : 0;
    if (id > 0 && id <= light->tone_count && (light->tone[id - 1].look == 2 || light->tone[id - 1].look == 3)) return (float)light->tone[id - 1].blend / 100.0f;
    return light->tunnel[n] != 0 ? 1.0f : 0.0f;
}

static void car_open_tunnel(const TrackNodeLight *light, uint32_t at, uint32_t node, int match, float mean, float out[3])
{
    const uint32_t n = at % light->nodes;
    const int id = light->tone_id != NULL ? light->tone_id[n] : 0;
    const int step = id > 0 && id <= light->tone_count && (light->tone[id - 1].look == 2 || light->tone[id - 1].look == 3);
    const int in_tunnel = light->tunnel[n] != 0;
    if (!in_tunnel && !step) return;
    double percent;
    float cast[3];
    if (!track_node_light_zone_look_blend(light, n, mean, &percent, cast)) return;
    /* port (car in a tunnel): the car's own share of the zone's Light (LIGHT_SYNTH_CAR_LOOK_PER_128), a mouth's step by its blend */
    const float share = (float)LIGHT_SYNTH_CAR_LOOK_PER_128 / 128.0f;
    double zone_percent;
    float zone_cast[3];
    if (track_node_light_zone_look_at(light, n, &zone_percent, zone_cast)) percent += zone_percent * (share - 1.0f) * (step ? (float)light->tone[id - 1].blend / 100.0f : 1.0f);
    track_node_light_hue_back(hue_weight(light, n), cast);
    float gap = 1.0f;
    if (in_tunnel) {
        const float lamp_gap = (float)LIGHT_SYNTH_LAMP_GAP_PERCENT / 100.0f, smooth = (float)LIGHT_SYNTH_LAMP_GAP_SMOOTH_PERCENT / 100.0f;
        const int unlit = light->lamps_off != NULL && light->lamps_off[n];
        const float alternation = unlit ? 1.0f : (match >= 1 && light->tunnel_lamp_n > 0) ? smooth : (node & 1u) ? (match >= 1 ? smooth : lamp_gap) : 1.0f;
        const float lamps = light->lamp_pct != NULL && light->lamp_pct[n] >= 1 && light->lamp_pct[n] < LIGHT_SYNTH_CAR_LAMPS_FULL_PERCENT ? (float)light->lamp_pct[n] / (float)LIGHT_SYNTH_CAR_LAMPS_FULL_PERCENT : 1.0f;
        gap = 1.0f + (alternation - 1.0f) * lamps;
    }
    const float tint = mean > 0.05f ? mean : 1.0f;
    for (int k = 0; k < 3; k++) out[k] = (float)(percent / 100.0) * cast[k] / tint * gap;
    /* the inner steps of a mouth start from the car's level on the last outer step (its row darkened by the share and the tunnel road's ratio), not from the open road's full light: the car
     * went 0.49 -> 0.81 -> 0.24 on AL1 going in (our dip at the mouth). The road and the walls are not changed: they carry the same ratio on both sides. */
    if (id > 0 && id <= light->tone_count && light->tone[id - 1].look == 2) {
        float outer[3];
        uint32_t outer_node;
        double look_percent;
        float look_cast[3];
        if (outer_car_level(light, n, match, mean, outer, &outer_node) && track_node_light_zone_look_at(light, n, &look_percent, look_cast)) {
            track_node_light_hue_back(hue_weight(light, n), look_cast);
            const float level = (outer[0] + outer[1] + outer[2]) / 3.0f, f = (float)light->tone[id - 1].blend / 100.0f;
            const float open = (mean > 0.0f ? mean * 100.0f : 100.0f) * (level < 1.0f ? level : 1.0f);   /* the blend's start: the outer step's level, not the open road's */
            const float shown = open + ((float)look_percent * share - open) * f;
            if (shown < (float)percent)
                for (int k = 0; k < 3; k++) out[k] = shown / 100.0f * cast[k] / tint * gap;
        }
    }
}

/* a car's ratio in a light that has a look: in a tunnel the zone's light x colour (above full light too: the excess comes in inside the tunnel, as it does in the world), the lamps' gap between two lamps, ramping in over LIGHT_SYNTH_LOOK_RAMP nodes outside a mouth */
static void car_tunnel_look(const TrackNodeLight *light, uint32_t node, int match, float mean, float out[3])
{
    const uint32_t at = track_node_light_old_node(light, node);   /* the file's node: the arrays are of its direction */
    for (int k = 0; k < 3; k++) out[k] = 1.0f;
    if (light->tunnel == NULL || light->nodes == 0) return;
    if (light->open_tunnel) {
        car_open_tunnel(light, at, node, match, mean, out);
        return;
    }
    for (uint32_t d = 0; d < LIGHT_SYNTH_LOOK_RAMP; d++) {   /* the nearest tunnel node, either way along the ring */
        const uint32_t ahead = (at + d) % light->nodes, behind = (at + light->nodes - d % light->nodes) % light->nodes;
        const uint32_t zone = light->tunnel[ahead] ? ahead : light->tunnel[behind] ? behind : light->nodes;
        if (zone == light->nodes) continue;
        double percent;
        float cast[3];
        track_node_light_zone_look_blend(light, zone, mean, &percent, cast);   /* a gradient step's light, as the world's tables take it */
        track_node_light_hue_back(hue_weight(light, zone), cast);
        const float lamp_gap = (float)LIGHT_SYNTH_LAMP_GAP_PERCENT / 100.0f;
        const float dark = 1.0f - (float)d / (float)LIGHT_SYNTH_LOOK_RAMP;
        const int unlit = light->lamps_off != NULL && light->lamps_off[zone];   /* the zone's lamps are at 0 %: the car does not alternate */
        const float alternation = unlit ? 1.0f : (match >= 1 && light->tunnel_lamp_n > 0) ? (float)LIGHT_SYNTH_LAMP_GAP_SMOOTH_PERCENT / 100.0f : (node & 1u) ? (match >= 1 ? (float)LIGHT_SYNTH_LAMP_GAP_SMOOTH_PERCENT / 100.0f : lamp_gap) : 1.0f;   /* port (tunnel_lamps): with the track's real lamps in the light the level is the between-lamps one everywhere and their pools lift it (track_node_light_lamp_car). port (car_tunnel_match): the alternation kept, soft: 1.0 under a lamp, the smoothed gap (75%) between two */
        const float between = match >= 1 ? (float)LIGHT_SYNTH_LAMP_GAP_SMOOTH_PERCENT / 100.0f : lamp_gap;
        const int constant = unlit || (match >= 1 && light->tunnel_lamp_n > 0);   /* no parity in it: the same on every node */
        const float gap = d == 0 || constant ? alternation : (1.0f + between) / 2.0f;   /* the lamps' pattern (light under a lamp, shade between) is inside [A,B] only: outside, in the ramp, the car takes its mean, never the node's own, or it flickers before the mouth */
        const float gap_lamps = light->lamp_pct != NULL && light->lamp_pct[zone] >= 1 && light->lamp_pct[zone] < 100 ? (float)light->lamp_pct[zone] / 100.0f : 1.0f;   /* lamps under 100 %: the alternation between two lamps fades with them, so 1 % is as 0 % (no alternation) */
        const float road = track_node_light_road_light(light, node);   /* the look is a table's gain; how lit the place is comes from its rows: the car never has more than the road around it */
        const float cap = (float)TRACK_NODE_LIGHT_TUNNEL_ROAD / (float)TRACK_NODE_LIGHT_FULL;
        const int in_tunnel = light->tunnel[at % light->nodes] != 0;   /* only a tunnel's own darkness is "inside": the shade of the open road on the ramp is not, it must not lift the car above that road */
        const float inside = !in_tunnel || road >= 1.0f ? 0.0f : road <= cap ? 1.0f : (1.0f - road) / (1.0f - cap);   /* how far in the road's own darkening says the car is: the open road 0, a tunnel's 1 */
        /* port (car_tunnel_match): the world's tunnel tables take the look over the night's tint (track_node_light_tunnel_look), so the car takes the same gain; its share of the light is full light's (1.0), as
         * far in as the road's own darkening says: the car reads as lit as it does outside, brighter than the walls' half light (our pick B, 2026-11-09) */
        const float gain = match >= 1 && mean > 0.05f ? 1.0f + (1.0f / mean - 1.0f) * inside : 1.0f;   /* in step with the road's darkening: no brighter than the open road outside the mouth */
        const float lifted = road * (1.0f + ((float)TRACK_NODE_LIGHT_FULL / (float)TRACK_NODE_LIGHT_TUNNEL_ROAD - 1.0f) * inside);
        const float share = !in_tunnel ? 1.0f : match >= 1 ? (lifted > 1.0f ? 1.0f : lifted) : road;   /* the lift stops at full light: a mouth node the rows leave lit (road 0.78) would take 1.18 and be brighter than the open road before it and the tunnel after it */
        for (int k = 0; k < 3; k++) {
            const float look = (float)(percent / 100.0) * cast[k];
            const float full = look > 1.0f ? 1.0f : look, excess = look > 1.0f ? look - 1.0f : 0.0f;   /* above full light the world is brighter by the excess: the car takes it as the road's darkening comes in */
            const float lit = (full + excess * inside) * share * (1.0f + (gap - 1.0f) * gap_lamps) * gain;
            out[k] = 1.0f - (1.0f - lit) * dark;
        }
        return;
    }
}

void light_synth_car_tunnel_match(const TrackNodeLight *light, uint32_t node, int match, float mean, float out[3])
{
    const uint32_t at = light != NULL ? track_node_light_old_node(light, node) : node;   /* the file's arrays are of its own direction (a reversed track): asked at the file's node */
    if (light != NULL && !light->car_row && light->car_dim != NULL && light->nodes > 0 && light->car_dim[at % light->nodes]) {   /* port (parking_dark): the darkest tone of the lamp alternation (the exit tunnel's dim, which is right), whichever node */
        for (int k = 0; k < 3; k++) out[k] = LAMP_DIM[k];
        return;
    }
    if (light == NULL || light->tunnel == NULL || light->nodes == 0) {
        light_synth_car(light, node, out);
        return;
    }
    const int hall = light->hall != NULL && at < light->nodes && light->hall[at] != 0;
    if (light->look_set && !hall) {
        car_tunnel_look(light, node, match, mean, out);
        return;
    }
    float dark = hall ? 1.0f : 0.0f;
    for (uint32_t d = 0; !hall && d < LIGHT_SYNTH_CAR_RAMP; d++) {   /* the nearest flagged node, either way along the ring */
        if (light->tunnel[(at + d) % light->nodes] || light->tunnel[(at + light->nodes - d % light->nodes) % light->nodes]) {
            dark = 1.0f - (float)d / (float)LIGHT_SYNTH_CAR_RAMP;
            break;
        }
    }
    const float *lamp = lamp_factors(node, hall);
    for (int k = 0; k < 3; k++) out[k] = 1.0f - (1.0f - lamp[k]) * dark;
}

void light_synth_car_tunnel(const TrackNodeLight *light, uint32_t node, float out[3]) { light_synth_car_tunnel_match(light, node, 0, 1.0f, out); }

void light_synth_made_tunnels(TrackNodeLight *made, TrackNodeLight *tunnels, uint32_t hall_from, uint32_t hall_to)
{
    if (made == NULL || tunnels == NULL || tunnels->tunnel == NULL || tunnels->data == NULL || tunnels->nodes != made->nodes) return;
    for (uint32_t n = 0; n < made->nodes; n++) {
        const int hall = (made->hall != NULL && made->hall[n] != 0) || (n >= hall_from && n <= hall_to);
        if (hall) tunnels->tunnel[n] = 0;
        else if (tunnels->tunnel[n]) memcpy(made->data + (size_t)n * TRACK_NODE_LIGHT_POINTS, tunnels->data + (size_t)n * TRACK_NODE_LIGHT_POINTS, TRACK_NODE_LIGHT_POINTS);
    }
    made->tunnel = tunnels->tunnel;
    tunnels->tunnel = NULL;
}

int light_synth_warm_look(int kind, int dark, float cast[3], int *percent)
{
    typedef struct { float cast[3]; int percent; } Look;
    /* CY1 at night is orange (green over red 0.42, blue over red 0.20); CY2 and CY3 at night are dim and yellow; by day all are yellower; TR3's are its own */
    static const Look LOOK[3][2] = {
        { { { 1.0f, 0.68f, 0.28f }, 115 }, { { 1.0f, 0.35f, 0.05f }, 174 } },
        { { { 1.0f, 0.68f, 0.28f }, 115 }, { { 1.0f, 0.68f, 0.28f }, 90 } },
        { { { 1.0f, 0.62f, 0.12f }, 125 }, { { 1.0f, 0.42f, 0.08f }, 100 } },
    };
    if (kind < 1 || kind > 3 || cast == NULL || percent == NULL) return 0;
    const Look *look = &LOOK[kind - 1][dark != 0];
    memcpy(cast, look->cast, sizeof look->cast);
    *percent = look->percent;
    return 1;
}

float light_synth_car_gain(const TrackNodeLight *light, uint32_t node, int match, float mean, float (*gain_at)(uint32_t node))
{
    const float own = gain_at(node);
    if (light == NULL || !light->open_tunnel || light->tone_id == NULL || light->nodes == 0) return own;
    const uint32_t n = track_node_light_old_node(light, node) % light->nodes;
    const int id = light->tone_id[n];
    if (id <= 0 || id > light->tone_count || light->tone[id - 1].look != 2) return own;
    float outer[3], cast[3];
    uint32_t outer_node;
    double percent;
    if (!outer_car_level(light, n, match, mean, outer, &outer_node) || !track_node_light_zone_look_at(light, n, &percent, cast)) return own;
    /* the step's light is the outer level x (1 - f) + the tunnel's x f (car_open_tunnel): each part takes the gain of its own end */
    const float level = (outer[0] + outer[1] + outer[2]) / 3.0f, f = (float)light->tone[id - 1].blend / 100.0f;
    const float from = (level < 1.0f ? level : 1.0f) * (1.0f - f);
    const float to = (float)(percent / 100.0) * (float)LIGHT_SYNTH_CAR_LOOK_PER_128 / 128.0f / (mean > 0.05f ? mean : 1.0f) * f;
    return from + to > 0.0f ? (from * gain_at(outer_node) + to * own) / (from + to) : own;
}
