/* The roadblock's picture (viewer/roadblock_draw.h): an orange and white cone, lower once it lies, a red flare, and a low dark spike strip with bright tips; each on its own road row, nothing without a roadblock. */
#include "game/viewer/roadblock_draw.h"
#include "tests/test.h"

#include <string.h>

enum { W = 320, H = 240, ORANGE = 1, WHITE = 2, RED = 3, HOT = 4, DARK = 5 };

static uint8_t pixels[W * H], palette[768];

/* a straight camera: x across, y up, 32 pixels a metre */
static int to_screen(const int32_t place[3], int32_t camera[3], int32_t screen[2])
{
    camera[0] = place[0], camera[1] = place[1], camera[2] = 10 << 16;
    screen[0] = W / 2 + place[0] / 2048;
    screen[1] = H / 2 - place[1] / 2048;
    return 1;
}

static int count(int colour)
{
    int n = 0;
    for (int i = 0; i < W * H; i++) n += pixels[i] == colour;
    return n;
}

static int rows(void)
{
    int n = 0;
    for (int y = 0; y < H; y++) {
        int any = 0;
        for (int x = 0; x < W; x++) any |= pixels[y * W + x] != 0;
        n += any;
    }
    return n;
}

int main(void)
{
    static const uint8_t COLOURS[5][3] = { { 240, 100, 20 }, { 235, 235, 225 }, { 230, 30, 15 }, { 255, 225, 190 }, { 35, 35, 40 } };
    memcpy(&palette[3], COLOURS, sizeof COLOURS);
    const QuadTarget target = { pixels, W, 0, 0, W, H };
    const RoadblockHost host = { &target, palette, to_screen };
    const int32_t at[3] = { 0, 0, 0 };
    roadblock_draw_frame(&host);

    roadblock_draw_cone(at, 1);
    CHECK(count(ORANGE) > 40 && count(WHITE) > 10);
    CHECK_EQ_INT(count(RED) + count(HOT), 0);
    const int tall = rows();
    CHECK(tall >= 20 && tall <= 26);                       /* 0.7 m */
    memset(pixels, 0, sizeof pixels);
    roadblock_draw_cone(at, 0);
    CHECK(count(ORANGE) > 40);
    CHECK(rows() < tall * 2 / 3);

    memset(pixels, 0, sizeof pixels);
    roadblock_draw_flare(at, 10);
    CHECK(count(HOT) > 0 && count(RED) > count(HOT));
    CHECK_EQ_INT(count(WHITE), 0);
    CHECK(count(RED) > count(ORANGE));                     /* a thin ring between the two */

    memset(pixels, 0, sizeof pixels);
    const int32_t left[3] = { -0x18000, 0, 0 }, right[3] = { 0x18000, 0, 0 };
    roadblock_draw_spikes(left, right);                    /* three metres: 96 pixels */
    CHECK(count(DARK) > 90 && count(WHITE) > 10);
    CHECK_EQ_INT(count(ORANGE) + count(RED), 0);
    CHECK(rows() >= 3 && rows() <= 6);                     /* some 12 cm */
    for (int x = W / 2 - 46; x < W / 2 + 46; x++) CHECK(pixels[(H / 2 - 1) * W + x] != 0);   /* no gaps */
    CHECK_EQ_INT(pixels[(H / 2 - 1) * W + W / 2 - 60], 0);
    return TEST_REPORT();
}
