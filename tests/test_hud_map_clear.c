/* #417: Restomod '26's clear map (hud_map.h's `clear`): no box and no frame, the surface left to the 3D (LAYER_KEY), a 1-pixel dark shadow under the road line, the car dots with no outline, the rim arrows radial;
 * the box map as before. */
#include "game/race/hud_map.h"
#include "game/viewer/layer_compose.h"
#include "test.h"

#include <math.h>
#include <string.h>

enum { W = 0x74, H = 0x8e, ROAD = 3, SHADOW = 1, FRAME = 7, CAR = 5, BOX = 9, AHEAD = 11, BEHIND = 12, OUTLINE = 13 };

static uint8_t pixels[W * H];
static QuadTarget target = { pixels, W, 0, 0, W, H };
static QuadTarget *select_map(void *ctx, HudSurface s) { (void)s; return ctx; }

/* a bank of the 'mpbd' backdrop (4x4 of BOX), the arrows' 'aro1' and 'aru1' (1x1, nothing drawn) and the dot's outline 'pos1' (3x3 of OUTLINE) */
static uint8_t bank[0x100];
static void make_shape(int entry, const char *name, int offset, int side, int colour)
{
    memcpy(bank + 0x10 + 8 * entry, name, 4);
    bank[0x14 + 8 * entry] = (uint8_t)offset;
    bank[offset] = 0x7b;   /* an 8-bit shape */
    bank[offset + 4] = (uint8_t)side, bank[offset + 6] = (uint8_t)side;
    memset(bank + offset + 0x10, colour, (size_t)(side * side));
}
static void make_bank(void)
{
    memset(bank, 0, sizeof bank);
    bank[8] = 4;
    make_shape(0, "mpbd", 0x30, 4, BOX);
    make_shape(1, "aro1", 0x50, 1, LAYER_KEY);
    make_shape(2, "aru1", 0x68, 1, LAYER_KEY);
    make_shape(3, "pos1", 0x80, 3, OUTLINE);
}

static const uint8_t places[HUD_MAP_CARS];
static const uint8_t colours[HUD_MAP_COLOURS] = { CAR, AHEAD, BEHIND };

static void draw(int clear)
{
    static const uint8_t road[0x1000];             /* a track of one node, all zero: the road is a point under the car at the middle */
    static const Tri none = { .data = road, .size = sizeof road };
    const HudMapOps ops = { &target, select_map };
    HudMapInputs in = { .tri = &none, .ring_nodes = 0x20000, .span = 0x100, .high = 1, .use_parts = 1, .chase_kind = 1, .bank = bank,
                        .car_places = places, .car_colours = colours, .frame_colour = FRAME, .road_colour = ROAD, .arrow_colour = ROAD,
                        .surface_w = W, .surface_h = H, .clear = clear, .shadow_colour = SHADOW };
    target = (QuadTarget){ pixels, W, 0, 0, W, H };   /* the draw before left the marker's clip */
    memset(pixels, 0x42, sizeof pixels);   /* what the last frame left */
    int32_t blink = 0;
    CHECK_EQ_INT(hud_map_draw(&ops, &in, &blink), 0);
}

static int count(int colour)
{
    int n = 0;
    for (size_t i = 0; i < sizeof pixels; i++) n += pixels[i] == colour;
    return n;
}

static void test_clear(void)
{
    draw(1);
    CHECK_EQ_INT(pixels[0], LAYER_KEY);              /* the frame's place */
    CHECK_EQ_INT(pixels[2 * W + 2], LAYER_KEY);      /* the backdrop's */
    CHECK_EQ_INT(pixels[sizeof pixels - 1], LAYER_KEY);
    CHECK_EQ_INT(count(FRAME), 0);
    CHECK_EQ_INT(count(BOX), 0);
    CHECK_EQ_INT(count(0x42), 0);                    /* nothing of the last frame */
    CHECK(count(CAR) > 0);
    CHECK_EQ_INT(count(OUTLINE), 0);                 /* the dot is its colour alone: no outline, no shadow */
    /* the car's block is 7x5 at (x - 3, y - 3) of the mark (2 + 0x38, 2 + 0x46) */
    CHECK_EQ_INT(pixels[71 * W + 58 + 3], CAR);
    CHECK_EQ_INT(pixels[71 * W + 58 + 4], LAYER_KEY);
}

/* a straight road up the map, 4 nodes a map pixel: the car at node 1000, a car 57 pixels ahead of it (inside the box, outside the circle) and one 200 behind (off the map) */
static uint8_t straight[TRI_NODES_OFFSET + 2400 * TRI_NODE_SIZE];

static int in_box(int colour, int top, int bottom)
{
    int n = 0;
    for (int y = top; y < bottom; y++)
        for (int x = 0; x < W; x++) n += pixels[y * W + x] == colour;
    return n;
}

