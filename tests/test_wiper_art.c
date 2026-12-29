/* The wiper made of the car's drawings: the arm on its points at rest and at the top, the drawing's own colours with no smoothing at rest. */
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

/* a wide frame's glass is the 4:3 dash's stretched to the sides, not the wide art's: beyond the 640 in the middle the art drawn over the frame is what covers the arm */
static void test_the_sides_of_a_wide_frame(void)
{
    enum { WIDE = 1120, SIDE = (WIDE - 640) / 2 };
    static uint8_t wide[WIDE * H], none[WIDE * H];
    WiperArt a = { 0 };
    bar(&a);
    const float left = (1344.0f - WIDE) * 0.5f;
    const WiperPoints at = { 1060 + left, 360 + 96, 900 + left, 350 + 96, 1000 + left, 250 + 96 };
    wiper_art_place(&a, &at, 1, WIDE, 0);
    const int32_t box[4] = { 0, 0, WIDE, H };
    const WiperPass pass = { .glass = none, .glass_scale = 1.0f, .glass_w = WIDE };
    wiper_art_draw(&a, wide, WIDE, box, &pass, 0.0f, palette, usable);
    int inside = 0, outside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < WIDE; x++)
            if (wide[y * WIDE + x] != 0) {
                if (x >= SIDE && x < SIDE + 640) inside++; else outside++;
            }
    CHECK(inside == 0);
    CHECK(outside > 20);
    wiper_art_free(&a);
}

/* the drawing belongs to the art, not to the screen: on a wide frame it is the 4:3 one moved with the art, pixel for pixel */
static void test_the_same_on_a_wide_frame(void)
{
    enum { WIDE = 1120, SIDE = (WIDE - 640) / 2, DROP = 25 };
    static uint8_t wide[WIDE * H], open_glass[WIDE * H];
    memset(open_glass, 1, sizeof open_glass);
    const WiperPoints at = { 200 + 352, 360 + 96, 360 + 352, 350 + 96, 230 + 352, 250 + 96 };
    const int32_t box[4] = { 0, 0, WIDE, H };
    const WiperPass pass = { .glass = open_glass, .glass_scale = 1.0f, .glass_w = WIDE };
    for (int k = 0; k < 2; k++) {
        WiperArt a = { 0 };
        bar(&a);
        wiper_art_place(&a, &at, 1, W, 0);
        draw(&a, (float)k);
        wiper_art_place(&a, &at, 1, WIDE, DROP);
        memset(wide, 0, sizeof wide);
        wiper_art_draw(&a, wide, WIDE, box, &pass, (float)k, palette, usable);
        int off = 0;
        for (int y = 0; y < H - DROP; y++)
            for (int x = 0; x < W; x++) off += wide[(y + DROP) * WIDE + SIDE + x] != frame[y * W + x];
        CHECK_EQ_INT(off, 0);
        WiperBlade b;
        wiper_art_blade(&a, 0, &b);
        CHECK(b.x == 200.0f + SIDE && b.y == 360.0f + DROP);
        wiper_art_free(&a);
    }
}

/* parked to the left, a hair under its pivot (a car seen from the right seat's wiper): the sweep goes up to the top, not round under the pivot */
static void test_parked_left_sweeps_up(void)
{
    WiperArt a = { 0 };
    bar(&a);
    const WiperPoints at = { 500 + 352, 345 + 96, 100 + 352, 347 + 96, 350 + 352, 150 + 96 };
    wiper_art_place(&a, &at, 1, W, 0);
    draw(&a, 0.5f);
    int above = 0, below = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (frame[y * W + x] != 0) {
                if (y < 340) above++; else if (y > 360) below++;
            }
    CHECK(above > 20);
    CHECK_EQ_INT(below, 0);
    WiperBlade b;
    wiper_art_blade(&a, 0, &b);
    CHECK(fabsf(b.top - b.park) <= 3.1416f);
    wiper_art_free(&a);
}

/* a sweep meets rays almost along the arm's plane, whose meeting is far beyond any texel: no number too big for an int may be made of it (the sanitizer builds stop there) */
static void test_a_ray_along_the_arm_meets_no_texel(void)
{
    for (int i = 0; i < 4; i++) {
        WiperArt a = { 0 };
        bar(&a);
        const WiperPoints at = { 640.0f, 440.0f, 860.0f, 420.0f, 690.0f, 280.0f + (float)i * 40.0f };
        wiper_art_place(&a, &at, 1, W, 0);
        for (int f = 0; f <= 40; f++) draw(&a, (float)f / 40.0f);
        wiper_art_free(&a);
    }
}

int main(void)
{
    memset(glass, 1, sizeof glass);
    memcpy(palette + 3, (const uint8_t[6]){ 200, 0, 0, 0, 200, 0 }, 6);
    usable[0] = usable[1] = usable[2] = 1;
    test_the_arm_on_its_points();
    test_the_sides_of_a_wide_frame();
    test_the_same_on_a_wide_frame();
    test_parked_left_sweeps_up();
    test_a_ray_along_the_arm_meets_no_texel();
    return TEST_REPORT();
}
