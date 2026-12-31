#define _POSIX_C_SOURCE 200809L  /* strtok_r, which the web build's C11 headers keep behind it */
#include "formats/track_gen.h"

#include "formats/track_frame.h"
#include "formats/track_template.h"
#include "formats/tri.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum {
    NODES_OFFSET = 0x98C,
    NODE_SIZE = 36,
    BRIGHTNESS_OFFSET = 0x15B0C,
    BRIGHTNESS_SIZE = 3,
    ROW_BASE = 0x18,         /* first terrain row inside a TRKD chunk (tri_exchange segment_fields) */
    ROW_SIZE = 66,
    ROW_RIGHT0 = 6,          /* right[0].x inside a row */
    ROW_LEFT0 = 0x24,        /* left[0].x inside a row */
    SIDE_POINTS = 5,         /* a row: the middle, five points to the right, five to the left */
    ANGLE_TURN = 0x4000,     /* 14-bit angles: one full turn */
    VECTOR_ONE = 32767,
    TEMPLATE_BRIGHTNESS = 10,
    WIDTH_MIN = 8,
    WIDTH_MAX = 120,
    MAX_SECTIONS = 256
};

#define POINT_UNITS 128.0   /* a row point's step per unit of the node positions */
#define GROUND_STEP 4.0     /* draping: how often the ground is looked for between two points */
#define HOLE_ROWS 3         /* draping: so many rows in a row without ground are bridged from the rows around them */
#define GROUND_MISSES 2     /* this many misses in a row and the ground has ended on that side */
#define END_STEP 1.0        /* ends: how often the ground's end is looked for */
#define END_GAP 6.0         /* ends: a hole this wide is crossed on the way there */
#define SPACE_STEP 2.0      /* spacing: how far apart the ground's section is looked at */
#define SPACE_SAMPLES 61    /* ... and how often at most: 120 m beyond the shoulder */
#define SPACE_MISSES 4      /* this many misses in a row end the section */
#define SPACE_WITHIN 0.5    /* m: a template's spacing that follows the ground's section this closely stays */
#define SPACE_ALONG 4       /* rows each way a row's spacing is averaged over */
#define SPACE_STEP_ROW 3.0  /* m a moved point may stand farther or nearer than in the row beside it that keeps the template's spacing */
#define SPACE_BACK_ROWS 24  /* ... and how many rows off such a row still holds it */
#define SPACE_NEAR 16.0     /* m beyond the shoulder where a line over the ground hides what stands on it (a guard rail at a bank's foot) */
#define SPACE_LIFT 64.0     /* ... and how much worse that is than the same line anywhere else */
#define GAP_RISE 8.0        /* m over the road's edge: the most a point past such a gap stands */
#define MAX_GRADE_PERCENT TRACK_GEN_GRADE_MAX_PERCENT
#define MAX_BANK_DEGREES TRACK_GEN_LAYOUT_BANK_MAX_DEGREES
#define MAX_TURN_DEGREES_PER_NODE TRACK_GEN_LAYOUT_TURN_MAX_DEGREES

typedef struct {
    int segments;
    double turn, grade, bank, width;   /* turn is the section's total; the others are the values at its end */
} Section;

static void put_i16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_u16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_i32(uint8_t *p, int32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)((uint32_t)v >> (8 * i)); }
static int get_i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

static int parse_number(const char *text, double *value)
{
    char *end = NULL;
    *value = strtod(text, &end);
    return end != text && *end == '\0' && isfinite(*value);
}

static int in_range(ExchangeError *err, int line, const char *key, double v, double lo, double hi)
{
    if (v >= lo && v <= hi) return 1;
    exchange_fail(err, "line %d: %s=%g is outside %g..%g", line, key, v, lo, hi);
    return 0;
}

/* One directive. `prev` holds the values the section starts from and is kept for the keys it does not name. */
static int parse_section(char *args, int line, const Section *prev, Section *out, ExchangeError *err)
{
    char *save = NULL;
    char *token = strtok_r(args, " \t\r", &save);
    double count;
    if (token == NULL || !parse_number(token, &count) || count != floor(count)) {
        exchange_fail(err, "line %d: section needs a whole number of segments", line);
        return 0;
    }
    if (count < 1 || count > TRACK_GEN_MAX_SEGMENTS) {
        exchange_fail(err, "line %d: a section of %g segments is outside 1..%d", line, count, TRACK_GEN_MAX_SEGMENTS);
        return 0;
    }
    *out = *prev;
    out->segments = (int)count;
    out->turn = 0;
    while ((token = strtok_r(NULL, " \t\r", &save)) != NULL) {
        char *eq = strchr(token, '=');
        double v;
        if (eq == NULL || !parse_number(eq + 1, &v)) {
            exchange_fail(err, "line %d: '%s' is not key=number", line, token);
            return 0;
        }
        *eq = '\0';
        if (strcmp(token, "turn") == 0) {
            if (fabs(v) > MAX_TURN_DEGREES_PER_NODE * 4 * out->segments) {
                exchange_fail(err, "line %d: turn=%g over %d segments is more than %g degrees per point", line, v, out->segments,
                              MAX_TURN_DEGREES_PER_NODE);
                return 0;
            }
            out->turn = v;
        } else if (strcmp(token, "grade") == 0) {
            if (!in_range(err, line, token, v, -MAX_GRADE_PERCENT, MAX_GRADE_PERCENT)) return 0;
            out->grade = v;
        } else if (strcmp(token, "bank") == 0) {
            if (!in_range(err, line, token, v, -MAX_BANK_DEGREES, MAX_BANK_DEGREES)) return 0;
            out->bank = v;
        } else if (strcmp(token, "width") == 0) {
            if (!in_range(err, line, token, v, WIDTH_MIN, WIDTH_MAX)) return 0;
            out->width = v;
        } else {
            exchange_fail(err, "line %d: unknown key '%s' (turn, grade, bank, width)", line, token);
            return 0;
        }
    }
    return 1;
}

static int parse_layout(const char *layout, size_t len, double start_width, Section *sections, int *count, int *segments,
                        ExchangeError *err)
{
    char *text = malloc(len + 1);
    if (text == NULL) { exchange_fail(err, "out of memory"); return 0; }
    memcpy(text, layout, len);
    text[len] = '\0';
    Section prev = { 0, 0, 0, 0, start_width };
    int ok = 1;
    *count = 0;
    *segments = 0;
    int line = 0;
    for (char *row = text; row != NULL && ok;) {
        char *next = strchr(row, '\n');
        if (next != NULL) *next++ = '\0';
        ++line;
        char *hash = strchr(row, '#');
        if (hash != NULL) *hash = '\0';
        while (*row == ' ' || *row == '\t' || *row == '\r') ++row;
        const size_t word = strcspn(row, " \t\r");
        if (*row == '\0') {
            /* blank or comment */
        } else if (word != 7 || strncmp(row, "section", 7) != 0) {
            row[word] = '\0';
            exchange_fail(err, "line %d: unknown directive '%s' (only 'section')", line, row);
            ok = 0;
        } else if (*count == MAX_SECTIONS) {
            exchange_fail(err, "line %d: more than %d sections", line, MAX_SECTIONS);
            ok = 0;
        } else if (parse_section(row + word, line, &prev, &sections[*count], err)) {
            prev = sections[*count];
            *segments += prev.segments;
            ++*count;
        } else {
            ok = 0;
        }
        row = next;
    }
    if (ok && *count == 0) { exchange_fail(err, "the layout has no section"); ok = 0; }
    if (ok && (*segments < TRACK_GEN_MIN_SEGMENTS || *segments > TRACK_GEN_MAX_SEGMENTS)) {
        exchange_fail(err, "the layout has %d segments in all, the game takes %d..%d", *segments, TRACK_GEN_MIN_SEGMENTS,
                      TRACK_GEN_MAX_SEGMENTS);
        ok = 0;
    }
    free(text);
    return ok;
}