/* a rim arrow of `colour` points out along the circle's radius: its farthest pixel at the rim and in line with the middle of its pixels */
static void check_radial(int colour)
{
    double sx = 0, sy = 0, far = 0, fx = 0, fy = 0;
    int n = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (pixels[y * W + x] != colour) continue;
            const double dx = x - HUD_MAP_DISC_X, dy = y - HUD_MAP_DISC_Y, d = dx * dx + dy * dy;
            sx += dx, sy += dy, n++;
            if (d > far) far = d, fx = dx, fy = dy;
        }
    CHECK(n > 10);
    CHECK(far >= (HUD_MAP_DISC_R - 3) * (HUD_MAP_DISC_R - 3) && far <= HUD_MAP_DISC_R * HUD_MAP_DISC_R);
    const double cross = fx * sy - fy * sx, along2 = sx * sx + sy * sy;
    CHECK(cross * cross <= 1.5 * 1.5 * along2);
    /* the shape, along and across the radius through its middle: a narrow tip outermost, a wide base inward */
    const double len = sqrt(along2), nx = sx / len, ny = sy / len;
    double outer = 0, inner = 1e9;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (pixels[y * W + x] != colour) continue;
            const double a = (x - HUD_MAP_DISC_X) * nx + (y - HUD_MAP_DISC_Y) * ny;
            if (a > outer) outer = a;
            if (a < inner) inner = a;
        }
    double tip_lo = 0, tip_hi = 0, base_lo = 0, base_hi = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (pixels[y * W + x] != colour) continue;
            const double a = (x - HUD_MAP_DISC_X) * nx + (y - HUD_MAP_DISC_Y) * ny, c = (y - HUD_MAP_DISC_Y) * nx - (x - HUD_MAP_DISC_X) * ny;
            if (a > outer - 1.0 && c < tip_lo) tip_lo = c;
            if (a > outer - 1.0 && c > tip_hi) tip_hi = c;
            if (a < inner + 1.5 && c < base_lo) base_lo = c;
            if (a < inner + 1.5 && c > base_hi) base_hi = c;
        }
    CHECK(tip_hi - tip_lo <= 3.0);
    CHECK(base_hi - base_lo >= 4.0);
    CHECK(outer - inner >= 6.5);   /* longer than wide: its direction reads at a glance */
    int behind = 0;   /* a chevron: open behind its tip */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const double a = (x - HUD_MAP_DISC_X) * nx + (y - HUD_MAP_DISC_Y) * ny, c = (y - HUD_MAP_DISC_Y) * nx - (x - HUD_MAP_DISC_X) * ny;
            behind += pixels[y * W + x] == colour && a < outer - 6.0 && c > -1.0 && c < 1.0;
        }
    CHECK(behind == 0);
}

static void test_circle(void)
{
    for (int i = 0; i < 2400; i++) {
        const int32_t z = i * 0x20000;   /* z >> 0x13: a map pixel every 4 nodes */
        memcpy(straight + TRI_NODES_OFFSET + i * TRI_NODE_SIZE + 16, &z, sizeof z);
    }
    const Tri road = { .data = straight, .size = sizeof straight, .node_count = 2390 };
    const HudMapOps ops = { &target, select_map };
    HudMapInputs in = { .tri = &road, .node_mask = -1, .ring_nodes = 0x20000, .span = 480, .high = 1, .use_parts = 1, .chase_kind = 1, .race_type = 3,
                        .bank = bank, .car_places = places, .car_colours = colours, .road_colour = ROAD, .arrow_colour = ROAD,
                        .surface_w = W, .surface_h = H, .clear = 1, .shadow_colour = SHADOW };
    for (int i = 0; i < HUD_MAP_CARS; i++) in.car_node[i] = 1000;
    in.car_node[1] = 1000 + 4 * 57, in.car_node[2] = 1000 - 4 * 200;
    static const uint8_t behind[HUD_MAP_CARS] = { 0, 0, 1 };
    in.car_places = behind;
    target = (QuadTarget){ pixels, W, 0, 0, W, H };
    int32_t blink = 0;
    CHECK_EQ_INT(hud_map_draw(&ops, &in, &blink), 0);
    CHECK_EQ_INT(pixels[30 * W + 58], ROAD);      /* inside the circle (centre 58, 71; radius 57) */
    CHECK_EQ_INT(pixels[8 * W + 58], LAYER_KEY);  /* above it */
    CHECK_EQ_INT(pixels[136 * W + 58], LAYER_KEY);   /* below it */
    CHECK_EQ_INT(in_box(AHEAD, 0, 14), 0);        /* the car ahead: not at the box's top, on the circle's rim in its column */
    CHECK(in_box(AHEAD, 17, 32) > 0);
    CHECK_EQ_INT(in_box(BEHIND, 132, H), 0);      /* the car behind: not at the box's bottom, on the rim */
    CHECK(in_box(BEHIND, 117, 131) > 0);
    check_radial(AHEAD);
    check_radial(BEHIND);
    CHECK(count(SHADOW) > 0);                     /* the road keeps its dark line beside it */
}

static void test_box_as_before(void)
{
    draw(0);
    CHECK_EQ_INT(pixels[0], FRAME);
    CHECK_EQ_INT(pixels[2 * W + 2], BOX);
    CHECK_EQ_INT(count(SHADOW), 0);
    CHECK_EQ_INT(count(LAYER_KEY), 0);
    CHECK(count(OUTLINE) > 0);                       /* the box map's dots as before */
}

int main(void)
{
    make_bank();
    test_clear();
    test_circle();
    test_box_as_before();
    return TEST_REPORT();
}
