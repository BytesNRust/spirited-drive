#include "game/race/terrain_light.h"

#include "game/race/track_geometry.h"

#include <math.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

uint8_t terrain_light_level(float v)
{
    if (!(v > 0.0f)) return 0;
    if (v >= 1.0f) return TRACK_NODE_LIGHT_FULL;
    return (uint8_t)(lroundf(v * 255.0f));
}

enum {
    SKY_SECTORS = 16,       /* azimuths round a point: the highest terrain in each is its horizon */
    SKY_WINDOW = 20,        /* nodes either side whose points can shade it */
    SKY_REACH = 80,         /* units: what is further does not shade (the hills are the sky's) */
    SUN_WINDOW = 64         /* nodes either side whose points can shade a point from the sun (the sun's reach is longer) */
};

static const float SUN_BEAM_COS = 0.98f;    /* the terrain within about 11 degrees of the sun's azimuth can shade it */
static const float NIGHT_AMBIENT = 0.25f;   /* the terrain's light at night under an open sky */
static const float LAMP_POOL = 0.6f;        /* a lamp's added light under it, fading to the edge of its reach */

/* The day's light, dawn, day and dusk, as the PS1 CD's: plain Lambert shading, light = c + k_ny * ny + k_nx * nx of the surface's upward normal (nx, ny), with no sky, no cast shadows and no
 * darkening by distance or height. The sun is fixed along the track's x axis: at -x at dawn, +x at dusk, overhead by day. The constants are the mean of the per-track fits (tools/
 * psx_light_fit.c, the points 2-4 and 7-9, 13 CD tracks) of the tracks that fit well (the day's with the same +.04 as dawn and dusk: flat ground is level 15, 255, and slopes keep the fit's .96; R2 .9 and over: CY1, CY3, CL1, CL3, AL1, AL2, TR1, TR2; CY2, CL2, AL3 and TR3/TR4 are the CD's
 * hand work and stay out). {c, k_ny, k_nx} by time. */
static const float LAMBERT[3][3] = { { 0.04f, 0.76f, -0.41f }, { 0.0f, 0.96f, 0.0f }, { 0.04f, 0.76f, 0.41f } };   /* dawn, day, dusk */
/* The outer points (5 and 10, the far verges, walls and hills) are not their normal's: their fits swing from track to track (R2 under .5, the sky's coefficient changing sign), so they are the
 * CD's mean at each time (dawn, day, dusk; point 5 then 10). */
static const float OUTER[3][2] = { { 0.680f, 0.562f }, { 0.637f, 0.651f }, { 0.558f, 0.686f } };

static int is_road_point(int p) { return p == 0 || p == 1 || p == 6; }


typedef struct {
    float sky;        /* the share of the dome seen, 0..1 */
    float sun_tan;    /* the tangent of the highest terrain in the sun's direction (0 when none rises) */
} Horizon;

/* What a point sees round it: for each of SKY_SECTORS azimuths the highest elevation of the terrain points near it, and over that horizon the cosine-weighted
 * share of the dome left, 1 / (1 + tan^2) (a flat horizon sees all of it, a wall straight up none), averaged over the sectors; and the horizon toward the sun. */