/* Node i of the track: heading accumulates the turn of the sections, the other values ramp inside a section. */
static void node_shapes(const Section *sections, int count, double start_width, TrackGenNode *shapes)
{
    int node = 0;
    TrackGenNode at = { .width = start_width };
    for (int s = 0; s < count; ++s) {
        const int nodes = sections[s].segments * TRI_NODES_PER_SEGMENT;
        const TrackGenNode from = at;
        for (int k = 0; k < nodes; ++k, ++node) {
            const double t = (double)k / nodes;
            shapes[node].heading = from.heading + sections[s].turn / 360.0 * ANGLE_TURN * t;
            shapes[node].grade = from.grade + (sections[s].grade - from.grade) * t;
            shapes[node].bank = from.bank + (sections[s].bank - from.bank) * t;
            shapes[node].width = from.width + (sections[s].width - from.width) * t;
            memset(shapes[node].side, 0, sizeof shapes[node].side);   /* a layout has no sides of its own: the template's */
        }
        at.heading = from.heading + sections[s].turn / 360.0 * ANGLE_TURN;
        at.grade = sections[s].grade;
        at.bank = sections[s].bank;
        at.width = sections[s].width;
    }
    shapes[node] = at;   /* the closing node */
}

static unsigned angle14(double units) { return (unsigned)((long)lround(units) & (ANGLE_TURN - 1)); }

static int clamp_byte(double v) { return v < 0 ? 0 : v > 255 ? 255 : (int)lround(v); }

/* the right half width of a node in the verge byte: its own (step 4), else the left one */
static int right_half(const TrackGenNode *shape) { return (int)lround(shape->width_r > 0 ? shape->width_r : shape->width); }

/* a 1+2 or 2+1 node (step 4): which side has the two lanes (TRACK_GEN_RIGHT or _LEFT), -1 for any other */
static int two_lane_side(const TrackGenNode *shape)
{
    return shape->lanes == TRACK_GEN_LANES_1_2 ? TRACK_GEN_RIGHT : shape->lanes == TRACK_GEN_LANES_2_1 ? TRACK_GEN_LEFT : -1;
}

static void write_node(uint8_t *dst, const uint8_t *model, const TrackGenNode *shape, const int32_t pos[3], const TriNode *tmpl)
{
    memcpy(dst, model, NODE_SIZE);
    const int width = (int)lround(shape->width), right = right_half(shape);
    dst[0] = (uint8_t)clamp_byte(width);
    dst[1] = (uint8_t)clamp_byte(right + (tmpl->right_verge - tmpl->left_verge));
    dst[2] = (uint8_t)clamp_byte(width + (tmpl->left_barrier - tmpl->left_verge));
    dst[3] = (uint8_t)clamp_byte(right + (tmpl->right_barrier - tmpl->left_verge));
    if (shape->lanes != 0) dst[4] = (uint8_t)shape->lanes;
    put_i32(dst + 8, pos[0]);
    put_i32(dst + 12, pos[1]);
    put_i32(dst + 16, pos[2]);
    const double heading = shape->heading / ANGLE_TURN * 2 * M_PI;
    const double bank = shape->bank * M_PI / 180;
    put_u16(dst + 0x14, angle14(atan(shape->grade / 100.0) / (2 * M_PI) * ANGLE_TURN));
    put_u16(dst + 0x16, angle14(shape->bank / 360.0 * ANGLE_TURN));
    put_u16(dst + 0x18, angle14(shape->heading));
    put_u16(dst + 0x1a, 0);
    put_i16(dst + 0x1c, (int)lround(cos(heading) * cos(bank) * VECTOR_ONE));
    put_i16(dst + 0x1e, -(int)lround(sin(bank) * VECTOR_ONE));
    put_i16(dst + 0x20, -(int)lround(sin(heading) * cos(bank) * VECTOR_ONE));
    put_u16(dst + 0x22, 0);
    for (int side = TRACK_GEN_LEFT; side <= TRACK_GEN_RIGHT; ++side)   /* a tarmac shoulder: that side's nibble of flags[2] (high left, low right) is row 0 */
        if ((shape->side[side].has & TRACK_GEN_SIDE_TARMAC) && shape->side[side].tarmac) dst[6] &= (uint8_t)(side == TRACK_GEN_LEFT ? 0x0f : 0xf0);
    for (int side = 0; side < 2; ++side) {   /* the sides a node gives (step 3); the rest stays the template's */
        const TrackGenSide *s = &shape->side[side];
        if (s->has & TRACK_GEN_SIDE_BARRIER) dst[2 + side] = (uint8_t)clamp_byte((double)(dst[side] + lround(s->barrier)));
        if (s->has & TRACK_GEN_SIDE_WALL) {
            const int shift = side == TRACK_GEN_LEFT ? 4 : 0;
            dst[5] = (uint8_t)((dst[5] & ~(0xf << shift)) | (s->wall & 0xf) << shift);
        }
    }
}

/* The road band of each side (texture[0] right, texture[5] left) shows the node's road picture, its bank's letter A; 0 leaves the template's */
static void road_slots(uint8_t *seg, const TrackGenNode *first)
{
    enum { STRIP_TEXTURES = 0xe, LEFT_CHAIN = 5 };
    if (first->road_picture == 0) return;
    seg[STRIP_TEXTURES] = seg[STRIP_TEXTURES + LEFT_CHAIN] = (uint8_t)(first->road_picture * 3);
}

/* the fence byte of a segment (+0xd): the template's, but for the sides, the height and the picture its first node gives */
static void write_fence(uint8_t *seg, const TrackGenNode *first)
{
    const TrackGenFence *f = &first->fence;
    if (f->has & TRACK_GEN_FENCE_HEIGHT) seg[0xd] = (uint8_t)(f->tall ? seg[0xd] & ~TRI_FENCE_LOW : seg[0xd] | TRI_FENCE_LOW);
    if (f->has & TRACK_GEN_FENCE_SLOT) seg[0xd] = (uint8_t)((seg[0xd] & ~TRI_FENCE_SLOT_MASK) | (f->slot & TRI_FENCE_SLOT_MASK));
    for (int side = 0; side < 2; ++side) {
        const TrackGenSide *s = &first->side[side];
        if (!(s->has & TRACK_GEN_SIDE_FENCE)) continue;
        const uint8_t bit = side == TRACK_GEN_LEFT ? TRI_FENCE_LEFT : TRI_FENCE_RIGHT;
        seg[0xd] = (uint8_t)(s->fence ? seg[0xd] | bit : seg[0xd] & ~bit);
    }
}

static void write_strip(uint8_t *seg, const uint8_t *model, const TrackGenNode *shapes, const TriNode *tmpl)
{
    memcpy(seg, model, TRI_SEGMENT_SIZE);
    for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
        uint8_t *r = seg + ROW_BASE + ROW_SIZE * row;
        const int width = (int)lround(shapes[row].width);
        put_i16(r + ROW_RIGHT0, get_i16(r + ROW_RIGHT0) + 16 * (width - tmpl->left_verge));
        put_i16(r + ROW_LEFT0, get_i16(r + ROW_LEFT0) - 16 * (width - tmpl->left_verge));
        const TrackGenSide *right = &shapes[row].side[TRACK_GEN_RIGHT], *left = &shapes[row].side[TRACK_GEN_LEFT];   /* the model strip is flat at heading 0 */
        if (right->has & TRACK_GEN_SIDE_SHOULDER) put_i16(r + ROW_RIGHT0 + 6, (int)lround(16 * right->shoulder));
        if (left->has & TRACK_GEN_SIDE_SHOULDER) put_i16(r + ROW_LEFT0 + 6, -(int)lround(16 * left->shoulder));
    }
    write_fence(seg, &shapes[0]);
    road_slots(seg, &shapes[0]);
}

