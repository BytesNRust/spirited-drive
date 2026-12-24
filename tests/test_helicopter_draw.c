/* The helicopter's picture (viewer/helicopter_draw.h): a blue and white body, turning rotors, a blinking red lamp, dim at night. */
#include "game/viewer/helicopter_draw.h"
#include "tests/test.h"

#include <string.h>

enum { W = 640, H = 400, METRE = 1 << 16, AWAY = 30 };

static uint8_t pixels[W * H], was[W * H], palette[768];
static int behind;

/* a camera at the origin looking to +z, 30 m short of the helicopter */
static int to_screen(const int32_t place[3], int32_t camera[3], int32_t screen[2])
{
    camera[0] = place[0], camera[1] = place[1], camera[2] = behind ? -place[2] : place[2];
    if (camera[2] <= 0) return 0;
    screen[0] = W / 2 + (int32_t)((int64_t)place[0] * 1000 / camera[2]);
    screen[1] = H / 2 - (int32_t)((int64_t)place[1] * 1000 / camera[2]);
    return 1;
}

typedef struct { int all, blue, white, red, wide, high; long light; } Seen;

static Seen look(const Helicopter *h, uint32_t tick, int dark)
{
    const QuadTarget target = { pixels, W, 0, 0, W, H };
    const HelicopterHost host = { &target, palette, to_screen, dark };
    memset(pixels, 0, sizeof pixels);
    helicopter_draw(&host, h, tick);
    Seen s = { 0 };
    int left = W, right = -1, top = H, bottom = -1;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (pixels[y * W + x] == 0) continue;
            const uint8_t *const c = &palette[3 * pixels[y * W + x]];
            s.all++, s.light += c[0] + c[1] + c[2];
            s.blue += c[2] > c[0] + 20, s.white += c[0] > 150 && c[1] > 150 && c[2] > 150, s.red += c[0] > 200 && c[1] < 60;
            if (x < left) left = x;
            if (x > right) right = x;
            if (y < top) top = y;
            if (y > bottom) bottom = y;
        }
    s.wide = right - left + 1, s.high = bottom - top + 1;
    return s;
}

int main(void)
{
    for (int i = 1; i < 256; i++)   /* a cube of 6 x 6 x 6 colours */
        palette[3 * i] = (uint8_t)((i / 36 % 6) * 51), palette[3 * i + 1] = (uint8_t)((i / 6 % 6) * 51), palette[3 * i + 2] = (uint8_t)((i % 6) * 51);
    Helicopter h = { .flying = 1, .place = { 0, 0, AWAY * METRE } };
    h.heading = 0x4000;   /* its side to the camera */
    const Seen side = look(&h, 0, 0);
    CHECK(side.blue > 200);
    CHECK(side.white > 50);
    CHECK(side.wide > 200 && side.wide < 480);   /* some 7 to 14 m at 33 pixels a metre */
    CHECK(side.high > 60 && side.high < 160);
    h.heading = 0;
    const Seen tail = look(&h, 0, 0);
    CHECK(tail.blue > 50);
    h.heading = 0x4000;
    (void)look(&h, 0, 0);
    memcpy(was, pixels, sizeof was);
    (void)look(&h, 2, 0);
    CHECK(memcmp(was, pixels, sizeof was) != 0);   /* the rotors turn */
    int lit = 0, out = 0;
    for (uint32_t t = 0; t < 120; t += 2) look(&h, t, 0).red > 0 ? lit++ : out++;
    CHECK(lit > 0 && out > lit);                   /* short flashes */
    const Seen night = look(&h, 0, 1);
    CHECK(night.all > 0 && night.light < side.light / 2);
    h.place[2] = 400 * METRE;
    const Seen far = look(&h, 0, 0);
    CHECK(far.all > 0 && far.wide < 40);
    h.place[2] = 1 * METRE;                        /* around the camera */
    CHECK_EQ_INT(look(&h, 0, 0).all, 0);
    h.place[2] = AWAY * METRE, behind = 1;
    CHECK_EQ_INT(look(&h, 0, 0).all, 0);
    behind = 0, h.flying = 0;
    CHECK_EQ_INT(look(&h, 0, 0).all, 0);
    return TEST_REPORT();
}
