/* The dash's track map (00422ce0) and its pieces. */
#include "game/race/hud_map.h"

#include "game/viewer/layer_compose.h"

#include "game/gfx/blit.h"
#include "game/gfx/clip.h"
#include "game/gfx/flat.h"
#include "game/sys/fixed_math.h"
#include "game/sys/shape_bank.h"

#include <string.h>

/* 004b9178 / 004b919c: the road's first and last steps about the car;
 * 004b9574: the start node (tracks 0..2, by variant). */
static const int32_t ROAD_FIRST[HUD_MAP_TRACKS] = { -29, -29, -29, -19, -29, -29, -29, -31, -29 };
static const int32_t ROAD_LAST[HUD_MAP_TRACKS] = { 30, 30, 30, 20, 30, 30, 30, 32, 30 };
static const int16_t START_NODE[3 * 3] = { 0x6cc, 0x62c, 0x7e4, 0x6cc, 0x67c, 0x67c, 0x76c, 0x854, 0x7c4 };

/* port (dep59 step 5, T4 follow-up; the plan's site 23, "escala calculada del trazado"): an added track (a race number from 9 on) is a stage whose map
 * scale is computed from its own layout. The map shows the same stretch of road as the CD's: the CD's steps of 16 nodes about the car, 59 of them, and
 * the nodes within span of it, are a distance in the world (the CD's node spacing REFERENCE_SPACING); the added track's node spacing is measured
 * from its nodes, and the steps and the span are counted in nodes of that spacing, so a track with closer nodes still shows that stretch. Its end
 * node (the table's START_NODE for the CD's) is the TRI's last node less END_BACK, the margin road_node keeps past it. */
enum { HUD_MAP_ADDED = 9, END_BACK = 0x3c, SPACING_SAMPLES = 32, STEP_NODES = 16, STEP_MIN = 2, STEP_MAX = 64 };
static const int32_t REFERENCE_SPACING = 0x60000;   /* the CD's nodes' distance along the road in tri.h's units: measured on the CD's TRIs (2026-11-17, the mean node-to-node distance, 32
 * samples / all nodes): CY1 0x5fe2f / 0x5fec5, AL1 0x60093 / 0x60055, TR1 0x6096b / 0x60829, CL1 0x5ffba / 0x5ffff, AL2 0x5ffcb / 0x5fff0 */

static int added_track(const HudMapInputs *in) { return in->track >= HUD_MAP_ADDED; }
static int stage_track(const HudMapInputs *in) { return in->track < 3 || (added_track(in) && in->node_mask == -1); }   /* an added circuit's nodes wrap */

static uint32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, bit = (uint64_t)1 << 62;
    while (bit > v) bit >>= 2;
    for (; bit != 0; bit >>= 2) {
        if (v >= r + bit) v -= r + bit, r = (r >> 1) + bit;
        else r >>= 1;
    }
    return (uint32_t)r;
}

/* the mean distance between a TRI's neighbouring nodes over SPACING_SAMPLES places along it, in tri.h's units; 0 when none was measured */
int64_t hud_map_node_spacing(const Tri *tri)
{
    if (tri == NULL || tri->node_count < 2) return 0;
    const uint32_t last = tri->node_count - 1;
    uint64_t sum = 0;
    int taken = 0;
    for (int k = 0; k < SPACING_SAMPLES; k++) {
        const uint32_t i = (uint32_t)((uint64_t)last * (uint32_t)k / SPACING_SAMPLES);
        TriNode a, b;
        if (tri_node(tri, i, &a) != TRI_OK || tri_node(tri, i + 1, &b) != TRI_OK) continue;
        const int64_t dx = (int64_t)b.position.x - a.position.x, dy = (int64_t)b.position.y - a.position.y, dz = (int64_t)b.position.z - a.position.z;
        sum += isqrt64((uint64_t)(dx * dx + dy * dy + dz * dz));
        taken++;
    }
    return taken == 0 ? 0 : (int64_t)(sum / (uint64_t)taken);
}

/* the nodes per map step: STEP_NODES on the CD's own spacing, more where the nodes are closer, fewer where they are further */
int hud_map_step_nodes(const Tri *tri)
{
    const int64_t mean = hud_map_node_spacing(tri);
    if (mean == 0) return STEP_NODES;   /* nothing measured: the CD's step */
    const int64_t n = ((int64_t)STEP_NODES * REFERENCE_SPACING + mean / 2) / mean;
    return n < STEP_MIN ? STEP_MIN : n > STEP_MAX ? STEP_MAX : (int)n;
}

