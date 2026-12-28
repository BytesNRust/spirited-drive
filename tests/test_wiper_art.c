/* The wiper made of the car's drawings: the lines of the car's text file, the arm on its points at rest and at the top, the drawing's own colours with no smoothing at rest. */
#include "test.h"

#include "viewer/layer_compose.h"
#include "viewer/wiper_art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { W = 640, H = 480, BAR_W = 100, BAR_H = 4 };

static uint8_t frame[W * H], glass[W * H], palette[768], usable[256];

/* the arm: a flat bar, its root half red (entry 1) and its tip half green (entry 2) */
static void bar(WiperArt *a)
{
    a->side.w = BAR_W, a->side.h = BAR_H;
    a->side.rgba = malloc((size_t)BAR_W * BAR_H * 4), a->side.index = malloc((size_t)BAR_W * BAR_H);
    for (int y = 0; y < BAR_H; y++)
        for (int x = 0; x < BAR_W; x++)
            memcpy(a->side.rgba + 4 * (y * BAR_W + x), (const uint8_t[4]){ x < BAR_W / 2 ? 200 : 0, x < BAR_W / 2 ? 0 : 200, 0, 255 }, 4);
}

static void draw(WiperArt *a, float fraction)
{
    const int32_t box[4] = { 0, 0, W, H };
    const WiperPass pass = { .glass = glass, .glass_scale = 1.0f, .glass_w = W };
    memset(frame, 0, sizeof frame);
    wiper_art_draw(a, frame, W, box, &pass, fraction, palette, usable);
}

/* whether a pixel of the arm is within `near` pixels of (x, y) */
static int drawn_near(float x, float y, int near)
{
    for (int j = -near; j <= near; j++)
        for (int i = -near; i <= near; i++)
            if (frame[((int)y + j) * W + (int)x + i] != 0) return 1;
    return 0;
}

static void test_points_lines(void)
{
    static const char text[] = "# comment\nmirror=1 2\nwiper=10 20\nwiper=1 2 3 4 5 6\nwiper=7 8 9 10 11 12.5\nwiper=1 1 1 1 1 1\n";
    WiperPoints p[WIPER_BLADES];
    CHECK_EQ_INT(wiper_art_points_read(text, sizeof text - 1, p), 2);
    CHECK(p[0].px == 1.0f && p[0].ty == 6.0f && p[1].ty == 12.5f);
    CHECK_EQ_INT(wiper_art_points_read("mirror=1 2\n", 11, p), 0);
}

static void test_the_arm_on_its_points(void)
{
    WiperArt a = { 0 };
    bar(&a);
    /* art pixels: a 640 frame shows them 352 left and 96 up */
    const WiperPoints at = { 200 + 352, 360 + 96, 360 + 352, 350 + 96, 230 + 352, 250 + 96 };
    wiper_art_place(&a, &at, 1, W, 0);
    CHECK(a.at[0].px == 200.0f && a.at[0].py == 360.0f && a.at[0].ty == 250.0f);

    draw(&a, 0.0f);
    CHECK(drawn_near(355, 350, 4));
    CHECK(!drawn_near(233, 253, 4));
    int other = 0, red = 0, green = 0;
    for (int i = 0; i < W * H; i++) red += frame[i] == 1, green += frame[i] == 2, other += frame[i] > 2;
    CHECK(red > 20 && green > 20 && other == 0);   /* the drawing's colours, nothing between them */

    draw(&a, 1.0f);
    CHECK(drawn_near(232, 254, 5));
    CHECK(!drawn_near(355, 350, 4));

    WiperBlade b;
    wiper_art_blade(&a, 0, &b);
    CHECK(b.unseen == 1 && b.x == 200.0f && b.y == 360.0f);
    float dx, dy;
    wiper_offset(&b, b.len, wiper_angle(&b, 0.0f), &dx, &dy);
    CHECK(fabsf(200.0f + dx - 360.0f) < 12.0f && fabsf(360.0f + dy - 350.0f) < 12.0f);
    wiper_art_free(&a);
    CHECK(a.side.rgba == NULL && a.count == 0);
}

int main(void)
{
    memset(glass, 1, sizeof glass);
    memcpy(palette + 3, (const uint8_t[6]){ 200, 0, 0, 0, 200, 0 }, 6);
    usable[0] = usable[1] = usable[2] = 1;
    test_points_lines();
    test_the_arm_on_its_points();
    return TEST_REPORT();
}