static Horizon horizon_of(const LightPos *pts, uint32_t count, int ring, uint32_t node, int point, const TerrainLightSun *sun)
{
    const LightPos *at = &pts[node * TRACK_NODE_LIGHT_POINTS + (uint32_t)point];
    float tan_max[SKY_SECTORS] = { 0 };
    Horizon h = { 0, 0 };
    const float sun_x = cosf(sun->azimuth), sun_z = sinf(sun->azimuth);
    for (int d = -SKY_WINDOW; d <= SKY_WINDOW; d++) {
        int64_t other = (int64_t)node + d;
        if (ring) other = ((other % count) + count) % count;
        else if (other < 0 || other >= count) continue;
        const LightPos *row = &pts[(uint32_t)other * TRACK_NODE_LIGHT_POINTS];
        for (int q = 0; q < TRACK_NODE_LIGHT_POINTS; q++) {
            const float dx = row[q].x - at->x, dz = row[q].z - at->z, dy = row[q].y - at->y;
            if (!(dy > 0.0f)) continue;   /* only terrain that rises raises the horizon (its tangent starts at 0) */
            const float run2 = dx * dx + dz * dz;
            if (run2 < 0.25f || run2 > (float)(SKY_REACH * SKY_REACH)) continue;
            const float run = sqrtf(run2);
            const float t = dy / run;
            /* port (the same light on every system): the angle in double, then rounded; atan2f's last bit differs between C libraries, and on a sector's edge that moved a point to the next sector */
            const int sector = (int)(((float)atan2((double)dz, (double)dx) + 3.14159265f) * (float)SKY_SECTORS / 6.28318531f) % SKY_SECTORS;
            if (t > tan_max[sector]) tan_max[sector] = t;
            if ((dx * sun_x + dz * sun_z) / run > SUN_BEAM_COS && t > h.sun_tan) h.sun_tan = t;
        }
    }
    for (int i = 0; i < SKY_SECTORS; i++) h.sky += 1.0f / (1.0f + tan_max[i] * tan_max[i]);
    h.sky /= (float)SKY_SECTORS;
    return h;
}

static LightPos sub(LightPos a, LightPos b) { return (LightPos){ a.x - b.x, a.y - b.y, a.z - b.z }; }

/* The surface's upward normal at a point: along the road (the node after minus the one before) crossed with across it (the chain's neighbours, the centre's
 * two chains' first points). Straight up when the points do not span a surface. */
static LightPos normal_of(const LightPos *pts, uint32_t count, int ring, uint32_t node, int point)
{
    const uint32_t before = node > 0 ? node - 1 : (ring ? count - 1 : 0), after = node + 1 < count ? node + 1 : (ring ? 0 : count - 1);
    const LightPos *row = &pts[node * TRACK_NODE_LIGHT_POINTS];
    const LightPos along = sub(pts[after * TRACK_NODE_LIGHT_POINTS + (uint32_t)point], pts[before * TRACK_NODE_LIGHT_POINTS + (uint32_t)point]);
    LightPos across;
    if (point == 0) across = sub(row[1], row[6]);
    else {
        const int chain_start = point <= 5 ? 1 : 6, first = chain_start, last = chain_start + 4;
        const int prev = point == first ? 0 : point - 1, next = point == last ? point : point + 1;
        across = sub(row[next], row[prev]);
        if (point > 5) across = (LightPos){ -across.x, -across.y, -across.z };   /* the left chain runs the other way: the same side of the road as the right's */
    }
    LightPos n = { along.y * across.z - along.z * across.y, along.z * across.x - along.x * across.z, along.x * across.y - along.y * across.x };
    const float len = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len < 1e-4f) return (LightPos){ 0, 1, 0 };
    if (n.y < 0) n = (LightPos){ -n.x, -n.y, -n.z };
    return (LightPos){ n.x / len, n.y / len, n.z / len };
}

int terrain_light_floor_standing(const LightPos *pts, uint32_t count, int ring, uint8_t *data)
{
    const uint8_t floor = terrain_light_level(0.75f);
    int raised = 0;
    for (uint32_t n = 0; n < count; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            uint8_t *const at = &data[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p];
            if (is_road_point(p) || *at >= floor || normal_of(pts, count, ring, n, p).y >= 0.5f) continue;   /* over 60 degrees from flat */
            *at = floor, raised++;
        }
    return raised;
}

float terrain_light_lambert(int time, float nx, float ny)
{
    return time < LIGHT_SYNTH_DAWN || time > LIGHT_SYNTH_DUSK ? 0.0f : LAMBERT[time][0] + LAMBERT[time][1] * ny + LAMBERT[time][2] * nx;
}

void terrain_light_features(const LightPos *pts, uint32_t count, int ring, uint32_t node, int point, TerrainLightFeatures *out)
{
    TerrainLightSun sun;
    terrain_light_sun_default(LIGHT_SYNTH_DAY, &sun);
    const Horizon h = horizon_of(pts, count, ring, node, point, &sun);
    const LightPos n = normal_of(pts, count, ring, node, point);
    const LightPos *at = &pts[node * TRACK_NODE_LIGHT_POINTS + (uint32_t)point], *centre = &pts[node * TRACK_NODE_LIGHT_POINTS];
    const float dx = at->x - centre->x, dz = at->z - centre->z;
    *out = (TerrainLightFeatures){ h.sky, h.sun_tan, n.x, n.y, n.z, at->y - centre->y, sqrtf(dx * dx + dz * dz) };
}