static int step_nodes(const HudMapInputs *in)
{
    static const Tri *cached_tri;   /* measured once for a TRI: the same TRI at the same address is the same track within a race */
    static uint32_t cached_count;
    static int cached;
    if (!added_track(in) || in->tri == NULL || in->tri->node_count < 2) return STEP_NODES;
    if (in->tri == cached_tri && in->tri->node_count == cached_count) return cached;
    if (hud_map_node_spacing(in->tri) == 0) return STEP_NODES;   /* not cached */
    cached_tri = in->tri, cached_count = in->tri->node_count;
    cached = hud_map_step_nodes(in->tri);
    return cached;
}

/* the span (the nodes shown ahead and behind) in the track's own nodes: the CD's 480 are 30 of its steps */
static int32_t span_nodes(const HudMapInputs *in)
{
    return added_track(in) ? in->span * step_nodes(in) / STEP_NODES : in->span;
}

static int16_t stage_end(const HudMapInputs *in)
{
    if (!added_track(in)) return START_NODE[in->track * 3 + in->variant];
    const int32_t last = in->tri != NULL ? (int32_t)in->tri->node_count - END_BACK : 0;
    return (int16_t)(last > 0 ? last : 0);
}

/* a high-resolution car dot: the 7x5 block and the line above and below it */
static void marker_dot(QuadTarget *t, int32_t x, int32_t y, uint32_t colour)
{
    flat_fill_rect(t, x - 3, y - 3, 7, 5, colour);
    flat_line(t, x - 1, y - 4, x + 1, y - 4, colour);
    flat_line(t, x - 1, y + 2, x + 1, y + 2, colour);
}

/* 00423aec */
void hud_map_marker(QuadTarget *t, uint8_t *bank, int32_t high, int32_t x, int32_t y, uint32_t colour,
                    int32_t surface_w, int32_t surface_h)
{
    if (high != 0) {
        clip_set(t, 2, 0x72, 9, 0x85, surface_w, surface_h);
        marker_dot(t, x, y, colour);
        const uint8_t *pos = shape_bank_find(bank, (const uint8_t *)"pos1");
        if (pos == NULL) return;
        blit_shape_at_transparent(t, pos, x - 4, y - 5);
        clip_set(t, 2, 0x72, 2, 0x8c, surface_w, surface_h);
        return;
    }
    clip_set(t, 1, 0x39, 6, 0x30, surface_w, surface_h);
    flat_fill_rect(t, x - 2, y + 1, 4, 4, colour);
    const uint8_t *pos = shape_bank_find(bank, (const uint8_t *)"pos1");
    if (pos == NULL) return;
    blit_shape_at_transparent(t, pos, x - 3, y);
    clip_set(t, 1, 0x39, 1, 0x35, surface_w, surface_h);
}

typedef struct {
    const HudMapInputs *in;
    int shift;                  /* 0x13 high, 0x14 low */
    int32_t ox, oz, cosine, sine, sign;
} MapTurn;

static TriNode map_node(const HudMapInputs *in, int32_t node)
{
    TriNode n;
    if (tri_node(in->tri, (uint32_t)(node & in->node_mask), &n) != TRI_OK) memset(&n, 0, sizeof n);
    return n;
}

/* A node about the viewed car's, turned: x across, y ahead. */
static void map_turn(const MapTurn *m, int32_t node, int32_t *x, int32_t *y)
{
    const TriNode n = map_node(m->in, node);
    const int32_t dx = (n.position.x >> m->shift) - m->ox, dz = (n.position.z >> m->shift) - m->oz;
    *x = (int32_t)((uint32_t)(fx_mul_round(m->cosine, dx) - fx_mul_round(m->sine, dz)) * (uint32_t)m->sign);
    *y = fx_mul_round(m->sine, dx) + fx_mul_round(m->cosine, dz);
}

static int32_t abs32(int32_t v)
{
    return v > 0 ? v : (int32_t)(0u - (uint32_t)v);
}

/* The road's node `step` steps from the car's (16-bit, as the original). */
static int16_t road_node(const HudMapInputs *in, int16_t at, int32_t step)
{
    int16_t s = (int16_t)(in->track == 3 ? (step * 0x6c) >> 3 : added_track(in) ? step * step_nodes(in) : step << 4);
    s = (int16_t)(s + at);
    if (stage_track(in)) {
        if (s < 0) return 0;
        const int16_t last = stage_end(in);
        if (s > last + 0x3c) return (int16_t)(last + 0x3c);
        return s;
    }
    if (s < 0) s = (int16_t)(s + (int16_t)in->ring_nodes);
    return s;
}

