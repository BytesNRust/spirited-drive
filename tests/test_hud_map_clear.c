/* #417: Restomod '26's clear map (hud_map.h's `clear`): no box and no frame, the surface left to the 3D (LAYER_KEY), a 1-pixel dark shadow under the road line and the car dots;
 * the box map as before. */
#include "game/race/hud_map.h"
#include "game/viewer/layer_compose.h"
#include "test.h"

#include <string.h>

enum { W = 0x74, H = 0x8e, ROAD = 3, SHADOW = 1, FRAME = 7, CAR = 5, BOX = 9 };

static uint8_t pixels[W * H];
static QuadTarget target = { pixels, W, 0, 0, W, H };
static QuadTarget *select_map(void *ctx, HudSurface s) { (void)s; return ctx; }

/* a bank of the 'mpbd' backdrop alone (4x4 of BOX): the box map needs it, the clear one reads none */
static uint8_t bank[0x20 + 0x10 + 16];
static void make_bank(void)
{
    memset(bank, 0, sizeof bank);
    bank[8] = 1;
    memcpy(bank + 0x10, "mpbd", 4);
    bank[0x14] = 0x20;
    bank[0x20] = 0x7b;   /* an 8-bit shape */
    bank[0x20 + 4] = 4, bank[0x20 + 6] = 4;
    memset(bank + 0x30, BOX, 16);
}

static const uint8_t places[HUD_MAP_CARS];
static const uint8_t colours[HUD_MAP_COLOURS] = { CAR };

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
    CHECK(count(SHADOW) > 0);
    /* the car's block is 7x5 at (x - 3, y - 3) of the mark (2 + 0x38, 2 + 0x46): its shadow shows one pixel right of it */
    CHECK_EQ_INT(pixels[71 * W + 58 + 3], CAR);
    CHECK_EQ_INT(pixels[71 * W + 58 + 4], SHADOW);
}

static void test_box_as_before(void)
{
    draw(0);
    CHECK_EQ_INT(pixels[0], FRAME);
    CHECK_EQ_INT(pixels[2 * W + 2], BOX);
    CHECK_EQ_INT(count(SHADOW), 0);
    CHECK_EQ_INT(count(LAYER_KEY), 0);
}

int main(void)
{
    make_bank();
    test_clear();
    test_box_as_before();
    return TEST_REPORT();
}