void terrain_light_sun_default(int time, TerrainLightSun *out)
{
    if (out == NULL) return;
    out->azimuth = 0.0f;
    out->elevation = time == LIGHT_SYNTH_DAY ? 0.87f : time == LIGHT_SYNTH_DAWN ? 0.26f : 0.21f;   /* about 50, 15 and 12 degrees */
    out->shadow = 1.0f;
    out->reach = 0.0f;
}

void terrain_light_sun_shadowed(int time, TerrainLightSun *out)
{
    if (out == NULL) return;
    terrain_light_sun_default(time, out);
    out->azimuth = time == LIGHT_SYNTH_DAWN ? 1.57079633f : time == LIGHT_SYNTH_DUSK ? 4.71238898f : time == LIGHT_SYNTH_DAY ? 3.14159265f : 0.0f;   /* the shadow's side without a file's `sun` line: dawn and dusk on opposite sides (90 and 270 degrees), the day's between (180) */
    if (time == LIGHT_SYNTH_NIGHT) return;   /* the moon casts no shadow */
    out->shadow = TERRAIN_LIGHT_SUN_SHADOW;
    out->reach = (float)TERRAIN_LIGHT_SUN_REACH;
}

void terrain_light_smooth(float *light, uint32_t count, int ring)
{
    if (light == NULL || count < 2) return;
    float *copy = malloc((size_t)count * TRACK_NODE_LIGHT_POINTS * sizeof *copy);
    if (copy == NULL) return;
    memcpy(copy, light, (size_t)count * TRACK_NODE_LIGHT_POINTS * sizeof *copy);
    for (uint32_t n = 0; n < count; n++) {   /* along the road */
        const uint32_t before = n > 0 ? n - 1 : (ring ? count - 1 : n), after = n + 1 < count ? n + 1 : (ring ? 0 : n);
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++)
            if (!is_road_point(p))
                light[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] = 0.25f * copy[before * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] + 0.5f * copy[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] +
                                                            0.25f * copy[after * TRACK_NODE_LIGHT_POINTS + (uint32_t)p];
    }
    memcpy(copy, light, (size_t)count * TRACK_NODE_LIGHT_POINTS * sizeof *copy);
    for (uint32_t n = 0; n < count; n++)     /* along each chain: points 2..5 and 7..10 */
        for (int first = 2; first <= 7; first += 5)
            for (int p = first; p < first + 4; p++) {
                const float *row = &copy[n * TRACK_NODE_LIGHT_POINTS];
                const float inner = p > first ? row[p - 1] : row[p], outer = p < first + 3 ? row[p + 1] : row[p];
                light[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] = 0.25f * inner + 0.5f * row[p] + 0.25f * outer;
            }
    free(copy);
}

void terrain_light_add_lamp(uint8_t *data, uint32_t count, int ring, uint32_t lamp_node, int radius, int percent)
{
    if (data == NULL || count < 2 || radius < 1 || percent < 1 || (!ring && lamp_node >= count)) return;
    const int64_t lamp = (int64_t)(lamp_node % count);
    for (int d = -radius; d <= radius; d++) {
        int64_t node = lamp + d;
        if (ring) node = ((node % count) + count) % count;
        else if (node < 0 || node >= count) continue;
        const float r = (float)d / (float)(radius + 1), add = LAMP_POOL * ((float)percent / 100.0f) * (1.0f - r * r);
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            if (is_road_point(p)) continue;
            uint8_t *at = &data[(uint32_t)node * TRACK_NODE_LIGHT_POINTS + (uint32_t)p];
            *at = terrain_light_level((float)*at / (float)TRACK_NODE_LIGHT_FULL + add);
        }
    }
}