static void map_road(QuadTarget *t, const HudMapInputs *in, const MapTurn *m, int16_t at, int32_t bx, int32_t by, uint32_t colour)
{
    int16_t first = (int16_t)(at - (int16_t)span_nodes(in));
    if (stage_track(in)) {
        if (first < 0) first = 0;
    } else if (first < 0) {
        first = (int16_t)(first + (int16_t)in->ring_nodes);
    }
    int32_t px, py;
    map_turn(m, first, &px, &py);
    const int16_t from = added_track(in) ? (int16_t)ROAD_FIRST[0] : (int16_t)ROAD_FIRST[in->track];
    const int16_t to = added_track(in) ? (int16_t)ROAD_LAST[0] : (int16_t)ROAD_LAST[in->track];
    for (int16_t step = from; step <= to; step++) {
        int32_t x, y;
        map_turn(m, road_node(in, at, step), &x, &y);
        flat_line(t, bx + px, by - py, bx + x, by - y, colour);
        px = x, py = y;
    }
}

/* The direction at the start node: a short line along the road there. */
static void map_direction(QuadTarget *t, const HudMapInputs *in, const MapTurn *m, int32_t bx, int32_t by, uint32_t colour)
{
    const int32_t start = stage_track(in) ? stage_end(in) : 0;
    int32_t ax, ay, cx, cy;
    map_turn(m, start, &ax, &ay);
    map_turn(m, start + 8, &cx, &cy);
    const int32_t dy = cy - ay;
    const int32_t angle = fx_atan2_10(cx - ax, dy + (dy >> 2));
    const int32_t p = fx_mul_round(4, -fx_cos((uint32_t)angle));
    const int32_t q = fx_mul_round(4, fx_sin((uint32_t)angle));
    const int32_t r = q - (q >> 2) + (q >> 4);
    flat_line(t, ax + bx + (p >> 1), by - (ay + (r >> 1)), ax + bx - (p - (p >> 1)), by - (ay - (r - (r >> 1))),
              colour);
}

/* The nodes between the car and the viewed one, the shorter way round. */
static int32_t node_distance(int16_t d, int32_t ring)
{
    const int32_t a = abs32((int32_t)((uint32_t)d + (uint32_t)ring));
    const int32_t b = abs32((int32_t)((uint32_t)ring - (uint32_t)d));
    const int32_t round = b <= a ? b : a;
    return abs32(d) < round ? abs32(d) : round;
}

/* port (#417): the clear map's shadow under a car's dot, one pixel right and down, in the marker's clip */
static void marker_shadow(QuadTarget *t, const HudMapInputs *in, int32_t x, int32_t y)
{
    if (in->high != 0) {
        clip_set(t, 2, 0x72, 9, 0x85, in->surface_w, in->surface_h);
        marker_dot(t, x + 1, y + 1, in->shadow_colour);
    } else {
        clip_set(t, 1, 0x39, 6, 0x30, in->surface_w, in->surface_h);
        flat_fill_rect(t, x - 1, y + 2, 4, 4, in->shadow_colour);
    }
}

/* port (#417): 1 when (dx, dy) from the circle's centre is at most `r` away */
static int in_circle(int32_t dx, int32_t dy, int32_t r) { return (int64_t)dx * dx + (int64_t)dy * dy <= (int64_t)r * r; }

/* port (#417): what the road's lines left outside the circle goes back to the 3D */
static void clip_to_circle(QuadTarget *t, const HudMapInputs *in)
{
    for (int32_t y = 0; y < in->surface_h; y++)
        for (int32_t x = 0; x < in->surface_w; x++)
            if (!in_circle(x - HUD_MAP_DISC_X, y - HUD_MAP_DISC_Y, HUD_MAP_DISC_R)) flat_fill_rect(t, x, y, 1, 1, LAYER_KEY);
}

/* The original's arrow at column x: a triangle and 'aro1' (pointing down, its
 * rows from y) or 'aru1' (up, from the map's top l). */
static int arrow_art(QuadTarget *t, const HudMapInputs *in, uint32_t colour, int up, int32_t x, int32_t y, int32_t l)
{
    const int32_t far = in->high != 0 ? 9 : 5, tip = in->high != 0 ? 5 : 3;
    const char *name;
    if (up) {
        const int32_t pts[6] = { x + 1, y + 1, x + far, y + 1, x + tip, y + tip };
        flat_polygon(t, colour, 3, pts);
        name = "aro1";
    } else {
        const int32_t pts[6] = { x + 1, l + tip, x + far, l + tip, x + tip, l + 1 };
        flat_polygon(t, colour, 3, pts);
        y = in->high != 0 ? l : l - 1;
        name = "aru1";
    }
    const uint8_t *shape = shape_bank_find(in->bank, (const uint8_t *)name);
    if (shape == NULL) return -1;
    blit_shape_at_transparent(t, shape, x, y);
    return 0;
}