/* The picture of each side's shoulder band in a segment (texture[1] right, texture[6] left: each chain's band from the road's edge out): the generic art's
 * asphalt (TRACK_GENERIC_SLOT_TARMAC) where the segment's first node has that side tarmac, else the template's. The texture goes by segment, so the surface
 * of the shoulder changes at a segment's start (track_trace aligns its keys there). It picks the picture only; where the band ends is the strip's rows'. */
static void strip_side_slots(uint8_t *seg, const TrackGenNode *first)
{
    enum { STRIP_TEXTURES = 0xe, SHOULDER_BAND = 1, LEFT_CHAIN = 5 };
    for (int side = TRACK_GEN_LEFT; side <= TRACK_GEN_RIGHT; ++side)
        if ((first->side[side].has & TRACK_GEN_SIDE_TARMAC) && first->side[side].tarmac)
            seg[STRIP_TEXTURES + (side == TRACK_GEN_LEFT ? LEFT_CHAIN : 0) + SHOULDER_BAND] = TRACK_GENERIC_SLOT_TARMAC;
}

/* The road strip's picture of a lane segment (step 4: its first node 1+2 or 2+1). A stretch is width, not row points: the game stands a side's fence on
 * point 2 and joins each point to the same point of the next row, so the two-lane half is one strip from the centre to its edge. Once the segment
 * starts at full width (two lanes) that strip is TRACK_GENERIC_SLOT_LANES (the yellow centre inside, a dashed line in the middle, the edge outside);
 * during the taper it keeps the road's own picture, stretched, so the edge line runs out diagonally and the dashed line starts with the second lane. */
static void lane_slots(uint8_t *seg, const TrackGenNode *first)
{
    enum { STRIP_TEXTURES = 0xe, LEFT_CHAIN = 5 };
    const int two = two_lane_side(first);
    if (two < 0) return;
    const int half = two == TRACK_GEN_RIGHT ? right_half(first) : (int)lround(first->width);
    if (half >= 2 * TRACK_GEN_LANE) seg[STRIP_TEXTURES + (two == TRACK_GEN_LEFT ? LEFT_CHAIN : 0)] = TRACK_GENERIC_SLOT_LANES;
}

/* the frame of a node as the file will hold it: the same angles write_node stores */
static void shape_frame(const TrackGenNode *shape, TrackFrame *frame)
{
    track_frame_make((int32_t)angle14(shape->heading), (int32_t)angle14(atan(shape->grade / 100.0) / (2 * M_PI) * ANGLE_TURN),
                     (int32_t)angle14(shape->bank / 360.0 * ANGLE_TURN), frame);
}

/* one point of a row (3 x i16 deltas in world axes) from the template node's axes to the new node's, `lateral` added across the road on the
 * way. `*across` is the point's lateral reach from the road's centre in the new axes, summed along the row's side (`*across` of the side's
 * point before, in and out): when it passes `cap` the cross-section is cut there. The point is held at `cap`, its step across and up shortened
 * alike (so it stays on the template's slope), and the side's points after it (`*cut`) add nothing: a hill further out must not stand by the road. */
static void turn_point(uint8_t *p, const TrackFrame *from, const TrackFrame *to, int lateral, int hold, double cap, const int *step, double *across, int *cut)
{
    const int32_t world[3] = { get_i16(p), get_i16(p + 2), get_i16(p + 4) };
    int32_t local[3], turned[3];
    track_frame_to_local(from, world, local);
    local[0] += lateral;
    if (step != NULL) local[0] = *step;   /* a step across of its own (a shoulder's width), in place of the template's */
    if (hold) {
        const double reach = *across + local[0];
        if (*cut) {
            local[0] = local[1] = 0;
        } else if (fabs(reach) > cap) {
            double held = reach < 0 ? -cap : cap;
            if (fabs(held) < fabs(*across)) held = *across;   /* never back towards the road: the points before it stay where they are */
            const double share = local[0] != 0 ? fmin(1, fmax(0, (held - *across) / local[0])) : 0;
            local[0] = (int32_t)lround(held - *across);
            local[1] = (int32_t)lround(local[1] * share);
            *across = held;
            *cut = 1;
        } else {
            *across = reach;
        }
    } else {
        *across += local[0];
    }
    track_frame_to_world(to, local, turned);
    for (int k = 0; k < 3; ++k) put_i16(p + 2 * k, turned[k] < -32768 ? -32768 : turned[k] > 32767 ? 32767 : turned[k]);
}

/* How far across the road, in the TRI's raw units (1/128 of a unit), the terrain of node i may reach on the inside of the curve: `reach`
 * (TRACK_GEN_TERRAIN_REACH, or TRACK_GEN_GROUND_REACH over a ground)
 * of the curve's radius there, the radius being a node length over the heading's turn into or out of the node (the larger). INFINITY on a straight.
 * `*inner` is that side's row side: 0 the right points (a right turn, the heading growing), 1 the left. */
static double terrain_cap(const TrackGenNode *shapes, int i, int count, int ring, double reach, int *inner)
{
    double turn = 0, step = (double)TRACK_GEN_NODE_LENGTH / 65536.0;
    *inner = 0;
    const int loop = count - 1;   /* a ring: the node before 0 is the last one before the closing node, which is 0 again */
    for (int at = i - 1; at <= i; ++at) {
        const int k = ring && at < 0 ? loop - 1 : at;
        if (k < 0 || k + 1 >= count) continue;
        double d = fmod(shapes[k + 1].heading - shapes[k].heading, ANGLE_TURN);
        if (d > ANGLE_TURN / 2) d -= ANGLE_TURN;
        if (d < -ANGLE_TURN / 2) d += ANGLE_TURN;
        if (fabs(d) > turn) {
            turn = fabs(d);
            *inner = d > 0 ? 0 : 1;
            const double dx = ((double)shapes[k + 1].position[0] - shapes[k].position[0]) / 65536.0;
            const double dz = ((double)shapes[k + 1].position[2] - shapes[k].position[2]) / 65536.0;
            step = hypot(dx, dz);   /* the real distance between the two nodes: explicit nodes may be 1..20 units apart */
        }
    }
    if (turn < 1.0) return INFINITY;   /* under a 16384th of a turn: a line, as far as a byte of the row can tell */
    return step / (turn / ANGLE_TURN * 2 * M_PI) * reach * 128.0;
}

/* The terrain caps of all rows, [right, left]: each row's terrain_cap on its inner side, INFINITY on the other; then every side's cap eased along the
 * road so it changes by at most one node length (TRACK_GEN_NODE_LENGTH, in raw units) from one row to the next. Without it the edge of the terrain
 * jumps wherever a cap starts, ends or changes side (the entry of a curve, an S's inflection); with it the cap runs out over the rows before and
 * after, as a slope. Malloc'd, `count` pairs; NULL when out of memory. */
static double (*terrain_caps(const TrackGenNode *shapes, int count, int ring, double reach))[2]
{
    double (*caps)[2] = malloc(sizeof *caps * (size_t)(count > 0 ? count : 1));
    if (caps == NULL) return NULL;
    const double slope = (double)TRACK_GEN_NODE_LENGTH / 65536.0 * 128.0;
    for (int i = 0; i < count; ++i) {
        int inner = 0;
        const double cap = terrain_cap(shapes, i, count, ring, reach, &inner);
        caps[i][inner] = cap;
        caps[i][1 - inner] = INFINITY;
    }
    for (int side = 0; side < 2; ++side) {
        if (!ring) {
            for (int i = 1; i < count; ++i) caps[i][side] = fmin(caps[i][side], caps[i - 1][side] + slope);
            for (int i = count - 2; i >= 0; --i) caps[i][side] = fmin(caps[i][side], caps[i + 1][side] + slope);
            continue;
        }
        const int loop = count - 1;   /* twice round each way, so a cap eases over node 0 as it does elsewhere */
        for (int i = 1; i < 2 * loop; ++i) caps[i % loop][side] = fmin(caps[i % loop][side], caps[(i - 1) % loop][side] + slope);
        for (int i = 2 * loop - 2; i >= 0; --i) caps[i % loop][side] = fmin(caps[i % loop][side], caps[(i + 1) % loop][side] + slope);
        caps[loop][side] = caps[0][side];
    }
    return caps;
}