void terrain_light_add_lamps(uint8_t *data, uint32_t count, int ring, const uint32_t *lamp_nodes, int n)
{
    if (data == NULL || lamp_nodes == NULL || count < 2) return;
    for (int i = 0; i < n; i++) terrain_light_add_lamp(data, count, ring, lamp_nodes[i], TERRAIN_LIGHT_LAMP_REACH, 100);
}

int terrain_light_lamp_class_at(int distance, int radius, int percent)
{
    if (radius < 1 || percent < 1) return 0;
    const float r = (float)distance / (float)(radius + 1), w = ((float)percent / 100.0f) * (1.0f - r * r);
    return w >= 0.9f ? 4 : w >= 0.7f ? 3 : w >= 0.45f ? 2 : w >= 0.2f ? 1 : 0;
}

void terrain_light_lamp_classes(uint8_t *out, uint32_t count, int ring, const uint32_t *lamp_nodes, int n)
{
    if (out == NULL || count < 2) return;
    memset(out, 0, count);
    for (int i = 0; lamp_nodes != NULL && i < n; i++) {
        if (!ring && lamp_nodes[i] >= count) continue;
        const int64_t lamp = (int64_t)(lamp_nodes[i] % count);
        for (int d = -TERRAIN_LIGHT_LAMP_REACH; d <= TERRAIN_LIGHT_LAMP_REACH; d++) {
            int64_t node = lamp + d;
            if (ring) node = ((node % count) + count) % count;
            else if (node < 0 || node >= count) continue;
            const uint8_t c = (uint8_t)terrain_light_lamp_class_at(d, TERRAIN_LIGHT_LAMP_REACH, 100);
            if (c > out[node]) out[node] = c;
        }
    }
}

/* port: sun_horizon is most of a Restomod day start's track light (every road and terrain point looks at the 11 points of 129 nodes): a sanitizer build
 * checks each of its loads, about 1.2 s a start. Its reads stay inside pts: `other` is a node below count (the ring's modulo, or the bounds' skip). */
#if defined(__clang__) || defined(__GNUC__)
#define SUN_UNCHECKED __attribute__((no_sanitize("address", "undefined")))
#else
#define SUN_UNCHECKED
#endif

/* The tangent of the highest terrain within `sun->reach` units of the point in the sun's direction (0 when none rises): the same beam as horizon_of's, a longer reach and a window of nodes to match */
SUN_UNCHECKED static float sun_horizon(const LightPos *pts, uint32_t count, int ring, uint32_t node, int point, const TerrainLightSun *sun)
{
    const LightPos *at = &pts[node * TRACK_NODE_LIGHT_POINTS + (uint32_t)point];
    const float sun_x = cosf(sun->azimuth), sun_z = sinf(sun->azimuth), reach2 = sun->reach * sun->reach;
    float best = 0.0f;
    for (int d = -SUN_WINDOW; d <= SUN_WINDOW; d++) {
        int64_t other = (int64_t)node + d;
        if (ring) other = ((other % count) + count) % count;
        else if (other < 0 || other >= count) continue;
        const LightPos *row = &pts[(uint32_t)other * TRACK_NODE_LIGHT_POINTS];
        for (int q = 0; q < TRACK_NODE_LIGHT_POINTS; q++) {
            const float dx = row[q].x - at->x, dz = row[q].z - at->z, dy = row[q].y - at->y;
            if (!(dy > 0.0f)) continue;
            const float run2 = dx * dx + dz * dz;
            if (run2 < 0.25f || run2 > reach2) continue;
            const float run = sqrtf(run2);
            if ((dx * sun_x + dz * sun_z) / run > SUN_BEAM_COS && dy / run > best) best = dy / run;
        }
    }
    return best;
}

/* 1 in the sun, down to sun->shadow when the terrain toward the sun is TERRAIN_LIGHT_SUN_RAMP over it */
static float sun_factor(const LightPos *pts, uint32_t count, int ring, uint32_t node, int point, const TerrainLightSun *sun)
{
    const float over = atanf(sun_horizon(pts, count, ring, node, point, sun)) - sun->elevation;
    if (!(over > 0.0f)) return 1.0f;
    const float k = over >= TERRAIN_LIGHT_SUN_RAMP ? 1.0f : over / TERRAIN_LIGHT_SUN_RAMP;
    return 1.0f - (1.0f - sun->shadow) * k;
}