/* port (#417): the clear map's rim arrow for column x: the original's art, turned about its tip to point out along
 * the circle's radius. Each pixel takes 4x4 samples of the art, so its thin edge holds together. */
static int rim_arrow(QuadTarget *t, const HudMapInputs *in, uint32_t colour, int up, int32_t x)
{
    enum { R = HUD_MAP_DISC_R, SIDE = 16, AT = 2, REACH = 11, SAMPLES = 4, ONE = 256, UNIT = 8 * ONE };
    uint8_t art[SIDE * SIDE];
    memset(art, LAYER_KEY, sizeof art);
    QuadTarget off = { art, SIDE, 0, 0, SIDE, SIDE };
    if (arrow_art(&off, in, colour, up, AT, AT, AT) != 0) return -1;
    const int32_t tip_x = AT + 5, tip_y = up ? AT + 5 : AT + 1;   /* the tip's pixel in the art */

    const int32_t dx = x + 5 - HUD_MAP_DISC_X;
    int32_t dy = 0;
    while (in_circle(dx, dy + 1, R)) dy++;
    if (!up) dy = -dy;   /* a car ahead: on the top; behind: on the bottom */
    const int32_t len = (int32_t)isqrt64((uint64_t)(dx * dx + dy * dy));
    const int32_t nx = dx * ONE / len, ny = dy * ONE / len;   /* out along the radius */
    const int32_t cx = HUD_MAP_DISC_X + nx * (R - 2) / ONE, cy = HUD_MAP_DISC_Y + ny * (R - 2) / ONE;   /* the tip */
    const int32_t back = up ? -1 : 1;   /* the art's rows going inward from its tip */

    for (int32_t py = cy - REACH; py <= cy + REACH; py++)
        for (int32_t px = cx - REACH; px <= cx + REACH; px++) {
            uint8_t seen[SAMPLES * SAMPLES];
            int n = 0;
            for (int s = 0; s < SAMPLES * SAMPLES; s++) {
                const int32_t ox = 8 * (px - cx) + 2 * (s % SAMPLES) - 3, oy = 8 * (py - cy) + 2 * (s / SAMPLES) - 3;
                const int32_t in_by = -(ox * nx + oy * ny), across = oy * nx - ox * ny;
                const int32_t sx = (tip_x * UNIT + back * -across + UNIT / 2) / UNIT;
                const int32_t sy = (tip_y * UNIT + back * in_by + UNIT / 2) / UNIT;
                if (sx < 0 || sx >= SIDE || sy < 0 || sy >= SIDE || art[sy * SIDE + sx] == LAYER_KEY) continue;
                seen[n++] = art[sy * SIDE + sx];
            }
            if (n < SAMPLES * SAMPLES / 2) continue;
            int best = 0, most = 0;
            for (int i = 0; i < n; i++) {
                int same = 0;
                for (int j = 0; j < n; j++) same += seen[j] == seen[i];
                if (same > most) most = same, best = i;
            }
            flat_fill_rect(t, px, py, 1, 1, seen[best]);
        }
    return 0;
}

/* A car off the map: the original's arrow at its column, ahead of the viewed
 * car's place or behind. */
static int map_arrow(QuadTarget *t, const HudMapInputs *in, int i, int32_t l, int rim)
{
    const int32_t column = in->high != 0 ? (in->race_type == 1 ? l + 0x5b : l + 0x60 - 0xd * i)
                                         : (in->race_type == 1 ? l + 0x2e : l + 0x31 - 7 * i);
    const int32_t x = (int16_t)column;
    const uint32_t colour = in->car_colours[i];
    const int up = in->race_type == 1 ? in->place == 1 : (int32_t)in->car_places[i] > in->place;
    if (rim) return rim_arrow(t, in, colour, up, x);
    return arrow_art(t, in, colour, up, x, (int16_t)(in->high != 0 ? l + 0x83 : l + 0x2f), l);
}