/* write_strip with the rows turned: the template's, in its nodes' own axes (`from`, one frame a row), laid along the new nodes' (`shapes`).
 * `caps` are the rows' terrain_caps, [right, left]: the points from the third on of a side do not reach further across than its cap (the two nearest
 * the road, its edge and its verge, are the road's own and are kept). */
static void write_strip_turned(uint8_t *seg, const uint8_t *model, const TrackGenNode *shapes, const TriNode *tmpl, const TrackFrame from[4],
                               const double caps[4][2])
{
    memcpy(seg, model, TRI_SEGMENT_SIZE);
    for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
        uint8_t *r = seg + ROW_BASE + ROW_SIZE * row;
        TrackFrame to;
        shape_frame(&shapes[row], &to);
        const int widen = 16 * ((int)lround(shapes[row].width) - tmpl->left_verge), widen_r = 16 * (right_half(&shapes[row]) - tmpl->left_verge);
        double across[2] = { 0, 0 };   /* right, left */
        int cut[2] = { 0, 0 };
        for (int point = 0; point < 11; ++point) {
            const int lateral = point == 1 ? widen_r : point == 6 ? -widen : 0;   /* right[0] and left[0]: the road's edges */
            const int side = point >= 6, on_side = point == 0 ? -1 : point - 1 - 5 * side;   /* 0..4 along its side; -1 the middle */
            const int road = 1;   /* the side's points that are the road's own: its edge (a lane stretch is width, step 4) */
            const int hold = on_side >= road + 1 && caps[row][side] != INFINITY;   /* the edge and the shoulder's end are kept */
            const TrackGenSide *own = &shapes[row].side[side == 0 ? TRACK_GEN_RIGHT : TRACK_GEN_LEFT];
            const int shoulder = on_side == road && (own->has & TRACK_GEN_SIDE_SHOULDER);   /* the shoulder's end: its step across is the shoulder */
            const int step = shoulder ? (int)lround(16 * own->shoulder) * (side == 0 ? 1 : -1) : 0;
            double middle = 0;
            int whole = 0;
            turn_point(r + 6 * point, &from[row], &to, lateral, hold, caps[row][side], shoulder ? &step : NULL,
                       on_side < 0 ? &middle : &across[side], on_side < 0 ? &whole : &cut[side]);
        }
    }
    write_fence(seg, &shapes[0]);
    road_slots(seg, &shapes[0]);
    lane_slots(seg, &shapes[0]);
}

/* Is the ground still there on the way from (x, z) by (dx, dz)? Looked for every GROUND_STEP; `missed` counts the
 * misses in a row, carried from one lateral step to the next. Past GROUND_MISSES of them it has ended: what lies
 * beyond the gap is another stretch of road's, and reaching for it stretches the strip into a blade across the sky.
 * The points past it run level, but no higher than GAP_RISE: far out and high up they would be a blade too. */
static bool ground_goes_on(const TrackGenGround *ground, double x, double z, double dx, double dz, double near_y, int *missed)
{
    const int steps = (int)ceil(hypot(dx, dz) / GROUND_STEP);
    for (int k = 1; k <= steps && *missed < GROUND_MISSES; ++k) {
        double y;
        if (ground->height(ground->context, x + dx * k / steps, z + dz * k / steps, near_y, &y)) *missed = 0, near_y = y;
        else ++*missed;
    }
    return *missed < GROUND_MISSES;
}

/* the section's height `d` metres out: h[0..last] every SPACE_STEP, level beyond */
static double section_at(const double *h, int last, double d)
{
    const double j = fmin(d / SPACE_STEP, last);
    const int i = (int)fmin(floor(j), last - 1);
    return h[i] + (h[i + 1] - h[i]) * (j - i);
}

/* how far (the sum of squares; *worst the most, if more) a straight piece from `from` to `to` metres out is off the section, heights h[0..last] */
static double off_piece(const double *h, int last, double from, double to, double *worst)
{
    const double a = section_at(h, last, from), b = section_at(h, last, to);
    double sum = 0;
    for (int j = (int)floor(from / SPACE_STEP) + 1; j <= last && j * SPACE_STEP <= to; ++j) {
        const double over = a + (b - a) * (j * SPACE_STEP - from) / (to - from) - h[j], off = fabs(over);
        sum += off * off * (over > 0 && j * SPACE_STEP <= SPACE_NEAR ? SPACE_LIFT : 1);
        if (off > *worst) *worst = off;
    }
    return sum;
}

/* where points 1..4 follow the section best, in metres from point 0: three of them on its samples (from 1 to `last`), the fourth at `reach` at least */
static void best_spacing(const double *h, int last, double reach, double at[4])
{
    double best[3][SPACE_SAMPLES], any = 0;   /* best[k][j]: the least a side is off up to sample j, point k + 1 standing there */
    int from[3][SPACE_SAMPLES];
    for (int k = 0; k < 3; ++k)
        for (int j = k + 1; j <= last; ++j) {
            if (k == 0) { best[0][j] = off_piece(h, last, 0, j * SPACE_STEP, &any), from[0][j] = 0; continue; }
            best[k][j] = INFINITY;
            for (int i = k; i < j; ++i) {
                const double off = best[k - 1][i] + off_piece(h, last, i * SPACE_STEP, j * SPACE_STEP, &any);
                if (off < best[k][j]) best[k][j] = off, from[k][j] = i;
            }
        }
    double least = INFINITY;
    int c = 3;
    for (int j = 3; j <= last; ++j) {
        const double off = best[2][j] + off_piece(h, last, j * SPACE_STEP, fmax(reach, (j + 1) * SPACE_STEP), &any);
        if (off < least) least = off, c = j;
    }
    at[3] = fmax(reach, (c + 1) * SPACE_STEP);
    for (int k = 2; k >= 0; --k) at[k] = c * SPACE_STEP, c = from[k][c];
}

/* where a row's side wants its points: metres from point 0, going `out`, the farthest no more than `room` */
typedef struct { double at[4], out[2], room; int respaced; } Spacing;

/* point 0 of a row's side is the road's edge; the four past it: at the distances where the ground's own section bends, only where the template's spacing
 * does not follow it. The farthest goes on to the template's reach, level past the ground's end. `cap` as write_strip_turned's. */
static Spacing wanted_spacing(const uint8_t *r, int side, const int32_t node[3], const TrackGenGround *ground, double cap)
{
    const uint8_t *points = r + 6 * (1 + SIDE_POINTS * side);
    Spacing s = { .out = {0, 0} };
    double at[3];   /* the road's edge */
    for (int k = 0; k < 3; ++k) at[k] = node[k] / 65536.0 + (get_i16(r + 2 * k) + get_i16(points + 2 * k)) / POINT_UNITS;
    double step[4], so_far = 0;
    for (int i = 0; i < 4; ++i) {
        const double dx = get_i16(points + 6 * (1 + i)) / POINT_UNITS, dz = get_i16(points + 6 * (1 + i) + 4) / POINT_UNITS;
        step[i] = hypot(dx, dz), s.out[0] += dx, s.out[1] += dz;
        s.at[i] = so_far += step[i];
    }
    const double length = hypot(s.out[0], s.out[1]);
    s.room = cap / POINT_UNITS - hypot(at[0] - node[0] / 65536.0, at[2] - node[2] / 65536.0);
    if (length < 1) return s;
    s.out[0] /= length, s.out[1] /= length;
    double h[SPACE_SAMPLES];
    if (!ground->height(ground->context, at[0], at[2], at[1], &h[0])) return s;
    int last = 0;
    for (int j = 1; j < SPACE_SAMPLES && j - last <= SPACE_MISSES && j * SPACE_STEP <= s.room; ++j) {
        double y;
        if (!ground->height(ground->context, at[0] + s.out[0] * j * SPACE_STEP, at[2] + s.out[1] * j * SPACE_STEP, h[last], &y)) continue;
        for (int k = last + 1; k <= j; ++k) h[k] = h[last] + (y - h[last]) * (k - last) / (j - last);
        last = j;
    }
    if (last < 3) return s;
    double worst = 0, from = 0;
    for (int i = 0; i < 4; from = s.at[i], ++i) off_piece(h, last, from, s.at[i], &worst);
    if (worst <= SPACE_WITHIN) return s;
    best_spacing(h, last, fmin(s.room, fmax(s.at[3], (last + 1) * SPACE_STEP)), s.at);
    s.respaced = 1;
    return s;
}

