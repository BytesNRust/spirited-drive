/* port (pedals_hud): the pedals and wheel readout shows what the race's input word gives the car, and draws it on a copy of the frame. */
#include "game/race/car_control.h"
#include "game/race/race_state.h"
#include "viewer/pedals_hud.h"
#include "test.h"

#include <string.h>

static RaceState race;

static void reset(void)
{
    memset(&race, 0, sizeof race);
    race.port_analog_pad = 1;
}

static CarInputShown shown(uint32_t steer, uint32_t pedal)
{
    race.inputs[0] = steer | pedal << 6;
    return car_input_shown(&race, 0);
}

static void test_keys_are_all_or_nothing(void)
{
    reset();
    CarInputShown s = shown(0x20, 0x1e);   /* at rest */
    CHECK_EQ_INT(s.gas, 0); CHECK_EQ_INT(s.brake, 0); CHECK_EQ_INT(s.steer, 0);
    s = shown(0, 5);                       /* left and accelerate keys */
    CHECK_EQ_INT(s.gas, 100); CHECK_EQ_INT(s.brake, 0); CHECK_EQ_INT(s.steer, -100);
    s = shown(0x3c, 0x3c);                 /* right and brake keys */
    CHECK_EQ_INT(s.gas, 0); CHECK_EQ_INT(s.brake, 100); CHECK_EQ_INT(s.steer, 100);
}

static void test_a_pad_keeps_its_travel(void)
{
    reset();
    CarInputShown s = shown(0x30, 0x1e - 15);   /* half right, half gas */
    CHECK(s.steer > 45 && s.steer < 60);
    CHECK(s.gas > 40 && s.gas < 60);
    CHECK_EQ_INT(s.brake, 0);
    s = shown(0x10, 0x1e + 15);
    CHECK(s.steer < -45 && s.steer > -60);
    CHECK(s.brake > 40 && s.brake < 60);
    CHECK_EQ_INT(s.gas, 0);
    s = shown(0x3f, 0);                         /* the ends: full, never past it */
    CHECK_EQ_INT(s.steer, 100); CHECK_EQ_INT(s.gas, 100);
    s = shown(1, 0x3f);
    CHECK(s.steer < -90 && s.steer >= -100);
    CHECK_EQ_INT(s.brake, 100);
}

static void test_a_fine_wheel_is_its_own_position(void)
{
    reset();
    race.port_fine_on[0] = 1;
    race.port_fine_steer[0] = -32767 / 4;
    CHECK_EQ_INT(shown(0x20, 0x1e).steer, -25);
}

enum { W = 640, H = 480 };
static uint8_t frame[W * H], before[W * H];
static uint8_t palette[768];
enum { BG = 5, BLACK = 0, RED = 1, GREEN = 2, CREAM = 3 };

static void paint_palette(void)
{
    memset(palette, 0x40, sizeof palette);
    static const uint8_t C[5][3] = { { 0, 0, 0 }, { 0xf0, 0x20, 0x20 }, { 0x20, 0xf0, 0x20 }, { 0xf0, 0xe8, 0xc0 } };
    for (int i = 0; i < 4; i++) memcpy(&palette[3 * i], C[i], 3);
}

static int count(const uint8_t *p, int w, int h, uint8_t colour)
{
    int n = 0;
    for (int i = 0; i < w * h; i++) n += p[i] == colour;
    return n;
}

static void test_draws_on_a_copy_inside_its_box(void)
{
    paint_palette();
    memset(frame, BG, sizeof frame), memcpy(before, frame, sizeof frame);
    const CarInputShown rest = { 0, 0, 0 }, full = { 100, 0, 0 }, braking = { 0, 100, 0 };
    CHECK(pedals_hud_compose(0, frame, W, H, palette, &full, 0) == frame);   /* off: the frame itself */
    const uint8_t *out = pedals_hud_compose(1, frame, W, H, palette, &rest, 0);
    CHECK(out != frame);
    CHECK(memcmp(frame, before, sizeof frame) == 0);
    const int green0 = count(out, W, H, GREEN), red0 = count(out, W, H, RED);
    int x, y, w, h;
    pedals_hud_rect(W, H, 0, &x, &y, &w, &h);
    CHECK(x >= 0 && y >= 0 && x + w <= W && y + h <= H && w > 0 && h > 0);
    CHECK(w * h < W * H / 50);   /* small */
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++)
            if (i < x || i >= x + w || j < y || j >= y + h) {
                if (out[j * W + i] != BG) { CHECK_EQ_INT(out[j * W + i], BG); return; }
            }
    out = pedals_hud_compose(1, frame, W, H, palette, &full, 0);
    CHECK(count(out, W, H, GREEN) > green0 + 100);
    CHECK_EQ_INT(count(out, W, H, RED), red0);
    out = pedals_hud_compose(1, frame, W, H, palette, &braking, 0);
    CHECK(count(out, W, H, RED) > red0 + 100);
    CHECK_EQ_INT(count(out, W, H, GREEN), green0);
}