static const float WALL_SKY = 0.55f;   /* a wall that sees the whole sky and no sun; the sun adds the rest by its face */

int terrain_light_walls(const LightPos *pts, uint32_t count, int ring, const TerrainLightSun *sun, const uint8_t *skip, uint8_t *data)
{
    if (pts == NULL || sun == NULL || data == NULL || count < 2) return 0;
    TerrainLightSun beam = *sun;
    beam.shadow = 0.0f;   /* the sun's own part is all of it or none */
    const float flat = cosf(sun->elevation), to_sun[3] = { flat * cosf(sun->azimuth), sinf(sun->elevation), flat * sinf(sun->azimuth) };
    int written = 0;
    for (uint32_t n = 0; n < count; n++) {
        if (skip != NULL && skip[n]) continue;
        const LightPos *const centre = &pts[n * TRACK_NODE_LIGHT_POINTS];
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            if (is_road_point(p)) continue;
            LightPos face = normal_of(pts, count, ring, n, p);
            if (face.y >= 0.5f) continue;
            const LightPos *const at = &centre[p];
            if (face.x * (centre->x - at->x) + face.z * (centre->z - at->z) < 0.0f) face.x = -face.x, face.z = -face.z;   /* a wall faces the road */
            float lit = face.x * to_sun[0] + face.y * to_sun[1] + face.z * to_sun[2];
            if (!(lit > 0.0f)) lit = 0.0f;
            else if (beam.reach > 0.0f) lit *= sun_factor(pts, count, ring, n, p, &beam);
            data[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] = terrain_light_level(WALL_SKY * horizon_of(pts, count, ring, n, p, sun).sky + (1.0f - WALL_SKY) * lit);
            written++;
        }
    }
    return written;
}

int terrain_light_make_rows_sun(const LightPos *pts, uint32_t count, int ring, int time, const TerrainLightSun *sun, uint8_t *data)
{
    if (pts == NULL || data == NULL || count < 2 || time < LIGHT_SYNTH_DAWN || time > LIGHT_SYNTH_NIGHT) return 0;
    TerrainLightSun own;
    if (sun == NULL) terrain_light_sun_default(time, &own), sun = &own;
    float *light = malloc((size_t)count * TRACK_NODE_LIGHT_POINTS * sizeof *light);
    if (light == NULL) return 0;
    const int cast = time != LIGHT_SYNTH_NIGHT && sun->shadow < 1.0f && sun->reach > 0.0f;   /* the night's sun is the moon: no shadow */
    for (uint32_t n = 0; n < count; n++)
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            float *out = &light[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p];
            if (is_road_point(p)) {
                *out = 1.0f;
                if (cast) *out *= sun_factor(pts, count, ring, n, p, sun);
                continue;
            }
            if (time == LIGHT_SYNTH_NIGHT) {
                *out = NIGHT_AMBIENT * horizon_of(pts, count, ring, n, p, sun).sky;   /* the moon is no sun: the sky's share only, a dark night */
                continue;
            }
            if (p == 5 || p == 10) {
                *out = OUTER[time][p == 10];
            } else {
                const LightPos nm = normal_of(pts, count, ring, n, p);
                *out = LAMBERT[time][0] + LAMBERT[time][1] * nm.y + LAMBERT[time][2] * nm.x;
            }
            if (cast) *out *= sun_factor(pts, count, ring, n, p, sun);
        }
    if (time == LIGHT_SYNTH_NIGHT) terrain_light_smooth(light, count, ring);   /* the day's light follows each node's own normal, as the CD's does: smoothing it blurs what matches */
    for (size_t i = 0; i < (size_t)count * TRACK_NODE_LIGHT_POINTS; i++) data[i] = terrain_light_level(light[i]);
    free(light);
    return 1;
}

int terrain_light_make_rows(const LightPos *pts, uint32_t count, int ring, int time, uint8_t *data)
{
    return terrain_light_make_rows_sun(pts, count, ring, time, NULL, data);
}