/* a turned strip's side points spread across (drape_strip then gives them their heights): each row as wanted_spacing has it, averaged with the rows near
 * it along the road, for a point far from its neighbour row's twists the cell between them and the engine leaves a hole there. `caps` as
 * write_strip_turned's. 0 without memory. */
static int space_strips(uint8_t *terrain, int segments, const TrackGenNode *shapes, const TrackGenGround *ground, const double (*caps)[2], int ring)
{
    const int rows = segments * TRI_NODES_PER_SEGMENT;
    Spacing (*wanted)[2] = malloc((size_t)rows * sizeof *wanted);
    if (wanted == NULL) return 0;
    for (int n = 0; n < rows; ++n) {
        const uint8_t *r = terrain + (size_t)(n / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (n % TRI_NODES_PER_SEGMENT);
        for (int side = 0; side < 2; ++side) wanted[n][side] = wanted_spacing(r, side, shapes[n].position, ground, caps[n][side]);
    }
    for (int n = 0; n < rows; ++n) {
        uint8_t *r = terrain + (size_t)(n / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (n % TRI_NODES_PER_SEGMENT);
        for (int side = 0; side < 2; ++side) {
            uint8_t *points = r + 6 * (1 + SIDE_POINTS * side);
            const Spacing *own = &wanted[n][side];
            double to[4] = {0, 0, 0, 0}, first = 0;
            int count = 0;
            if (!own->respaced) continue;   /* a template that follows the ground stays as it is: its walls stand where it put them */
            for (int k = n - SPACE_ALONG; k <= n + SPACE_ALONG; ++k) {
                if (!ring && (k < 0 || k >= rows)) continue;
                for (int i = 0; i < 4; ++i) to[i] += wanted[(k + rows) % rows][side].at[i];
                double near = INFINITY;
                for (int j = k - SPACE_ALONG; j <= k + SPACE_ALONG; ++j)
                    if (ring || (j >= 0 && j < rows)) near = fmin(near, wanted[(j % rows + rows) % rows][side].at[0]);
                first += near;
                ++count;
            }
            for (int i = 0; i < 4; ++i) to[i] /= count;
            to[0] = first / count;   /* the first point as close as the closest row near it wants it: an average with a far bank lifts the ground by the road */
            for (int d = 1; d <= SPACE_BACK_ROWS; ++d)   /* near a row that keeps the template's spacing: no farther from it than a row may step, or the two are far apart */
                for (int way = -1; way <= 1; way += 2) {
                    const int k = ring ? (n + way * d + rows) % rows : n + way * d;
                    if (k < 0 || k >= rows || wanted[k][side].respaced) continue;
                    for (int i = 0; i < 4; ++i) to[i] = fmin(fmax(to[i], wanted[k][side].at[i] - d * SPACE_STEP_ROW), wanted[k][side].at[i] + d * SPACE_STEP_ROW);
                }
            const double cut = own->room > 0 && to[3] > own->room ? own->room / to[3] : 1;
            double moved = 0;
            for (int i = 0; i < 4; ++i) to[i] *= cut, moved = fmax(moved, fabs(to[i] - own->at[i]));
            double has[4] = {0, 0, 0, 0}, sum = 0;
            for (int i = 0; i < 4; ++i)
                has[i] = sum += hypot(get_i16(points + 6 * (1 + i)), get_i16(points + 6 * (1 + i) + 4)) / POINT_UNITS;
            for (int i = 0; i < 4; ++i) moved = fmax(moved, fabs(to[i] - has[i]));
            if (moved < 0.05 || (own->out[0] == 0 && own->out[1] == 0)) continue;   /* as the template has it */
            for (int i = 0; i < 4; ++i) {
                const double along = to[i] - (i > 0 ? to[i - 1] : 0);
                put_i16(points + 6 * (1 + i), (int)lround(own->out[0] * along * POINT_UNITS));
                put_i16(points + 6 * (1 + i) + 4, (int)lround(own->out[1] * along * POINT_UNITS));
            }
        }
    }
    free(wanted);
    return 1;
}

/* A side of a ground that is all there is (TrackGenGround.ends), past `last`, its farthest point standing on it: the next point goes on as far as the
 * ground does and the rest stay on it, so no plane runs on past the end. `row` as drape_strip has it. */
static void end_strip(uint8_t *row, int side, const int32_t node[3], const TrackGenGround *ground, int last)
{
    uint8_t *points = row + 6 * (1 + SIDE_POINTS * side);
    double at[3];
    for (int k = 0; k < 3; ++k) at[k] = node[k] / 65536.0 + get_i16(row + 2 * k) / POINT_UNITS;
    for (int i = 0; i <= last; ++i)
        for (int k = 0; k < 3; ++k) at[k] += get_i16(points + 6 * i + 2 * k) / POINT_UNITS;
    uint8_t *next = points + 6 * (last + 1);
    const double dx = get_i16(next) / POINT_UNITS, dz = get_i16(next + 4) / POINT_UNITS, length = hypot(dx, dz);
    double end = 0, y = at[1];
    for (double d = END_STEP; d <= length && d - end <= END_GAP; d += END_STEP) {
        double here;
        if (ground->height(ground->context, at[0] + dx * d / length, at[2] + dz * d / length, y, &here)) end = d, y = here;
    }
    end = fmin(end + END_STEP, length);   /* one step past: the end stands on no ground, so it takes none of its baked light and what stands beyond is lit as before */
    put_i16(next, length > 0 ? (int)lround(dx * end / length * POINT_UNITS) : 0);
    put_i16(next + 2, (int)lround(fmax(INT16_MIN, fmin(INT16_MAX, (y - at[1]) * POINT_UNITS))));
    put_i16(next + 4, length > 0 ? (int)lround(dz * end / length * POINT_UNITS) : 0);
    memset(next + 6, 0, 6 * (size_t)(SIDE_POINTS - last - 2));
}

/* a turned strip's side points beyond the road's edge, moved up or down to stand on the ground where they are; without ground they stay level */
static void drape_strip(uint8_t *seg, const TrackGenNode *shapes, const TrackGenGround *ground, unsigned char (*on_ground)[2])
{
    for (int row = 0; row < TRI_NODES_PER_SEGMENT; ++row) {
        uint8_t *r = seg + ROW_BASE + ROW_SIZE * row;
        const int32_t *node = shapes[row].position;
        for (int side = 0; side < 2; ++side) {
            double at[3];
            for (int k = 0; k < 3; ++k) at[k] = node[k] / 65536.0 + get_i16(r + 2 * k) / POINT_UNITS;
            int missed = 0;
            bool stood = false;   /* a point of this side has stood on the ground */
            int last = 0;         /* the farthest that has */
            const double edge = at[1] + get_i16(r + 6 * (1 + SIDE_POINTS * side) + 2) / POINT_UNITS;
            for (int i = 0; i < SIDE_POINTS; ++i) {
                uint8_t *point = r + 6 * (1 + SIDE_POINTS * side + i);
                const double dx = get_i16(point) / POINT_UNITS, dz = get_i16(point + 4) / POINT_UNITS;
                const bool reached = i == 0 || ground_goes_on(ground, at[0], at[2], dx, dz, at[1], &missed);
                at[0] += dx, at[2] += dz;
                if (i > 0) {   /* the first is the road's edge */
                    double y;
                    const int found = reached && ground->height(ground->context, at[0], at[2], at[1], &y);
                    stood |= found;
                    if (found) last = i;
                    if (!found) y = !reached && stood ? fmin(at[1], edge + GAP_RISE) : at[1];
                    put_i16(point + 2, (int)lround(fmax(INT16_MIN, fmin(INT16_MAX, (y - at[1]) * POINT_UNITS))));
                }
                at[1] += get_i16(point + 2) / POINT_UNITS;
            }
            on_ground[row][side] = stood;
            /* the road's edge and shoulder stay: a row with no ground at all is left for bridge_holes */
            if (ground->ends && stood && last < SIDE_POINTS - 1) end_strip(r, side, node, ground, last > 0 ? last : 1);
        }
    }
}

static uint8_t *side_point(uint8_t *terrain, int row, int side, int i)
{
    return terrain + (size_t)(row / TRI_NODES_PER_SEGMENT) * TRI_SEGMENT_SIZE + ROW_BASE + ROW_SIZE * (row % TRI_NODES_PER_SEGMENT)
           + 6 * (1 + SIDE_POINTS * side + i);
}

/* a few rows beside a hole in the ground (none of a side's points stood) hang as the rows around them do: level with the road between two rows that
 * drop, they would show as a blade, and the walls set on them after even higher */
static void bridge_holes(uint8_t *terrain, int rows, const unsigned char (*on_ground)[2], int ring)
{
    for (int side = 0; side < 2; ++side)
        for (int n = 0; n < rows; ++n) {
            if (on_ground[n][side]) continue;
            int back = 1, on = 1;
            while (back <= HOLE_ROWS && (ring || n - back >= 0) && !on_ground[(n - back + rows) % rows][side]) ++back;
            while (on <= HOLE_ROWS && (ring || n + on < rows) && !on_ground[(n + on) % rows][side]) ++on;
            if (back + on - 1 > HOLE_ROWS || (!ring && (n - back < 0 || n + on >= rows))) continue;
            const double share = (double)back / (back + on);
            int before = 0, after = 0, has = 0;   /* each row's height at the point, over its road's edge */
            for (int i = 1; i < SIDE_POINTS; ++i) {
                before += get_i16(side_point(terrain, (n - back + rows) % rows, side, i) + 2);
                after += get_i16(side_point(terrain, (n + on) % rows, side, i) + 2);
                const int to = (int)lround(before + (after - before) * share);
                put_i16(side_point(terrain, n, side, i) + 2, to - has);
                has = to;
            }
        }
}

/* the positions along the headings: each node one node length from the one before (the closing node's too, as the CD's) */
static void integrate_positions(TrackGenNode *nodes, int count)
{
    int32_t pos[3] = { 0, 0, 0 };
    for (int i = 0; i < count; ++i) {
        memcpy(nodes[i].position, pos, sizeof pos);
        const double heading = nodes[i].heading / ANGLE_TURN * 2 * M_PI;
        pos[0] += (int32_t)lround(TRACK_GEN_NODE_LENGTH * sin(heading));
        pos[1] += (int32_t)lround(TRACK_GEN_NODE_LENGTH * nodes[i].grade / 100.0);
        pos[2] += (int32_t)lround(TRACK_GEN_NODE_LENGTH * cos(heading));
    }
}

int track_layout_nodes(const char *layout, size_t layout_len, double start_width, TrackGenNode **nodes, int *count, ExchangeError *err)
{
    *nodes = NULL;
    Section sections[MAX_SECTIONS];
    int sections_count, segments;
    if (!parse_layout(layout, layout_len, start_width, sections, &sections_count, &segments, err)) return 0;
    const int n = segments * TRI_NODES_PER_SEGMENT + 1;
    TrackGenNode *made = calloc((size_t)n, sizeof *made);   /* zero sides: the template's */
    if (made == NULL) { exchange_fail(err, "out of memory"); return 0; }
    node_shapes(sections, sections_count, start_width, made);
    integrate_positions(made, n);
    *nodes = made;
    *count = n;
    return 1;
}

enum { STEP_MIN = 1 << 16, STEP_MAX = 20 << 16, HEADING_MAX = 1 << 24 };   /* steps of 1 and 20 units in 16.16; a thousand turns */

/* a node's sides (step 3), named by side and by what is wrong; the wall's byte against 255 is check_wall_bytes', which needs the template */
static int check_sides(const TrackGenNode *n, int i, ExchangeError *err)
{
    for (int side = 0; side < 2; ++side) {
        const TrackGenSide *s = &n[i].side[side];
        const char *name = side == TRACK_GEN_LEFT ? "left" : "right";
        if (!isfinite(s->shoulder) || !isfinite(s->barrier)) return exchange_fail(err, "point %d: a value of the %s side is not a finite number", i, name), 0;
        if ((s->has & TRACK_GEN_SIDE_SHOULDER) && (s->shoulder < 0 || s->shoulder > TRACK_GEN_SIDE_MAX))
            return exchange_fail(err, "point %d: the %s shoulder is %g m, outside 0..%g m", i, name, s->shoulder / 8, TRACK_GEN_SIDE_MAX / 8), 0;
        if ((s->has & TRACK_GEN_SIDE_BARRIER) && (s->barrier < 0 || s->barrier > TRACK_GEN_SIDE_MAX))
            return exchange_fail(err, "point %d: the %s barrier is %g m from the road edge, outside 0..%g m", i, name, s->barrier / 8, TRACK_GEN_SIDE_MAX / 8), 0;
        if ((s->has & TRACK_GEN_SIDE_WALL) && s->wall != TRACK_GEN_WALL_HARD && s->wall != TRACK_GEN_WALL_SOFT)
            return exchange_fail(err, "point %d: the %s barrier's kind %d is not hard (0) or soft (1)", i, name, s->wall), 0;
    }
    const TrackGenFence *f = &n[i].fence;
    if ((f->has & TRACK_GEN_FENCE_SLOT) && (f->slot < 0 || f->slot >= TRACK_GEN_FENCE_SLOTS))
        return exchange_fail(err, "point %d: the fence's picture %d is outside 0..%d", i, f->slot, TRACK_GEN_FENCE_SLOTS - 1), 0;
    return 1;
}

/* a node's lanes (step 4), named: the CD's three or the template's (0); a right half width in its byte; on a lane node, a lane at least on the side
 * that has two (the middle point between them); the same lanes on the 4 nodes of a segment (the strips' pictures go by segment); the turned rows only */
static int check_lanes(const TrackGenNode *n, int i, int turned, ExchangeError *err)
{
    const int lanes = n[i].lanes;
    if (lanes != 0 && lanes != TRACK_GEN_LANES_1_1 && lanes != TRACK_GEN_LANES_1_2 && lanes != TRACK_GEN_LANES_2_1)
        return exchange_fail(err, "point %d: lanes 0x%02x is not 1+1 (0x11), 1+2 (0x12) or 2+1 (0x21)", i, (unsigned)lanes), 0;
    if (!isfinite(n[i].width_r) || n[i].width_r < 0 || n[i].width_r > 255)
        return exchange_fail(err, "point %d: the right half width=%g is outside 0..255", i, n[i].width_r), 0;
    const int two = two_lane_side(&n[i]);
    if (two >= 0 && (two == TRACK_GEN_RIGHT ? right_half(&n[i]) : (int)lround(n[i].width)) < TRACK_GEN_LANE)
        return exchange_fail(err, "point %d: lanes 0x%02x need the %s half at least a lane (%d), not %g", i, (unsigned)lanes, two == TRACK_GEN_RIGHT ? "right" : "left",
                             TRACK_GEN_LANE, two == TRACK_GEN_RIGHT ? (double)right_half(&n[i]) : n[i].width), 0;
    if (lanes != 0 && !turned) return exchange_fail(err, "point %d: lanes are made on the turned rows only (the editor's)", i), 0;
    const int first = i - i % TRI_NODES_PER_SEGMENT;
    if (two_lane_side(&n[i]) != two_lane_side(&n[first]))
        return exchange_fail(err, "point %d: its lanes differ from point %d's, the first of its segment (lanes change where a segment starts)", i, first), 0;
    return 1;
}

/* a node out of range, or too far a turn or step from the one before: why, naming it; 1 when it is as the generator takes it */
static int check_node(const TrackGenNode *n, int i, int turned, ExchangeError *err)
{
    if (!isfinite(n[i].heading) || !isfinite(n[i].grade) || !isfinite(n[i].bank) || !isfinite(n[i].width))
        return exchange_fail(err, "point %d: a value is not a finite number", i), 0;
    if (fabs(n[i].heading) > HEADING_MAX)   /* 14-bit units: a thousand turns is no heading, and lround of more is undefined */
        return exchange_fail(err, "point %d: heading=%g is outside +-%d", i, n[i].heading, HEADING_MAX), 0;
    if (n[i].width < 0 || n[i].width > 255)   /* a byte: the CD's own templates start from 0 (CY1..3) to 123 (TR5), outside what a layout may ask for */
        return exchange_fail(err, "point %d: width=%g is outside 0..255", i, n[i].width), 0;
    if (fabs(n[i].grade) > MAX_GRADE_PERCENT) return exchange_fail(err, "point %d: grade=%g is outside +-%g", i, n[i].grade, MAX_GRADE_PERCENT), 0;
    const double bank_most = turned ? TRACK_GEN_BANK_MAX_DEGREES : MAX_BANK_DEGREES;
    if (fabs(n[i].bank) > bank_most) return exchange_fail(err, "point %d: bank=%g is outside +-%g", i, n[i].bank, bank_most), 0;
    for (int side = TRACK_GEN_LEFT; side <= TRACK_GEN_RIGHT; ++side)
        if (n[i].side[side].tarmac != 0 && n[i].side[side].tarmac != 1)
            return exchange_fail(err, "point %d: the %s side's tarmac=%d is not 0 or 1", i, side == TRACK_GEN_LEFT ? "left" : "right", n[i].side[side].tarmac), 0;
    if (!check_sides(n, i, err)) return 0;
    if (!check_lanes(n, i, turned, err)) return 0;
    if (i == 0) return 1;
    double turn = fmod(n[i].heading - n[i - 1].heading, ANGLE_TURN);
    if (turn > ANGLE_TURN / 2) turn -= ANGLE_TURN;
    if (turn < -ANGLE_TURN / 2) turn += ANGLE_TURN;
    const double degrees = turn * 360.0 / ANGLE_TURN;
    const double most = turned ? TRACK_GEN_TURN_MAX_DEGREES : MAX_TURN_DEGREES_PER_NODE;
    if (fabs(degrees) > most + 1e-6)
        return exchange_fail(err, "point %d: it turns %g degrees from the point before, the most is %g", i, degrees, most), 0;
    const double dx = (double)n[i].position[0] - n[i - 1].position[0], dy = (double)n[i].position[1] - n[i - 1].position[1];
    const double dz = (double)n[i].position[2] - n[i - 1].position[2], step = sqrt(dx * dx + dy * dy + dz * dz);
    if (step < STEP_MIN || step > STEP_MAX)
        return exchange_fail(err, "point %d: it is %g units from the point before, it must be 1..20", i, step / 65536), 0;
    return 1;
}

/* the wall a node gives, each side, as write_node makes its byte: that side's edge byte (the right one is the right half, step 4's or the width, plus what
 * the template's right edge has more than its left) plus the wall's distance, at most 255 */
static int check_wall_bytes(const TrackGenNode *n, int count, const TriNode *tmpl, ExchangeError *err)
{
    for (int i = 0; i < count; ++i)
        for (int side = 0; side < 2; ++side) {
            if (!(n[i].side[side].has & TRACK_GEN_SIDE_BARRIER)) continue;
            const long edge = clamp_byte(side == TRACK_GEN_RIGHT ? (double)(right_half(&n[i]) + (tmpl->right_verge - tmpl->left_verge)) : (double)lround(n[i].width));
            const long wall = edge + lround(n[i].side[side].barrier);
            if (wall > 255)
                return exchange_fail(err, "point %d: the %s barrier is %g m from the centre, past the %g m a point holds", i, side == TRACK_GEN_LEFT ? "left" : "right",
                                     (double)wall / 8.0, 255 / 8.0), 0;
        }
    return 1;
}

/* what generate_nodes refuses before it writes: the count, each node, the template and the walls' bytes; the template's parts in `tri`, `parts`, `model` */
/* a circuit: the game masks its nodes by the ring's size, a power of two, and the closing node is where node 0 is */
static int check_ring(const TrackGenNode *shapes, int count, ExchangeError *err)
{
    const int segments = (count - 1) / TRI_NODES_PER_SEGMENT;
    if ((segments & (segments - 1)) != 0) return exchange_fail(err, "a circuit has a power of two segments, not %d", segments), 0;
    double gap = 0;
    for (int k = 0; k < 3; ++k) gap = hypot(gap, ((double)shapes[count - 1].position[k] - shapes[0].position[k]) / 65536.0);
    if (!(gap <= TRACK_GEN_RING_GAP)) return exchange_fail(err, "the circuit's ends are %.0f m apart: they must meet within %.0f m", gap, TRACK_GEN_RING_GAP), 0;
    return 1;
}

static int check_nodes(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, int turned, int ring, Tri *tri, TriParts *parts,
                       TriNode *model, ExchangeError *err)
{
    if (shapes == NULL || count < 1 || (count - 1) % TRI_NODES_PER_SEGMENT != 0) {
        exchange_fail(err, "a track has 4 points a segment and a closing one, not %d points", count);
        return 0;
    }
    const int segments = (count - 1) / TRI_NODES_PER_SEGMENT;
    if (segments < TRACK_GEN_MIN_SEGMENTS || segments > TRACK_GEN_MAX_SEGMENTS) {
        exchange_fail(err, "a track of %d segments is outside %d..%d", segments, TRACK_GEN_MIN_SEGMENTS, TRACK_GEN_MAX_SEGMENTS);
        return 0;
    }
    if (ring && !check_ring(shapes, count, err)) return 0;
    for (int i = 0; i < count; ++i)
        if (!check_node(shapes, i, turned, err)) return 0;
    if (tri_open(tri, template_tri, template_size) != TRI_OK || tri_parts(tri, parts) != TRI_OK || tri->segment_count < 1 ||
        tri_node(tri, 1, model) != TRI_OK) {
        exchange_fail(err, "the template is not a usable TRI");
        return 0;
    }
    return check_wall_bytes(shapes, count, model, err);
}

static int generate_nodes(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, int turned, int ring,
                          const TrackGenGround *ground, uint8_t **out, size_t *out_len, ExchangeError *err)
{
    *out = NULL;
    Tri tri;
    TriParts parts;
    TriNode model;
    if (!check_nodes(shapes, count, template_tri, template_size, turned, ring, &tri, &parts, &model, err)) return 0;
    const int segments = (count - 1) / TRI_NODES_PER_SEGMENT, nodes = count - 1;
    uint8_t *header = calloc(1, TRI_HEADER_SIZE);
    uint8_t *scenery = calloc(TRI_SCENERY_MAX, TRI_SCENERY_SIZE);
    uint8_t *terrain = malloc((size_t)segments * TRI_SEGMENT_SIZE);
    if (header == NULL || scenery == NULL || terrain == NULL) {
        exchange_fail(err, "out of memory");
        free(header); free(scenery); free(terrain);
        return 0;
    }

    memcpy(header, template_tri, TRI_HEADER_SIZE);
    memset(header + NODES_OFFSET, 0, (size_t)NODE_SIZE * TRI_NODE_CAPACITY);
    memset(header + BRIGHTNESS_OFFSET, 0, (size_t)BRIGHTNESS_SIZE * TRI_SEGMENT_CAPACITY);
    put_u16(header + 4, ring ? (unsigned)segments : 0u);   /* circuit_segments: 0 = a point-to-point stage */
    const uint8_t *model_node = template_tri + NODES_OFFSET + NODE_SIZE;
    for (int i = 0; i <= nodes; ++i) write_node(header + NODES_OFFSET + NODE_SIZE * i, model_node, &shapes[i], shapes[i].position, &model);
    put_u16(header + 0x18, (unsigned)(header[NODES_OFFSET + 0x14] | header[NODES_OFFSET + 0x15] << 8));
    put_u16(header + 0x20, (unsigned)(header[NODES_OFFSET + 0x18] | header[NODES_OFFSET + 0x19] << 8));

    uint8_t brightness[BRIGHTNESS_SIZE];
    if (tri_brightness(&tri, tri.segment_count > TEMPLATE_BRIGHTNESS ? TEMPLATE_BRIGHTNESS : tri.segment_count - 1, brightness) != TRI_OK) {
        memset(brightness, 0, sizeof brightness);
    }
    const uint32_t model_segment = tri.segment_count > TRACK_GEN_MODEL_SEGMENT ? TRACK_GEN_MODEL_SEGMENT : tri.segment_count - 1;
    TrackFrame model_frames[TRI_NODES_PER_SEGMENT];   /* the axes of the template nodes the model strip's rows belong to (turned only) */
    for (uint32_t r = 0; turned && r < TRI_NODES_PER_SEGMENT; ++r) {
        TriNode at;
        if (tri_node(&tri, model_segment * TRI_NODES_PER_SEGMENT + r, &at) != TRI_OK) {
            exchange_fail(err, "the template is not a usable TRI");
            free(header); free(scenery); free(terrain);
            return 0;
        }
        track_frame_of_node(&at, &model_frames[r]);
    }
    double (*caps)[2] = turned ? terrain_caps(shapes, nodes + 1, ring, ground != NULL ? TRACK_GEN_GROUND_REACH : TRACK_GEN_TERRAIN_REACH) : NULL;
    if (turned && caps == NULL) {
        exchange_fail(err, "out of memory");
        free(header); free(scenery); free(terrain);
        return 0;
    }
    for (int s = 0; s < segments; ++s) {
        memcpy(header + BRIGHTNESS_OFFSET + BRIGHTNESS_SIZE * s, brightness, sizeof brightness);
        if (turned) {
            write_strip_turned(terrain + (size_t)s * TRI_SEGMENT_SIZE, parts.terrain + (size_t)model_segment * TRI_SEGMENT_SIZE,
                               shapes + s * TRI_NODES_PER_SEGMENT, &model, model_frames, (const double (*)[2])caps[s * TRI_NODES_PER_SEGMENT]);
        }
        else
            write_strip(terrain + (size_t)s * TRI_SEGMENT_SIZE, parts.terrain + (size_t)model_segment * TRI_SEGMENT_SIZE,
                        shapes + s * TRI_NODES_PER_SEGMENT, &model);
        strip_side_slots(terrain + (size_t)s * TRI_SEGMENT_SIZE, shapes + s * TRI_NODES_PER_SEGMENT);
    }
    if (ground != NULL && caps != NULL && !space_strips(terrain, segments, shapes, ground, (const double (*)[2])caps, ring)) {
        exchange_fail(err, "out of memory");
        free(caps); free(header); free(scenery); free(terrain);
        return 0;
    }
    const int rows = segments * TRI_NODES_PER_SEGMENT;
    unsigned char (*on_ground)[2] = ground != NULL ? calloc((size_t)rows, sizeof *on_ground) : NULL;
    if (ground != NULL && on_ground == NULL) {
        exchange_fail(err, "out of memory");
        free(caps); free(header); free(scenery); free(terrain);
        return 0;
    }
    for (int s = 0; ground != NULL && s < segments; ++s)
        drape_strip(terrain + (size_t)s * TRI_SEGMENT_SIZE, shapes + s * TRI_NODES_PER_SEGMENT, ground, on_ground + s * TRI_NODES_PER_SEGMENT);
    if (ground != NULL) bridge_holes(terrain, rows, (const unsigned char (*)[2])on_ground, ring);
    free(on_ground);
    free(caps);
    memcpy(scenery, parts.scenery, (size_t)tri.scenery_area * TRI_SCENERY_SIZE);
    memset(scenery, 0xff, 4);                             /* the first record ends the list: no placements */

    const TriParts made = { header, parts.descriptors, parts.descriptor_count, scenery, terrain, (uint32_t)segments, NULL, 0 };
    const size_t size = tri_write_size(&made);
    uint8_t *file = malloc(size);
    int ok = file != NULL && tri_write(&made, file, size, out_len) == TRI_OK;
    if (!ok) {
        free(file);
        exchange_fail(err, "cannot assemble the TRI");
    } else {
        *out = file;
    }
    free(header); free(scenery); free(terrain);
    return ok;
}

int track_generate_nodes(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, uint8_t **out,
                         size_t *out_len, ExchangeError *err)
{
    return generate_nodes(shapes, count, template_tri, template_size, 0, 0, NULL, out, out_len, err);
}

int track_generate_nodes_turned(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, uint8_t **out,
                                size_t *out_len, ExchangeError *err)
{
    return generate_nodes(shapes, count, template_tri, template_size, 1, 0, NULL, out, out_len, err);
}

int track_generate_check_turned(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, ExchangeError *err)
{
    Tri tri;
    TriParts parts;
    TriNode model;
    return check_nodes(shapes, count, template_tri, template_size, 1, 0, &tri, &parts, &model, err);
}

int track_generate_ring_turned(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, uint8_t **out,
                               size_t *out_len, ExchangeError *err)
{
    return generate_nodes(shapes, count, template_tri, template_size, 1, 1, NULL, out, out_len, err);
}

int track_generate_check_ring(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, ExchangeError *err)
{
    Tri tri;
    TriParts parts;
    TriNode model;
    return check_nodes(shapes, count, template_tri, template_size, 1, 1, &tri, &parts, &model, err);
}

int track_generate(const char *layout, size_t layout_len, const uint8_t *template_tri, size_t template_size,
                   uint8_t **out, size_t *out_len, ExchangeError *err)
{
    *out = NULL;
    Tri tri;
    TriParts parts;
    TriNode model;
    if (tri_open(&tri, template_tri, template_size) != TRI_OK || tri_parts(&tri, &parts) != TRI_OK ||
        tri.segment_count < 1 || tri_node(&tri, 1, &model) != TRI_OK) {
        exchange_fail(err, "the template is not a usable TRI");
        return 0;
    }
    TrackGenNode *nodes;
    int count;
    if (!track_layout_nodes(layout, layout_len, model.left_verge, &nodes, &count, err)) return 0;
    const int ok = track_generate_nodes(nodes, count, template_tri, template_size, out, out_len, err);
    free(nodes);
    return ok;
}

int track_generate_ring_ground(const TrackGenNode *shapes, int count, const uint8_t *template_tri, size_t template_size, const TrackGenGround *ground,
                               uint8_t **out, size_t *out_len, ExchangeError *err)
{
    return generate_nodes(shapes, count, template_tri, template_size, 1, 1, ground, out, out_len, err);
}
