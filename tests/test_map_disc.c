/* #417: the clear map's circle (map_disc.h): the frame's pixels under it are mixed 30 % with a dark blue, where the map drew nothing. */
#include "game/viewer/layer_compose.h"
#include "game/viewer/map_disc.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { W = 0x74, H = 0x8e, WHITE = 0x00ffffff };

static uint8_t map[W * H];

static uint32_t blend_one(const PlatformOverlay *o, int x, int y)
{
    uint32_t px = WHITE;
    o->blend(o->ctx, &px, x, y, 1);
    return px;
}

static void test_circle(int scale)
{
    memset(map, LAYER_KEY, sizeof map);
    map[71 * W + 40] = 3;   /* the road */
    const PlatformOverlay *o = map_disc_overlay(map, W, H, 500, 300, scale);
    const int cx = (500 + 58) * scale, cy = (300 + 71) * scale;
    const uint32_t mid = blend_one(o, cx, cy);
    CHECK(abs((int)(mid >> 16) - 196) <= 1);              /* 255 toward (60, 70, 92) by 30 % */
    CHECK(abs((int)(mid >> 8 & 255) - 199) <= 1);
    CHECK(abs((int)(mid & 255) - 206) <= 1);
    CHECK_EQ_INT((int)blend_one(o, (500 + 40) * scale, cy), WHITE);          /* the map's own pixel stays */
    CHECK_EQ_INT((int)blend_one(o, cx + 64 * scale, cy), WHITE);             /* outside the circle */
    CHECK(blend_one(o, cx, cy - 50 * scale) != WHITE);                       /* inside it, near the rim */
    CHECK(o->x <= cx - 57 * scale && o->x + o->w >= cx + 57 * scale);         /* the overlay's rectangle holds the circle */
    CHECK(o->y <= cy - 57 * scale && o->y + o->h >= cy + 57 * scale);
}

int main(void)
{
    test_circle(1);
    test_circle(2);
    return TEST_REPORT();
}