int terrain_light_rules_parse(const char *text, size_t size, TerrainLightRule *out, int max)
{
    if (text == NULL || out == NULL || max <= 0) return 0;
    int n = 0;
    for (size_t at = 0; at < size && n < max;) {
        char line[128];
        size_t len = 0;
        while (at < size && text[at] != '\n') {
            if (len < sizeof line - 1 && text[at] != '#') line[len++] = text[at];
            else if (text[at] == '#') {   /* the rest of the line is the comment */
                while (at < size && text[at] != '\n') at++;
                break;
            }
            at++;
        }
        at++;
        line[len] = '\0';
        long v[5];
        char *p = line, *end;
        int got = 0;
        for (; got < 5; got++) {
            while (*p != '\0' && isspace((unsigned char)*p)) p++;
            if (*p == '\0') break;
            v[got] = strtol(p, &end, 10);
            if (end == p) break;
            p = end;
        }
        while (*p != '\0' && isspace((unsigned char)*p)) p++;
        if (got != 5 || *p != '\0') continue;
        if (v[0] < 0 || v[1] < v[0] || v[2] < 0 || v[3] < v[2] || v[3] >= TRACK_NODE_LIGHT_POINTS || v[4] < 0 || v[4] > TRACK_NODE_LIGHT_FULL) continue;
        out[n++] = (TerrainLightRule){ (int)v[0], (int)v[1], (int)v[2], (int)v[3], (int)v[4] };
    }
    return n;
}

void terrain_light_apply_rules(uint8_t *data, uint32_t count, const TerrainLightRule *rules, int n)
{
    if (data == NULL || rules == NULL) return;
    for (int i = 0; i < n; i++) {
        const uint8_t level = terrain_light_level((float)rules[i].value / (float)TRACK_NODE_LIGHT_FULL);
        for (int node = rules[i].node_from; node <= rules[i].node_to && (uint32_t)node < count; node++)
            for (int p = rules[i].point_from; p <= rules[i].point_to; p++) data[(uint32_t)node * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] = level;
    }
}

int terrain_light_tri_points(const Tri *tri, LightPos *out)
{
    if (tri == NULL || out == NULL || tri->node_count < 2) return 0;
    const uint32_t segments = tri->node_count / TRI_NODES_PER_SEGMENT;
    for (uint32_t s = 0; s < segments; s++) {
        TrackSegment seg;
        if (track_decode_segment(tri, s, &seg) != TRI_OK) return 0;
        for (int r = 0; r < TRACK_SEGMENT_ROWS; r++)
            for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
                const TrackPoint *t = &seg.rows[r][p];
                out[(s * TRACK_SEGMENT_ROWS + (uint32_t)r) * TRACK_NODE_LIGHT_POINTS + (uint32_t)p] = (LightPos){ (float)t->x / 65536.0f, (float)t->y / 65536.0f, (float)t->z / 65536.0f };
            }
    }
    return 1;
}

void terrain_light_strip_centre(const LightPos *points, unsigned mask, float *x, float *z)
{
    float sx = 0.0f, sz = 0.0f;
    int n = 0;
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++)
        if (mask & (1u << p)) sx += points[p].x, sz += points[p].z, n++;
    if (n == 0) sx = points[0].x, sz = points[0].z, n = 1;
    *x = sx / (float)n, *z = sz / (float)n;
}

int terrain_light_make_lit(const Tri *tri, int time, const uint32_t *lamp_nodes, int lamps, TrackNodeLight *out)
{
    return terrain_light_make_lit_sun(tri, time, NULL, lamp_nodes, lamps, out);
}