/* 00422ce0 */
int hud_map_draw(const HudMapOps *ops, const HudMapInputs *in, int32_t *blink)
{
    const int high = in->high != 0;
    const int32_t l = high ? 2 : 1;
    if (in->use_parts == 0) return 0;
    const int32_t sign = in->mirrored != 0 ? -1 : 1;
    const int32_t mark_x = (int16_t)(high ? l + 0x38 : l + 0x1c), mark_y = (int16_t)(high ? l + 0x46 : l + 0x19);
    const int cars = in->race_type > 1 ? 8 : in->race_type == 0 ? 1 : 2;
    QuadTarget *t = ops->select(ops->ctx, HUD_SURFACE_MAP);
    const int outside = in->chase_kind != 0 || in->dash_camera != 0;
    const int clear = outside && in->clear != 0;
    if (clear) {
        for (int32_t row = 0; row < in->surface_h; row++) flat_fill_rect(t, 0, row, in->surface_w, 1, LAYER_KEY);
    } else if (!outside) {
        if (in->back_saved != 0) blit_shape_at(t, in->back_shape, l, l);
    } else {
        const uint8_t *bg = shape_bank_find(in->bank, (const uint8_t *)"mpbd");
        if (bg == NULL) return -1;
        blit_shape_at_transparent(t, bg, l, l);
    }
    if (!clear && high) {
        flat_frame_rect(t, l - 1, l - 1, l + 0x70, l + 0x8a, in->frame_colour);
        flat_frame_rect(t, l - 2, l - 2, l + 0x71, l + 0x8b, in->frame_colour);
    } else if (!clear) {
        flat_frame_rect(t, l - 1, l - 1, l + 0x38, l + 0x34, in->frame_colour);
    }
    const int16_t at = in->car_node[in->viewed];
    MapTurn m = { in, high ? 0x13 : 0x14, 0, 0, 0, 0, sign };
    const TriNode here = map_node(in, at);
    m.ox = here.position.x >> m.shift;
    m.oz = here.position.z >> m.shift;
    const int32_t angle = (int32_t)((uint32_t)(int32_t)here.orientation << 10) >> 14;
    m.cosine = fx_cos((uint32_t)angle);
    m.sine = fx_sin((uint32_t)angle);
    clip_set(t, l, high ? l + 0x70 : l + 0x38, l, high ? l + 0x8a : l + 0x34, in->surface_w, in->surface_h);
    const int32_t bx = high ? l + 0x38 : l + 0x1c, by = high ? l + 0x45 : l + 0x1c;
    if (clear) {
        map_road(t, in, &m, at, bx + 1, by + 1, in->shadow_colour);
        map_direction(t, in, &m, bx + 1, by + 1, in->shadow_colour);
    }
    map_road(t, in, &m, at, bx, by, in->road_colour);
    map_direction(t, in, &m, bx, by, in->arrow_colour);
    const int round = clear && high;
    if (round) clip_to_circle(t, in);
    for (int i = cars - 1; i >= 0; i--) {
        const int16_t d = (int16_t)(at - in->car_node[i]);
        const int near = (int16_t)node_distance(d, in->ring_nodes) <= span_nodes(in);
        int32_t x = 0, y = 0;
        if (near) map_turn(&m, in->car_node[i], &x, &y);
        const int inside = high ? abs32(x) < 0x38 && abs32(y) < 0x3d : abs32(x) < 0x1c && abs32(y) < 0x17;
        /* port (#417): in the circle the dot (7 x 8 about its mark) must fit inside it */
        const int fits = !round || in_circle(mark_x + x - HUD_MAP_DISC_X, mark_y - y - HUD_MAP_DISC_Y, HUD_MAP_DISC_R - 5);
        if (near && inside && fits) {
            if (clear) marker_shadow(t, in, mark_x + x, mark_y - y);
            hud_map_marker(t, in->bank, in->high, mark_x + x, mark_y - y, in->car_colours[i], in->surface_w,
                           in->surface_h);
        } else if (map_arrow(t, in, i, l, round) != 0) {
            return -1;
        }
    }
    if (in->police_present == 0 || (in->police_flags & 4) == 0 || in->police_chase == 0 || in->race_type != 1)
        return 0;
    const int16_t police = in->car_node[2];
    if ((int16_t)abs32((int32_t)at - police) >= 0x140) return 0;
    int32_t x, y;
    map_turn(&m, police, &x, &y);
    const int inside = high ? abs32(x) < 0x38 && abs32(y) < 0x44 : abs32(x) < 0x1c && abs32(y) < 0x1d;
    if (!inside || (round && !in_circle(mark_x + x - HUD_MAP_DISC_X, mark_y - y - HUD_MAP_DISC_Y, HUD_MAP_DISC_R - 5))) return 0;
    if (++*blink > 10) *blink = 0;
    if (clear) marker_shadow(t, in, mark_x + x, mark_y - y);
    hud_map_marker(t, in->bank, in->high, mark_x + x, mark_y - y, in->car_colours[*blink > 5 ? 0 : 6], in->surface_w,
                   in->surface_h);
    return 0;
}