static void test_the_wheel_turns_with_the_steering(void)
{
    paint_palette();
    memset(frame, BG, sizeof frame);
    static uint8_t left[W * H];
    const CarInputShown l = { 0, 0, -100 }, r = { 0, 0, 100 }, c = { 0, 0, 0 };
    memcpy(left, pedals_hud_compose(1, frame, W, H, palette, &l, 0), sizeof left);
    CHECK(memcmp(left, pedals_hud_compose(1, frame, W, H, palette, &r, 0), sizeof left) != 0);
    CHECK(memcmp(left, pedals_hud_compose(1, frame, W, H, palette, &c, 0), sizeof left) != 0);
}

/* one percent is less than a row of a bar, so only the figures under the bars tell these frames apart */
static void test_each_pedal_shows_its_percentage(void)
{
    paint_palette();
    memset(frame, BG, sizeof frame);
    static uint8_t a[W * H];
    const CarInputShown gas49 = { 49, 0, 0 }, gas50 = { 50, 0, 0 }, brake49 = { 0, 49, 0 }, brake50 = { 0, 50, 0 };
    memcpy(a, pedals_hud_compose(1, frame, W, H, palette, &gas49, 0), sizeof a);
    CHECK(memcmp(a, pedals_hud_compose(1, frame, W, H, palette, &gas50, 0), sizeof a) != 0);
    memcpy(a, pedals_hud_compose(1, frame, W, H, palette, &brake49, 0), sizeof a);
    CHECK(memcmp(a, pedals_hud_compose(1, frame, W, H, palette, &brake50, 0), sizeof a) != 0);
}

/* right under the radar detector's light bar, in the map box's look: a grey frame over a dark grain */
static void test_sits_under_the_light_bar_in_the_map_look(void)
{
    paint_palette();
    static const uint8_t GREYS[4][3] = { { 0x68, 0x68, 0x68 }, { 0x20, 0x20, 0x28 }, { 0x38, 0x38, 0x40 }, { 0x18, 0x18, 0x18 } };
    for (int i = 0; i < 4; i++) memcpy(&palette[3 * (10 + i)], GREYS[i], 3);
    memset(frame, BG, sizeof frame);
    int x, y, w, h;
    pedals_hud_rect(W, H, 0, &x, &y, &w, &h);
    CHECK(y >= 56 && y <= 64);
    CHECK_EQ_INT(x, 6);
    const CarInputShown rest = { 0, 0, 0 };
    const uint8_t *out = pedals_hud_compose(1, frame, W, H, palette, &rest, 0);
    CHECK_EQ_INT(out[(y + h / 2) * W + x], 10);   /* the frame */
    int grain[3] = { 0, 0, 0 };
    for (int j = y + 2; j < y + h - 2; j++)
        for (int i = x + 2; i < x + w - 2; i++)
            for (int k = 0; k < 3; k++) grain[k] += out[j * W + i] == 11 + k;
    CHECK(grain[0] > 200 && grain[1] > 100 && grain[2] > 50);
}

/* the F12 stats sit in the same corner: the readout moves under them, and back up when they go */
static void test_moves_under_what_takes_the_corner(void)
{
    paint_palette();
    memset(frame, BG, sizeof frame);
    int x, y, w, h, x2, y2, w2, h2;
    pedals_hud_rect(W, H, 0, &x, &y, &w, &h);
    pedals_hud_rect(W, H, 40, &x2, &y2, &w2, &h2);
    CHECK_EQ_INT(y2, y);                     /* something that ends above its place does not move it */
    pedals_hud_rect(W, H, 130, &x2, &y2, &w2, &h2);
    CHECK(y2 > 130 && y2 < 140);
    CHECK_EQ_INT(x2, x); CHECK_EQ_INT(w2, w); CHECK_EQ_INT(h2, h);
    const CarInputShown full = { 100, 100, 0 };
    const uint8_t *out = pedals_hud_compose(1, frame, W, H, palette, &full, 130);
    CHECK_EQ_INT(count(out, W, 130, BG), W * 130);
    CHECK(count(out, W, H, BG) < W * H);
}

static void test_bigger_frames_scale(void)
{
    static uint8_t big[1280 * 960];
    paint_palette();
    memset(big, BG, sizeof big);
    int x, y, w, h, x2, y2, w2, h2;
    pedals_hud_rect(640, 480, 0, &x, &y, &w, &h);
    pedals_hud_rect(1280, 960, 0, &x2, &y2, &w2, &h2);
    CHECK_EQ_INT(w2, 2 * w); CHECK_EQ_INT(h2, 2 * h);
    const CarInputShown full = { 100, 100, 0 };
    CHECK(pedals_hud_compose(1, big, 1280, 960, palette, &full, 0) != big);
}

int main(void)
{
    test_keys_are_all_or_nothing();
    test_a_pad_keeps_its_travel();
    test_a_fine_wheel_is_its_own_position();
    test_draws_on_a_copy_inside_its_box();
    test_the_wheel_turns_with_the_steering();
    test_each_pedal_shows_its_percentage();
    test_sits_under_the_light_bar_in_the_map_look();
    test_moves_under_what_takes_the_corner();
    test_bigger_frames_scale();
    return TEST_REPORT();
}