int terrain_light_make_lit_sun(const Tri *tri, int time, const TerrainLightSun *sun, const uint32_t *lamp_nodes, int lamps, TrackNodeLight *out)
{
    if (tri == NULL || out == NULL || tri->node_count < 2) return 0;
    const uint32_t count = tri->node_count;
    LightPos *pts = malloc((size_t)count * TRACK_NODE_LIGHT_POINTS * sizeof *pts);
    uint8_t *data = malloc((size_t)count * TRACK_NODE_LIGHT_POINTS);
    int ok = pts != NULL && data != NULL && terrain_light_tri_points(tri, pts);
    ok = ok && terrain_light_make_rows_sun(pts, count, tri_is_circuit(tri), time, sun, data);
    if (ok && time == LIGHT_SYNTH_NIGHT) terrain_light_add_lamps(data, count, tri_is_circuit(tri), lamp_nodes, lamps);
    if (ok) {
        memset(out, 0, sizeof *out);
        out->data = data;
        out->nodes = count;
        data = NULL;
    }
    free(pts), free(data);
    return ok;
}

static const float FOREST_TONE[2] = { 0.40f, 0.62f };   /* the darker band, the dark one */

void terrain_light_forest(uint8_t *data, uint32_t count, uint32_t from, uint32_t to, int period)
{
    if (data == NULL || period <= 0 || from > to || to >= count) return;
    for (uint32_t n = from; n <= to; n++) {
        const float tone = FOREST_TONE[((n - from) / (uint32_t)period) % 2];
        const uint32_t in = n - from, out = to - n, edge = in < out ? in : out;
        const float ease = edge >= TERRAIN_LIGHT_FOREST_RAMP ? 1.0f : (float)(edge + 1) / (float)(TERRAIN_LIGHT_FOREST_RAMP + 1);   /* 0 = untouched, 1 = the band's own tone */
        const float scale = 1.0f - ease * (1.0f - tone);
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
            uint8_t *at = &data[n * TRACK_NODE_LIGHT_POINTS + (uint32_t)p];
            *at = terrain_light_level(scale * (float)*at / (float)TRACK_NODE_LIGHT_FULL);
        }
    }
}

int terrain_light_forest_road_range(const char *track, uint32_t *from, uint32_t *to)
{
    uint32_t a = 0, b = 0;
    if (!terrain_light_forest_range(track, &a, &b)) return 0;
    if (from != NULL) *from = a;
    if (to != NULL) *to = 943;   /* the rows mark the shade as a tunnel to 943 (860..943), past the forest_dark band's 934 */
    return 1;
}

int terrain_light_forest_range(const char *track, uint32_t *from, uint32_t *to)
{
    if (track == NULL || strcasecmp(track, "TR3") != 0) return 0;
    if (from != NULL) *from = 852;
    if (to != NULL) *to = 934;
    return 1;
}

int terrain_light_forest_apply(TrackNodeLight *light, const char *track)
{
    uint32_t from, to;
    if (light == NULL || light->data == NULL || !terrain_light_forest_range(track, &from, &to) || to >= light->nodes) return 0;
    terrain_light_forest(light->data, light->nodes, from, to, TERRAIN_LIGHT_FOREST_BAND);
    return 1;
}

int terrain_light(const Tri *tri, int time, TrackNodeLight *out)
{
    return terrain_light_make_lit(tri, time, NULL, 0, out);
}

int terrain_light_add_pools(TrackNodeLight *light, int ring, const uint32_t *lamp_nodes, int n, int lift, int tint, int car)
{
    if (light == NULL || light->data == NULL || light->pooled || lamp_nodes == NULL || n <= 0 || light->nodes < 2) return 0;
    uint32_t *file_nodes = malloc((size_t)n * sizeof *file_nodes);   /* the rows are the file's: where each lamp stands in them */
    if (file_nodes == NULL) return 0;
    for (int i = 0; i < n; i++) file_nodes[i] = track_node_light_old_node(light, lamp_nodes[i]);
    if (lift) terrain_light_add_lamps(light->data, light->nodes, ring, file_nodes, n);
    free(file_nodes);
    light->pooled = 1;
    if (tint && light->pool_class == NULL) {
        light->pool_class = malloc(light->nodes);
        if (light->pool_class != NULL) terrain_light_lamp_classes(light->pool_class, light->nodes, ring, lamp_nodes, n);
    }
    if (car && light->car_pool == NULL) {
        light->car_pool = malloc(light->nodes);
        if (light->car_pool != NULL) terrain_light_lamp_classes(light->car_pool, light->nodes, ring, lamp_nodes, n);
    }
    return 1;
}
